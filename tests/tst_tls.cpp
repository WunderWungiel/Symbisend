// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tst_tls.h"

#include <QtTest>

#include "tlssession.h"

// Moves what each side wants to send into the other, until both are silent.
static void pump(TlsSession &client, TlsSession &server)
{
    forever {
        const QByteArray toServer = client.takeOutgoing();
        const QByteArray toClient = server.takeOutgoing();
        if (toServer.isEmpty() && toClient.isEmpty())
            return;
        if (!toServer.isEmpty())
            server.feed(toServer);
        if (!toClient.isEmpty())
            client.feed(toClient);
    }
}

static void handshake(TlsSession &client, TlsSession &server)
{
    client.feed(QByteArray()); // the ClientHello
    pump(client, server);
}

static QSharedPointer<TlsConfig> serverConfig(const TestCert &cert)
{
    return TlsConfig::createServer(cert.certPem, cert.keyPem, true);
}

static QSharedPointer<TlsConfig> clientConfig(const TestCert &cert)
{
    return TlsConfig::createClient(cert.certPem, cert.keyPem);
}

void TestTls::initTestCase()
{
    m_client = makeTestCert(RsaKey);
    m_server = makeTestCert(RsaKey);
    QCOMPARE(m_client.fingerprint.size(), 64);
    QCOMPARE(m_server.fingerprint.size(), 64);
}

void TestTls::handshakeRsa()
{
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(m_server));
    handshake(client, server);
    QVERIFY2(client.handshakeDone(), qPrintable(client.errorString()));
    QVERIFY2(server.handshakeDone(), qPrintable(server.errorString()));
    QCOMPARE(client.peerFingerprint(), m_server.fingerprint);
    QCOMPARE(server.peerFingerprint(), m_client.fingerprint);
    QCOMPARE(client.version(), QString::fromLatin1("TLSv1.2"));
}

void TestTls::handshakeEcServer()
{
    const TestCert ec = makeTestCert(EcKey);
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(ec));
    handshake(client, server);
    QVERIFY2(client.handshakeDone(), qPrintable(client.errorString()));
    QVERIFY2(server.handshakeDone(), qPrintable(server.errorString()));
    QCOMPARE(client.peerFingerprint(), ec.fingerprint);
    QCOMPARE(server.peerFingerprint(), m_client.fingerprint);
    QVERIFY2(client.ciphersuite().contains(QLatin1String("ECDHE-ECDSA")),
             qPrintable(client.ciphersuite()));
}

// By far the fastest on the phones: 7 MB/s on the 808 (AES-GCM: 1.6) and 17
// on the N9 (AES-GCM: 2.5).
void TestTls::prefersChaCha()
{
    TlsSession client(clientConfig(m_client));
    client.feed(QByteArray());
    const QByteArray hello = client.takeOutgoing();
    // Record header 5, handshake header 4, version 2, random 32, no session id.
    QCOMPARE(int(hello.at(43)), 0);
    // The first two suites offered: ECDHE-RSA and ECDHE-ECDSA with ChaCha20.
    QList<QByteArray> first;
    first << hello.mid(46, 2) << hello.mid(48, 2);
    QVERIFY2(first.contains(QByteArray("\xcc\xa8")), hello.mid(44, 20).toHex().constData());
    QVERIFY2(first.contains(QByteArray("\xcc\xa9")), hello.mid(44, 20).toHex().constData());
}

void TestTls::dataBothWays()
{
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(m_server));
    handshake(client, server);
    QByteArray up, down;
    for (int i = 0; i < 100000; ++i) {
        up.append(char(i * 7 + i / 256));
        down.append(char(i * 13 + i / 256));
    }
    QVERIFY(server.feed(client.encrypt(up)) == up);
    QVERIFY(client.feed(server.encrypt(down)) == down);
}

void TestTls::pinMatches()
{
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(m_server));
    client.setExpectedFingerprint(m_server.fingerprint.toLower());
    handshake(client, server);
    QVERIFY2(client.handshakeDone(), qPrintable(client.errorString()));
    QVERIFY(!client.failed());
    QVERIFY(!client.certificateRejected());
}

void TestTls::pinMismatch()
{
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(m_server));
    client.setExpectedFingerprint(QString(64, QLatin1Char('A')));
    handshake(client, server);
    QVERIFY(client.failed());
    QVERIFY(client.certificateRejected());
    QVERIFY(!client.handshakeDone());
    QVERIFY(client.encrypt("secret").isEmpty());
    QVERIFY(server.failed()); // it got our alert
}

void TestTls::refused(const TestCert &serverCert)
{
    TlsSession client(clientConfig(m_client));
    TlsSession server(serverConfig(serverCert));
    handshake(client, server);
    QVERIFY(client.failed());
    QVERIFY(client.certificateRejected());
    QVERIFY(!client.handshakeDone());
}

void TestTls::expiredServer()
{
    refused(makeTestCert(RsaKey, "20000101000000", "20010101000000"));
}

void TestTls::notYetValidServer()
{
    refused(makeTestCert(RsaKey, "40000101000000", "40960101000000"));
}

void TestTls::notTls()
{
    TlsSession client(clientConfig(m_client));
    client.feed(QByteArray());
    QVERIFY(!client.takeOutgoing().isEmpty());
    client.feed("HTTP/1.1 400 Bad Request\r\n\r\n");
    QVERIFY(client.failed());
    QVERIFY(!client.certificateRejected());
}

void TestTls::serverRequiresCert()
{
    TlsSession client(TlsConfig::createClient(QByteArray(), QByteArray()));
    TlsSession server(serverConfig(m_server));
    handshake(client, server);
    QVERIFY(server.failed());
    QVERIFY(client.failed()); // the server's alert
    QVERIFY(!client.certificateRejected());
}
