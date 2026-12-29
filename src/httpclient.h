// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSharedPointer>
#include <QString>
#include <QTimer>
#include <QUrl>

class HttpClient;
class QIODevice;
class QTcpSocket;
class TlsConfig;

// The answer to one HttpClient::post(). It belongs to the client; whoever
// posted deletes it with deleteLater(). Deleting an unfinished one ends its
// request without a signal.
class HttpReply : public QObject
{
    Q_OBJECT
public:
    // HandshakeFailed: connected, but no TLS came about, other than because of
    // the certificate; the peer may speak plain http.
    // A status like 403 is not an error.
    enum Error { NoError, ConnectFailed, HandshakeFailed, CertificateRejected,
                 RemoteClosed, ProtocolError, ReadError, TimedOut, Aborted };

    ~HttpReply();

    QUrl url() const { return m_url; }
    // 0 until the answer's headers are in.
    int status() const { return m_status; }
    QByteArray body() const { return m_body; }
    Error error() const { return m_error; }
    QString errorString() const { return m_errorString; }
    // The SHA-256 (uppercase hex) of the peer's certificate; empty over http.
    QString peerFingerprint() const { return m_peerFingerprint; }
    // As given to post().
    QString expectedFingerprint() const { return m_expectedFingerprint; }
    bool isFinished() const { return m_finished; }

    // For the whole request, from now on. There is none by default.
    void setTimeout(int ms);
    // Ends the request: finished() comes at once. Does nothing if finished.
    void abort();

signals:
    // Bytes of the body the system has taken; never goes back. The last one
    // of a body sent to its end is (total, total).
    void uploadProgress(qint64 sent, qint64 total);
    // Exactly once, never from inside post(). The slot may delete the reply.
    void finished();

private slots:
    void onTimeout();

private:
    friend class HttpClient;
    explicit HttpReply(HttpClient *client);
    void finish(Error error, const QString &errorString);

    QPointer<HttpClient> m_client;
    QUrl m_url;
    QByteArray m_contentType;
    QByteArray m_requestBody;
    QIODevice *m_requestDevice; // instead of m_requestBody; our child
    qint64 m_requestSize;
    qint64 m_progress;          // last reported, -1: nothing yet
    QString m_expectedFingerprint;
    int m_status;
    QByteArray m_body;
    Error m_error;
    QString m_errorString;
    QString m_peerFingerprint;
    bool m_finished;
    QTimer m_timer;
};

// A small HTTP/1.1 client for LocalSend requests: POST over plain http, or
// https through TlsSession (mbedTLS, with our certificate from
// ClientIdentity), so it needs nothing from the phone's OpenSSL.
//
// Over https the peer must have a valid self-signed certificate, and with an
// expected fingerprint exactly that one. This is checked before any byte of
// the request is sent.
//
// Connections are kept for a few seconds and used again for the same scheme,
// host and port, if the peer's certificate is the expected one. Everything
// runs on the GUI thread.
class HttpClient : public QObject
{
    Q_OBJECT
public:
    explicit HttpClient(QObject *parent = 0);
    ~HttpClient();

    // expectedFingerprint (any case) pins the peer; it is ignored over http.
    HttpReply *post(const QUrl &url, const QByteArray &contentType, const QByteArray &body,
                    const QString &expectedFingerprint = QString());

    // The same with a body of size bytes from an open device, read as it is
    // sent. The reply takes the device over.
    HttpReply *post(const QUrl &url, const QByteArray &contentType, QIODevice *body, qint64 size,
                    const QString &expectedFingerprint = QString());

    // While false (offline), requests fail at once: a socket could open the
    // system's connection dialog. True at first.
    void setAccessible(bool accessible);
    // Closes the connections kept for later, when the network changes.
    void closeIdle();

    // How long connecting may take, with the TLS handshake. For the tests.
    void setConnectTimeout(int ms) { m_connectTimeoutMs = ms; }

private slots:
    void startQueued();
    void onConnected();
    void onReadyRead();
    void onBytesWritten();
    void onSendTimer();
    void onSocketError();
    void onDisconnected();
    void onHandshakeTimer();
    void onCheckTimer();

private:
    friend class HttpReply;
    struct Connection;
    enum Parsed { NeedMore, Complete, Broken };

    HttpReply *enqueue(const QUrl &url, const QByteArray &contentType, qint64 size,
                       const QString &expectedFingerprint);
    void start(HttpReply *reply);
    void connectFor(HttpReply *reply);
    Connection *takeIdle(const HttpReply *reply);
    // Ends a request from outside: abort(), a timeout, or the reply's deletion.
    void cancel(HttpReply *reply);
    void queueHandshake(Connection *c);
    void sendRequest(Connection *c);
    void sendMore(Connection *c);
    void queueSending(Connection *c);
    // False if a slot ended the request.
    bool reportProgress(Connection *c, qint64 sent);
    bool retry(Connection *c);
    void write(Connection *c, const QByteArray &data);
    void socketClosed(Connection *c);
    // Bytes from the peer; closed: no more will come.
    void handleIncoming(Connection *c, const QByteArray &received, bool closed);
    Parsed parse(Connection *c);
    Parsed parseHeaders(Connection *c);
    // These two may delete the connection, and end with the reply's
    // finished(): nothing may be touched after them.
    void complete(Connection *c, bool closed);
    void fail(Connection *c, HttpReply::Error error, const QString &errorString);
    void drop(Connection *c);
    Connection *senderConnection() const;

    QSharedPointer<TlsConfig> m_tlsConfig; // made for the first https request
    QList<HttpReply *> m_queued;           // posted, start with the next event loop turn
    QHash<quint32, Connection *> m_byId;
    QHash<QTcpSocket *, Connection *> m_bySocket;
    quint32 m_nextId;
    // Connections with a TLS handshake step to run, one per timeout, as in
    // HttpServer: a step can take long enough to be felt, and a subnet scan
    // connects to many devices at once.
    QList<quint32> m_handshakes;
    QTimer m_handshakeTimer;
    QTimer m_sendTimer;  // the next piece of a body, with the next event loop turn
    QTimer m_checkTimer; // connect timeouts, idle connections
    int m_connectTimeoutMs;
    bool m_accessible;
};

#endif // HTTPCLIENT_H
