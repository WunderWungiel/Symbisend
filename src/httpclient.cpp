// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "httpclient.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QNetworkProxy>
#include <QTcpSocket>

#include "clientidentity.h"
#include "httpbody.h"
#include "tlssession.h"

static const int kMaxHeaderSize = 16 * 1024;
static const int kMaxBodySize = 1024 * 1024;
// TCP and TLS together.
static const int kConnectTimeoutMs = 30000;
// Our own server drops idle connections after 10 s, and so may others.
static const int kIdleKeepMs = 5000;
// A kept connection that ends this soon after a request was closed before the
// peer saw it. Later, the peer may have the request, so it isn't repeated.
static const int kRetryWithinMs = 2000;
// Between two TLS handshake steps: time for the UI (see HttpServer).
static const int kHandshakeGapMs = 20;
static const int kCheckIntervalMs = 200;
// Read, encrypted and written per event loop turn: 5 ms on the 808 with
// ChaCha20, 20 with AES.
static const int kSendPiece = 32 * 1024;
// No more is read while this much waits in the socket.
static const int kMaxUnsent = 64 * 1024;

HttpReply::HttpReply(HttpClient *client)
    : QObject(client), m_client(client), m_requestDevice(0), m_requestSize(0), m_progress(-1), m_status(0), m_error(NoError), m_finished(false)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, SIGNAL(timeout()), this, SLOT(onTimeout()));
}

HttpReply::~HttpReply()
{
    if (!m_finished && m_client)
        m_client->cancel(this);
}

void HttpReply::setTimeout(int ms)
{
    if (!m_finished)
        m_timer.start(ms);
}

void HttpReply::abort()
{
    if (m_finished)
        return;
    if (m_client)
        m_client->cancel(this);
    finish(Aborted, QLatin1String("aborted"));
}

void HttpReply::onTimeout()
{
    if (m_finished)
        return;
    if (m_client)
        m_client->cancel(this);
    finish(TimedOut, QLatin1String("timed out"));
}

void HttpReply::finish(Error error, const QString &errorString)
{
    m_timer.stop();
    m_error = error;
    m_errorString = errorString;
    m_finished = true;
    emit finished(); // may delete this
}

struct HttpClient::Connection
{
    // Idle: kept for another request.
    enum Phase { Connecting, Handshake, Busy, Idle };

    Connection()
        : id(0), socket(0), tls(0), tlsQueued(false), tlsStarted(false), port(0),
          phase(Connecting), reply(0), reused(false), sent(0), sendDone(false),
          sendQueued(false), answered(false), headersDone(false), untilClose(false), keepAlive(false) {}
    ~Connection() { delete tls; }

    quint32 id;
    QTcpSocket *socket;
    TlsSession *tls;         // https only
    QByteArray tlsPending;   // received during the handshake, for its next step
    bool tlsQueued;          // in m_handshakes
    bool tlsStarted;         // a handshake step has run
    QString host;
    int port;
    Phase phase;
    QElapsedTimer since;     // when connecting or the request began, or it became idle
    HttpReply *reply;        // 0 while idle
    bool reused;             // reply is not its first request
    qint64 sent;             // bytes of the body handed to the socket
    bool sendDone;           // all of them
    bool sendQueued;         // for onSendTimer()
    // The answer:
    bool answered;           // something came since the request began
    QByteArray buffer;       // received, not processed yet
    bool headersDone;
    HttpBodyReader body;
    bool untilClose;         // no length: the body ends with the connection
    bool keepAlive;
};

static bool isHttps(const QUrl &url)
{
    return url.scheme().toLower() == QLatin1String("https");
}

static int portOf(const QUrl &url)
{
    return url.port(isHttps(url) ? 443 : 80);
}

HttpClient::HttpClient(QObject *parent)
    : QObject(parent), m_nextId(1), m_connectTimeoutMs(kConnectTimeoutMs), m_accessible(true)
{
    m_handshakeTimer.setSingleShot(true);
    m_handshakeTimer.setInterval(kHandshakeGapMs);
    connect(&m_handshakeTimer, SIGNAL(timeout()), this, SLOT(onHandshakeTimer()));
    m_sendTimer.setSingleShot(true);
    m_sendTimer.setInterval(0);
    connect(&m_sendTimer, SIGNAL(timeout()), this, SLOT(onSendTimer()));
    m_checkTimer.setInterval(kCheckIntervalMs);
    connect(&m_checkTimer, SIGNAL(timeout()), this, SLOT(onCheckTimer()));
}

HttpClient::~HttpClient()
{
    foreach (Connection *c, m_byId.values())
        drop(c);
    // The replies are our children and go right after this; m_client is null
    // for them by then.
}

HttpReply *HttpClient::post(const QUrl &url, const QByteArray &contentType, const QByteArray &body,
                            const QString &expectedFingerprint)
{
    HttpReply *reply = enqueue(url, contentType, body.size(), expectedFingerprint);
    reply->m_requestBody = body;
    return reply;
}

HttpReply *HttpClient::post(const QUrl &url, const QByteArray &contentType, QIODevice *body, qint64 size,
                            const QString &expectedFingerprint)
{
    HttpReply *reply = enqueue(url, contentType, size, expectedFingerprint);
    reply->m_requestDevice = body;
    body->setParent(reply);
    return reply;
}

HttpReply *HttpClient::enqueue(const QUrl &url, const QByteArray &contentType, qint64 size,
                               const QString &expectedFingerprint)
{
    HttpReply *reply = new HttpReply(this);
    reply->m_url = url;
    reply->m_contentType = contentType;
    reply->m_requestSize = size;
    reply->m_expectedFingerprint = expectedFingerprint;
    // Not now: connecting can fail at once, and the caller has not connected
    // finished() yet.
    if (m_queued.isEmpty())
        QMetaObject::invokeMethod(this, "startQueued", Qt::QueuedConnection);
    m_queued.append(reply);
    return reply;
}

void HttpClient::startQueued()
{
    // One at a time from the list: finished() may post or delete others.
    // Those posted meanwhile wait for the next turn.
    int count = m_queued.size();
    while (count-- > 0 && !m_queued.isEmpty())
        start(m_queued.takeFirst());
    if (!m_queued.isEmpty())
        QMetaObject::invokeMethod(this, "startQueued", Qt::QueuedConnection);
}

void HttpClient::start(HttpReply *reply)
{
    if (Connection *c = takeIdle(reply)) {
        c->reply = reply;
        c->reused = true;
        c->phase = Connection::Busy;
        sendRequest(c);
        return;
    }
    connectFor(reply);
}

void HttpClient::connectFor(HttpReply *reply)
{
    if (!m_accessible) {
        reply->finish(HttpReply::ConnectFailed, QLatin1String("offline"));
        return;
    }
    const QUrl url = reply->m_url;
    TlsSession *tls = 0;
    if (isHttps(url)) {
        if (m_tlsConfig.isNull()) {
            QByteArray certPem, keyPem;
            if (ClientIdentity::identity(&certPem, &keyPem))
                m_tlsConfig = TlsConfig::createClient(certPem, keyPem);
            if (m_tlsConfig.isNull()) {
                reply->finish(HttpReply::HandshakeFailed, QLatin1String("no certificate of our own"));
                return;
            }
        }
        tls = new TlsSession(m_tlsConfig);
        tls->setExpectedFingerprint(reply->m_expectedFingerprint);
    }

    Connection *c = new Connection;
    c->id = m_nextId++;
    if (m_nextId == 0)
        m_nextId = 1;
    // A new socket each time: on Symbian it belongs to the access point that
    // was current when it was created.
    c->socket = new QTcpSocket(this);
    c->tls = tls;
    c->host = url.host().toLower();
    c->port = portOf(url);
    c->reply = reply;
    c->since.start();
    m_byId.insert(c->id, c);
    m_bySocket.insert(c->socket, c);
    c->socket->setProxy(QNetworkProxy::NoProxy);
    connect(c->socket, SIGNAL(connected()), this, SLOT(onConnected()));
    connect(c->socket, SIGNAL(readyRead()), this, SLOT(onReadyRead()));
    connect(c->socket, SIGNAL(bytesWritten(qint64)), this, SLOT(onBytesWritten()));
    connect(c->socket, SIGNAL(error(QAbstractSocket::SocketError)), this, SLOT(onSocketError()));
    connect(c->socket, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
    if (!m_checkTimer.isActive())
        m_checkTimer.start();
    c->socket->connectToHost(c->host, quint16(c->port)); // may fail at once
}

// A kept connection this request may use. The pin belongs to the connection:
// it was checked in the handshake, or is compared here.
HttpClient::Connection *HttpClient::takeIdle(const HttpReply *reply)
{
    const bool https = isHttps(reply->m_url);
    const QString host = reply->m_url.host().toLower();
    const int port = portOf(reply->m_url);
    const QString pin = reply->m_expectedFingerprint.toUpper();
    foreach (Connection *c, m_byId) {
        if (c->phase != Connection::Idle || (c->tls != 0) != https || c->host != host || c->port != port)
            continue;
        if (https && !pin.isEmpty() && c->tls->peerFingerprint() != pin)
            continue;
        if (c->since.elapsed() >= kIdleKeepMs || c->socket->state() != QAbstractSocket::ConnectedState)
            continue; // about to go
        return c;
    }
    return 0;
}

void HttpClient::cancel(HttpReply *reply)
{
    m_queued.removeAll(reply);
    foreach (Connection *c, m_byId) {
        if (c->reply == reply) {
            drop(c);
            return;
        }
    }
}

void HttpClient::setAccessible(bool accessible)
{
    m_accessible = accessible;
    if (!accessible)
        closeIdle();
}

void HttpClient::closeIdle()
{
    foreach (Connection *c, m_byId.values()) {
        if (c->phase == Connection::Idle)
            drop(c);
    }
}

HttpClient::Connection *HttpClient::senderConnection() const
{
    return m_bySocket.value(static_cast<QTcpSocket *>(sender()));
}

void HttpClient::onConnected()
{
    Connection *c = senderConnection();
    if (!c)
        return;
    // Nagle delays small writes on a reused connection.
    c->socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    if (c->tls) {
        c->phase = Connection::Handshake;
        queueHandshake(c); // its first step makes the ClientHello
    } else {
        c->phase = Connection::Busy;
        sendRequest(c);
    }
}

void HttpClient::onReadyRead()
{
    Connection *c = senderConnection();
    if (!c)
        return;
    const QByteArray data = c->socket->readAll();
    if (c->phase == Connection::Handshake) {
        c->tlsPending.append(data);
        queueHandshake(c);
        return;
    }
    handleIncoming(c, data, false);
}

// A connection that has begun goes first: finishing one handshake beats
// starting another that then runs out of time as well.
void HttpClient::queueHandshake(Connection *c)
{
    if (!c->tlsQueued) {
        c->tlsQueued = true;
        if (c->tlsStarted)
            m_handshakes.prepend(c->id);
        else
            m_handshakes.append(c->id);
    }
    if (!m_handshakeTimer.isActive())
        m_handshakeTimer.start();
}

void HttpClient::onHandshakeTimer()
{
    while (!m_handshakes.isEmpty()) {
        Connection *c = m_byId.value(m_handshakes.takeFirst());
        if (!c)
            continue; // gone while it waited
        const QByteArray data = c->tlsPending;
        c->tlsPending.clear();
        c->tlsQueued = false;
        c->tlsStarted = true;
        if (!m_handshakes.isEmpty())
            m_handshakeTimer.start();
        handleIncoming(c, data, false);
        return;
    }
}

void HttpClient::onSocketError()
{
    Connection *c = senderConnection();
    if (!c)
        return;
    if (c->phase == Connection::Connecting)
        fail(c, HttpReply::ConnectFailed, c->socket->errorString());
    else if (c->socket->error() != QAbstractSocket::RemoteHostClosedError) // disconnected() follows
        socketClosed(c);
}

void HttpClient::onDisconnected()
{
    if (Connection *c = senderConnection())
        socketClosed(c);
}

void HttpClient::socketClosed(Connection *c)
{
    // What came before the end, and has not been looked at yet.
    const QByteArray data = c->tlsPending + c->socket->readAll();
    c->tlsPending.clear();
    handleIncoming(c, data, true);
}

void HttpClient::onCheckTimer()
{
    QList<quint32> late;
    foreach (Connection *c, m_byId) {
        if (c->phase == Connection::Idle) {
            if (c->since.elapsed() >= kIdleKeepMs)
                late.append(c->id);
        } else if (c->phase != Connection::Busy && c->since.elapsed() >= m_connectTimeoutMs) {
            late.append(c->id);
        }
    }
    foreach (quint32 id, late) {
        Connection *c = m_byId.value(id);
        if (!c)
            continue; // a finished() slot ended it
        if (c->phase == Connection::Idle)
            drop(c);
        else
            fail(c, HttpReply::TimedOut, QLatin1String("connecting timed out"));
    }
}

void HttpClient::write(Connection *c, const QByteArray &data)
{
    c->socket->write(c->tls ? c->tls->encrypt(data) : data);
}

void HttpClient::sendRequest(Connection *c)
{
    HttpReply *reply = c->reply;
    c->since.start();
    c->sent = 0;
    c->sendDone = false;
    c->answered = false;
    c->buffer.clear();
    c->headersDone = false;
    c->untilClose = false;
    c->keepAlive = false;
    if (c->tls)
        reply->m_peerFingerprint = c->tls->peerFingerprint();

    // Percent-encoding stays as it is: a "%2B" in the PIN must not become "+".
    QByteArray target = reply->m_url.toEncoded(QUrl::RemoveScheme | QUrl::RemoveAuthority
                                               | QUrl::RemoveFragment);
    if (!target.startsWith('/'))
        target.prepend('/');
    QByteArray host = c->host.toLatin1();
    if (c->port != (c->tls ? 443 : 80))
        host += ':' + QByteArray::number(c->port);
    QByteArray request = "POST " + target + " HTTP/1.1\r\nHost: " + host + "\r\n";
    if (!reply->m_contentType.isEmpty())
        request += "Content-Type: " + reply->m_contentType + "\r\n";
    request += "Content-Length: " + QByteArray::number(reply->m_requestSize)
            + "\r\nConnection: keep-alive\r\n\r\n";
    write(c, request);
    sendMore(c);
}

// Sends the next piece of the body, if there is room for it.
void HttpClient::sendMore(Connection *c)
{
    if (c->phase != Connection::Busy || c->sendDone || c->socket->bytesToWrite() >= kMaxUnsent)
        return; // onBytesWritten() goes on
    HttpReply *reply = c->reply;
    const qint64 left = reply->m_requestSize - c->sent;
    if (left > 0) {
        const int size = int(qMin(left, qint64(kSendPiece)));
        const QByteArray piece = reply->m_requestDevice ? reply->m_requestDevice->read(size)
                                                        : reply->m_requestBody.mid(int(c->sent), size);
        if (piece.isEmpty()) {
            // Shorter than it was, or its storage is gone. The peer waits for
            // the rest: only closing the connection tells it.
            fail(c, HttpReply::ReadError, reply->m_requestDevice->errorString());
            return;
        }
        write(c, piece);
        c->sent += piece.size();
    }
    c->sendDone = c->sent == reply->m_requestSize;
    if (!c->sendDone)
        queueSending(c);
}

void HttpClient::queueSending(Connection *c)
{
    c->sendQueued = true;
    if (!m_sendTimer.isActive())
        m_sendTimer.start();
}

void HttpClient::onSendTimer()
{
    foreach (quint32 id, m_byId.keys()) {
        Connection *c = m_byId.value(id); // a finished() slot may have ended it
        if (!c || !c->sendQueued)
            continue;
        c->sendQueued = false;
        sendMore(c);
    }
}

void HttpClient::onBytesWritten()
{
    Connection *c = senderConnection();
    if (!c || c->phase != Connection::Busy)
        return;
    // What waits in the socket is a little more than body bytes (TLS adds
    // some to each record), so this is never too much.
    if (!reportProgress(c, c->sent - c->socket->bytesToWrite()))
        return;
    if (!c->sendDone)
        queueSending(c);
}

bool HttpClient::reportProgress(Connection *c, qint64 sent)
{
    HttpReply *reply = c->reply;
    if (sent <= reply->m_progress || sent < 0)
        return true;
    const quint32 id = c->id;
    reply->m_progress = sent;
    emit reply->uploadProgress(sent, reply->m_requestSize);
    return m_byId.contains(id);
}

// The peer closed a kept connection just as we used it again: it never saw
// this request, or dropped it, so it goes out once more on a new connection.
// Not after a while: the peer may have been working on it (prepare-upload
// waits for the user there), and would get it twice.
// False if that isn't the case. Otherwise the connection is gone.
bool HttpClient::retry(Connection *c)
{
    if (!c->reused || c->answered || c->since.elapsed() >= kRetryWithinMs)
        return false;
    HttpReply *reply = c->reply;
    if (reply->m_requestDevice && c->sent > 0 && !reply->m_requestDevice->seek(0))
        return false;
    drop(c);
    connectFor(reply);
    return true;
}

void HttpClient::handleIncoming(Connection *c, const QByteArray &received, bool closed)
{
    QByteArray data = received;
    bool cleanEnd = true; // the end of the connection can end the answer
    QString why = QLatin1String("connection closed");
    if (c->tls) {
        const bool wasDone = c->tls->handshakeDone();
        data = c->tls->feed(received);
        const QByteArray out = c->tls->takeOutgoing();
        if (!out.isEmpty())
            c->socket->write(out);
        const bool failed = c->tls->failed();
        if (!wasDone) {
            if (failed)
                fail(c, c->tls->certificateRejected() ? HttpReply::CertificateRejected
                                                      : HttpReply::HandshakeFailed,
                     c->tls->errorString());
            else if (closed || c->tls->peerClosed())
                fail(c, HttpReply::HandshakeFailed, QLatin1String("connection closed in the TLS handshake"));
            else if (c->tls->handshakeDone()) {
                c->phase = Connection::Busy;
                sendRequest(c);
            }
            return;
        }
        // The answer and the end can come together: first the answer. Without
        // close_notify the end may be forged, so it ends no answer.
        cleanEnd = c->tls->peerClosed();
        closed = closed || failed || cleanEnd;
        if (failed)
            why = c->tls->errorString();
    }

    if (c->phase == Connection::Idle) {
        // Closed by the peer, or something nobody asked for.
        if (closed || !data.isEmpty())
            drop(c);
        return;
    }
    if (c->phase == Connection::Connecting) {
        if (closed)
            fail(c, HttpReply::ConnectFailed, why);
        return;
    }

    if (!data.isEmpty())
        c->answered = true;
    if (c->buffer.isEmpty())
        c->buffer = data; // no copy
    else
        c->buffer.append(data);
    switch (parse(c)) {
    case Broken:
        fail(c, HttpReply::ProtocolError, QLatin1String("invalid HTTP answer"));
        return;
    case Complete:
        complete(c, closed);
        return;
    case NeedMore:
        if (!closed)
            return;
        if (c->untilClose && cleanEnd)
            complete(c, true);
        else if (!retry(c))
            fail(c, HttpReply::RemoteClosed, why);
        return;
    }
}

HttpClient::Parsed HttpClient::parse(Connection *c)
{
    if (!c->headersDone) {
        const Parsed result = parseHeaders(c);
        if (result != Complete)
            return result;
    }
    HttpReply *reply = c->reply;
    if (c->untilClose) {
        reply->m_body.append(c->buffer);
        c->buffer.clear();
        return reply->m_body.size() > kMaxBodySize ? Broken : NeedMore;
    }
    for (;;) {
        QByteArray piece;
        bool complete = false;
        if (!c->body.take(&c->buffer, &piece, &complete))
            return Broken;
        reply->m_body.append(piece);
        if (reply->m_body.size() > kMaxBodySize)
            return Broken;
        if (complete)
            return Complete;
        if (piece.isEmpty())
            return NeedMore;
    }
}

// Complete: the headers are in, and say how the body comes.
HttpClient::Parsed HttpClient::parseHeaders(Connection *c)
{
    for (;;) {
        const int end = c->buffer.indexOf("\r\n\r\n");
        if (end > kMaxHeaderSize || (end < 0 && c->buffer.size() > kMaxHeaderSize))
            return Broken;
        if (end < 0)
            return NeedMore;
        QList<QByteArray> lines = c->buffer.left(end).split('\n');
        c->buffer.remove(0, end + 4);

        // "HTTP/1.1 200 OK"
        const QList<QByteArray> statusLine = lines.takeFirst().trimmed().split(' ');
        if (statusLine.size() < 2 || !statusLine.at(0).startsWith("HTTP/1."))
            return Broken;
        const int status = statusLine.at(1).toInt();
        if (status < 100 || status > 999)
            return Broken;
        if (status < 200)
            continue; // "100 Continue" and the like: the answer is still to come

        QHash<QByteArray, QByteArray> headers;
        foreach (const QByteArray &line, lines) {
            const int colon = line.indexOf(':');
            if (colon > 0)
                headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
        }
        if (status == 204 || status == 304) {
            c->body.startLength(0);
        } else if (headers.value("transfer-encoding").toLower().contains("chunked")) {
            c->body.startChunked();
        } else if (headers.contains("content-length")) {
            bool ok = false;
            const qint64 length = headers.value("content-length").toLongLong(&ok);
            if (!ok || length < 0 || length > kMaxBodySize)
                return Broken;
            c->body.startLength(length);
        } else {
            c->untilClose = true;
        }
        c->keepAlive = statusLine.at(0) == "HTTP/1.1" && !c->untilClose
                && !headers.value("connection").toLower().contains("close");
        c->headersDone = true;
        c->reply->m_status = status;
        return Complete;
    }
}

void HttpClient::complete(Connection *c, bool closed)
{
    // An answer before the whole body went out (403, say) stops the sending.
    if (c->sendDone && !reportProgress(c, c->reply->m_requestSize))
        return;
    HttpReply *reply = c->reply;
    c->reply = 0;
    // More than the answer, or a request not sent to its end, would get in the
    // way of the next one. Idle before finished(), whose slot may post again.
    if (c->keepAlive && !closed && c->sendDone && c->buffer.isEmpty() && c->socket->bytesToWrite() == 0) {
        c->phase = Connection::Idle;
        c->since.start();
    } else {
        drop(c);
    }
    reply->finish(HttpReply::NoError, QString());
}

void HttpClient::fail(Connection *c, HttpReply::Error error, const QString &errorString)
{
    HttpReply *reply = c->reply;
    drop(c);
    reply->finish(error, errorString);
}

void HttpClient::drop(Connection *c)
{
    m_byId.remove(c->id);
    m_bySocket.remove(c->socket);
    // First: flush() and abort() emit signals.
    c->socket->disconnect(this);
    if (c->phase != Connection::Connecting) {
        if (c->tls && c->tls->handshakeDone())
            c->socket->write(c->tls->closeNotify());
        c->socket->flush(); // an alert or close_notify, before abort() drops it
    }
    c->socket->abort();
    c->socket->deleteLater(); // its signal may be what brought us here
    delete c;
    if (m_byId.isEmpty())
        m_checkTimer.stop();
}
