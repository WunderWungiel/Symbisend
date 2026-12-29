// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fakepeer.h"

#include <QTcpSocket>

#include "tlssession.h"

struct FakePeer::Client
{
    Client() : socket(0), tls(0), inBody(false), ignore(false), length(0) {}
    ~Client() { delete tls; }

    QTcpSocket *socket;
    TlsSession *tls;
    QByteArray buffer;
    bool inBody;
    bool ignore;
    Request request;
    int length;
};

QByteArray httpAnswer(int status, const QByteArray &body)
{
    return "HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: "
            + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

FakePeer::FakePeer(QObject *parent)
    : QObject(parent)
{
    init();
}

FakePeer::FakePeer(const TestCert &cert, QObject *parent)
    : QObject(parent), m_tls(TlsConfig::createServer(cert.certPem, cert.keyPem, true))
{
    init();
}

FakePeer::~FakePeer()
{
    foreach (Client *c, m_clients) {
        c->socket->disconnect(this);
        delete c;
    }
}

void FakePeer::init()
{
    answer = httpAnswer(200, "ok");
    silent = false;
    closeAfterAnswer = false;
    answerEarly = false;
    stopReading = false;
    closeAtRequest = 0;
    started = 0;
    closed = 0;
    connections = 0;
    plainBytes = 0;
    connect(&m_server, SIGNAL(newConnection()), this, SLOT(onNewConnection()));
    m_server.listen(QHostAddress::LocalHost);
}

QUrl FakePeer::url(const QByteArray &pathAndQuery) const
{
    return QUrl::fromEncoded((m_tls ? "https://127.0.0.1:" : "http://127.0.0.1:")
                             + QByteArray::number(m_server.serverPort()) + pathAndQuery);
}

void FakePeer::onNewConnection()
{
    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        ++connections;
        Client *c = new Client;
        c->socket = socket;
        if (m_tls)
            c->tls = new TlsSession(m_tls);
        m_clients.insert(socket, c);
        connect(socket, SIGNAL(readyRead()), this, SLOT(onReadyRead()));
        connect(socket, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
    }
}

void FakePeer::closeAll()
{
    foreach (QTcpSocket *socket, m_clients.keys())
        socket->abort(); // onDisconnected() deletes its Client
}

void FakePeer::onDisconnected()
{
    ++closed;
    QTcpSocket *socket = static_cast<QTcpSocket *>(sender());
    delete m_clients.take(socket);
    socket->deleteLater();
}

void FakePeer::onReadyRead()
{
    Client *c = m_clients.value(static_cast<QTcpSocket *>(sender()));
    if (!c)
        return;
    QByteArray data = c->socket->readAll();
    if (silent)
        return;
    if (c->tls) {
        data = c->tls->feed(data);
        const QByteArray out = c->tls->takeOutgoing();
        if (!out.isEmpty())
            c->socket->write(out);
    } else if (data.startsWith('\x16')) {
        // A TLS ClientHello: what an http server says to that.
        c->socket->write("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n");
        c->socket->disconnectFromHost();
        return;
    }
    if (!data.isEmpty())
        received(c, data);
}

void FakePeer::received(Client *c, const QByteArray &data)
{
    plainBytes += data.size();
    if (c->ignore)
        return;
    c->buffer.append(data);
    if (!c->inBody) {
        const int end = c->buffer.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        QList<QByteArray> lines = c->buffer.left(end).split('\n');
        c->buffer.remove(0, end + 4);
        c->request = Request();
        c->request.line = lines.takeFirst().trimmed();
        foreach (const QByteArray &line, lines) {
            const int colon = line.indexOf(':');
            c->request.headers.insert(line.left(colon).trimmed().toLower(),
                                      line.mid(colon + 1).trimmed());
        }
        if (c->tls)
            c->request.peerFingerprint = c->tls->peerFingerprint();
        c->length = c->request.headers.value("content-length").toInt();
        c->inBody = true;
        if (++started == closeAtRequest) {
            c->socket->abort(); // deletes c
            return;
        }
        if (stopReading) {
            c->socket->disconnect(SIGNAL(readyRead()), this);
            c->socket->setReadBufferSize(1);
            return;
        }
        if (answerEarly) {
            c->ignore = true;
            send(c, answer);
            return;
        }
    }
    if (c->buffer.size() < c->length)
        return;
    c->request.body = c->buffer.left(c->length);
    c->buffer.remove(0, c->length);
    c->inBody = false;
    requests.append(c->request);
    send(c, answer);
    if (closeAfterAnswer) {
        if (c->tls)
            c->socket->write(c->tls->closeNotify());
        c->socket->disconnectFromHost();
    }
}

void FakePeer::send(Client *c, const QByteArray &data)
{
    if (data.isEmpty())
        return;
    c->socket->write(c->tls ? c->tls->encrypt(data) : data);
}
