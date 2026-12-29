// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TLSSESSION_H
#define TLSSESSION_H

#include <QByteArray>
#include <QSharedPointer>
#include <QString>

// Both sides of TLS, on the mbedTLS compiled into the app (the phone's OpenSSL
// 0.9.8 has no TLS 1.2 / ECDHE, which rustls and current browsers require).
// TLS 1.2 only, ECDHE-RSA or ECDHE-ECDSA with AES-GCM or ChaCha20-Poly1305.
//
// A LocalSend device's identity over https is the SHA-256 of its certificate,
// see peerFingerprint(). A server must present one, and every client is asked
// for its own: as in the official app that is mandatory unless browsers have
// to connect ("Receive via link"). A certificate that is sent must be in its
// validity period and correctly self-signed.
//
// mbedTLS never touches the socket: TlsSession works on byte buffers, and its
// user moves them between the session and a QTcpSocket.

struct TlsConfigPrivate;

// Our certificate and key, and the TLS settings, for one side. Shared by all
// sessions made with it (a session keeps it alive).
class TlsConfig
{
public:
    // Returns null (and logs why) if mbedTLS rejects the certificate or key.
    // requireClientCert: refuse clients without a certificate (alert
    // certificate_required right after the handshake).
    static QSharedPointer<TlsConfig> createServer(const QByteArray &certPem, const QByteArray &keyPem,
                                                  bool requireClientCert);
    // The same for connecting to servers. With both empty we have no
    // certificate to show.
    static QSharedPointer<TlsConfig> createClient(const QByteArray &certPem, const QByteArray &keyPem);
    ~TlsConfig();

private:
    static QSharedPointer<TlsConfig> create(int endpoint, const QByteArray &certPem,
                                            const QByteArray &keyPem, bool requirePeerCert);
    TlsConfig();
    Q_DISABLE_COPY(TlsConfig)
    friend class TlsSession;
    TlsConfigPrivate *d;
};

struct TlsSessionPrivate;

// One per connection.
class TlsSession
{
public:
    explicit TlsSession(const QSharedPointer<TlsConfig> &config);
    ~TlsSession();

    // Pins the peer to this certificate fingerprint (any case; empty: any
    // certificate will do). Before the first feed().
    void setExpectedFingerprint(const QString &fingerprint);

    // Takes bytes received from the socket; runs the handshake and returns
    // the application data decrypted so far (often empty). Afterwards check
    // failed(), and write takeOutgoing() to the socket. A client starts the
    // handshake with feed(QByteArray()).
    QByteArray feed(const QByteArray &ciphertext);
    // Bytes to write to the socket (handshake records, alerts).
    QByteArray takeOutgoing();
    // Encrypts application data; the result goes to the socket. Empty unless
    // the handshake is done.
    QByteArray encrypt(const QByteArray &plaintext);
    // The close_notify alert, to send before closing the connection.
    QByteArray closeNotify();

    bool handshakeDone() const;
    // A fatal error: the connection has to be dropped.
    bool failed() const;
    // failed() because of the peer's certificate: it is missing or invalid,
    // or not the expected one.
    bool certificateRejected() const;
    // The peer sent close_notify (a normal end, not an error).
    bool peerClosed() const;
    QString errorString() const;
    // The SHA-256 (uppercase hex) of the peer's certificate, after the
    // handshake. Empty if it sent none (a client that didn't have to).
    QString peerFingerprint() const;
    // "TLSv1.2", "TLS-ECDHE-RSA-WITH-AES-128-GCM-SHA256" (after the handshake).
    QString version() const;
    QString ciphersuite() const;

private:
    Q_DISABLE_COPY(TlsSession)
    TlsSessionPrivate *d;
};

#endif // TLSSESSION_H
