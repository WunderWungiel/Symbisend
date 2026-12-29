// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tst_httpclient.h"

#include <QBuffer>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>
#include <QUrl>
#include <QtTest>

#include "clientidentity.h"
#include "fakepeer.h"
#include "httpclient.h"
#include "httpserver.h"

static const char kJson[] = "application/json";

// Runs the event loop until the reply is finished, at most 10 s.
static bool wait(HttpReply *reply)
{
    if (reply->isFinished())
        return true;
    QEventLoop loop;
    QObject::connect(reply, SIGNAL(finished()), &loop, SLOT(quit()));
    QTimer::singleShot(10000, &loop, SLOT(quit()));
    loop.exec();
    return reply->isFinished();
}

static quint16 freePort()
{
    QTcpServer server;
    server.listen(QHostAddress::LocalHost);
    return server.serverPort();
}

void TestHttpClient::initTestCase()
{
    m_cert = makeTestCert(RsaKey);
    m_fingerprint = ClientIdentity::install();
    QCOMPARE(m_fingerprint.size(), 64);
}

void TestHttpClient::httpPost()
{
    FakePeer peer;
    HttpClient client;
    HttpReply *reply = client.post(peer.url("/path"), kJson, "{\"a\":1}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->status(), 200);
    QCOMPARE(reply->body(), QByteArray("ok"));
    QVERIFY(reply->peerFingerprint().isEmpty());
    QCOMPARE(peer.requests.size(), 1);
    const FakePeer::Request r = peer.requests.first();
    QCOMPARE(r.line, QByteArray("POST /path HTTP/1.1"));
    QCOMPARE(r.body, QByteArray("{\"a\":1}"));
    QCOMPARE(r.headers.value("content-length"), QByteArray("7"));
    QCOMPARE(r.headers.value("content-type"), QByteArray(kJson));
    QCOMPARE(r.headers.value("connection"), QByteArray("keep-alive"));
    QCOMPARE(r.headers.value("host"), "127.0.0.1:" + QByteArray::number(peer.url().port()));
}

void TestHttpClient::httpsPost()
{
    FakePeer peer(m_cert);
    HttpClient client;
    HttpReply *reply = client.post(peer.url("/path"), kJson, "{}", m_cert.fingerprint.toLower());
    QVERIFY(wait(reply));
    QVERIFY2(reply->error() == HttpReply::NoError, qPrintable(reply->errorString()));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(reply->body(), QByteArray("ok"));
    QCOMPARE(reply->peerFingerprint(), m_cert.fingerprint);
    QCOMPARE(reply->expectedFingerprint(), m_cert.fingerprint.toLower());
    QCOMPARE(peer.requests.size(), 1);
    QCOMPARE(peer.requests.first().body, QByteArray("{}"));
    QCOMPARE(peer.requests.first().peerFingerprint, m_fingerprint);
}

void TestHttpClient::chunkedAnswer()
{
    FakePeer peer;
    peer.answer = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n2\r\nde\r\n0\r\n\r\n";
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->body(), QByteArray("abcde"));
}

void TestHttpClient::untilCloseAnswer()
{
    FakePeer peer;
    peer.answer = "HTTP/1.1 200 OK\r\n\r\nall of it";
    peer.closeAfterAnswer = true;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->status(), 200);
    QCOMPARE(reply->body(), QByteArray("all of it"));
}

void TestHttpClient::skips100()
{
    FakePeer peer;
    peer.answer = "HTTP/1.1 100 Continue\r\n\r\n" + httpAnswer(403, "no");
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->status(), 403);
    QCOMPARE(reply->body(), QByteArray("no"));
}

void TestHttpClient::noContent()
{
    FakePeer peer;
    peer.answer = "HTTP/1.1 204 No Content\r\n\r\n";
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    reply->setTimeout(3000);
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->status(), 204);
}

void TestHttpClient::encodedQuery()
{
    FakePeer peer;
    HttpClient client;
    HttpReply *reply = client.post(peer.url("/p?pin=a%2Bb&x=1"), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(peer.requests.size(), 1);
    QCOMPARE(peer.requests.first().line, QByteArray("POST /p?pin=a%2Bb&x=1 HTTP/1.1"));
}

void TestHttpClient::keepAliveReused()
{
    FakePeer peer(m_cert);
    HttpClient client;
    for (int i = 0; i < 2; ++i) {
        HttpReply *reply = client.post(peer.url(), kJson, "{}", m_cert.fingerprint);
        QVERIFY(wait(reply));
        QCOMPARE(reply->status(), 200);
        QCOMPARE(reply->peerFingerprint(), m_cert.fingerprint);
    }
    QCOMPARE(peer.requests.size(), 2);
    QCOMPARE(peer.connections, 1);
    client.closeIdle();
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    QCOMPARE(peer.connections, 2);
}

void TestHttpClient::otherPinNotReused()
{
    FakePeer peer(m_cert);
    HttpClient client;
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    HttpReply *reply = client.post(peer.url(), kJson, "{}", QString(64, QLatin1Char('A')));
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::CertificateRejected);
    QCOMPARE(peer.connections, 2);
    QCOMPARE(peer.requests.size(), 1);
}

void TestHttpClient::pinMismatch()
{
    FakePeer peer(m_cert);
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}", QString(64, QLatin1Char('A')));
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::CertificateRejected);
    QCOMPARE(reply->status(), 0);
    QTest::qWait(100);
    QCOMPARE(peer.plainBytes, 0);
}

void TestHttpClient::refused()
{
    HttpClient client;
    HttpReply *reply = client.post(QUrl(QString::fromLatin1("http://127.0.0.1:%1/").arg(freePort())),
                                   kJson, "{}");
    QVERIFY(!reply->isFinished()); // not inside post()
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::ConnectFailed);
}

static int g_warnings = 0;

static void countWarnings(QtMsgType type, const char *)
{
    if (type != QtDebugMsg)
        ++g_warnings;
}

// A subnet scan meets hundreds of these: nothing may go to the log.
void TestHttpClient::refusedQuietly()
{
    HttpClient client;
    HttpReply *reply = client.post(QUrl(QString::fromLatin1("https://127.0.0.1:%1/").arg(freePort())),
                                   kJson, "{}");
    g_warnings = 0;
    QtMsgHandler old = qInstallMsgHandler(countWarnings);
    const bool finished = wait(reply);
    qInstallMsgHandler(old);
    QVERIFY(finished);
    QCOMPARE(reply->error(), HttpReply::ConnectFailed);
    QCOMPARE(g_warnings, 0);
}

void TestHttpClient::offline()
{
    FakePeer peer;
    HttpClient client;
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    client.setAccessible(false);
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(!reply->isFinished());
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::ConnectFailed);
    QCOMPARE(peer.connections, 1); // nor was the kept connection used
    QCOMPARE(peer.requests.size(), 1);
    client.setAccessible(true);
    reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->status(), 200);
}

void TestHttpClient::httpsToHttpServer()
{
    FakePeer peer; // http
    QUrl url = peer.url();
    url.setScheme(QLatin1String("https"));
    HttpClient client;
    HttpReply *reply = client.post(url, kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::HandshakeFailed);
}

void TestHttpClient::silentPeer()
{
    FakePeer peer;
    peer.silent = true;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    reply->setTimeout(300);
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::TimedOut);
}

void TestHttpClient::connectTimeout()
{
    FakePeer peer(m_cert);
    peer.silent = true;
    HttpClient client;
    client.setConnectTimeout(300);
    QElapsedTimer t;
    t.start();
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::TimedOut);
    QVERIFY2(t.elapsed() < 3000, qPrintable(QString::number(t.elapsed())));
}

void TestHttpClient::abortInHandshake()
{
    FakePeer peer(m_cert);
    peer.silent = true;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QSignalSpy spy(reply, SIGNAL(finished()));
    QTest::qWait(200); // connected, ClientHello sent
    QCOMPARE(peer.connections, 1);
    QCOMPARE(spy.count(), 0);
    reply->abort();
    QCOMPARE(spy.count(), 1); // at once
    QCOMPARE(reply->error(), HttpReply::Aborted);
    reply->abort();
    QTest::qWait(200);
    QCOMPARE(spy.count(), 1);
}

void DeletingPoster::onFinished()
{
    delete sender();
    second = client->post(*url, kJson, "second");
}

void TestHttpClient::deleteInFinished()
{
    FakePeer peer(m_cert);
    HttpClient client;
    QUrl url = peer.url();
    DeletingPoster poster;
    poster.client = &client;
    poster.url = &url;
    HttpReply *first = client.post(url, kJson, "first");
    connect(first, SIGNAL(finished()), &poster, SLOT(onFinished()));
    QElapsedTimer t;
    t.start();
    while (!poster.second && t.elapsed() < 10000)
        QTest::qWait(10);
    QVERIFY(poster.second);
    QVERIFY(wait(poster.second));
    QCOMPARE(poster.second->status(), 200);
    QCOMPARE(peer.requests.size(), 2);
    QCOMPARE(peer.requests.last().body, QByteArray("second"));

    // An unfinished one: its connection goes, without a signal.
    peer.silent = true;
    HttpReply *third = client.post(url, kJson, "third");
    QSignalSpy spy(third, SIGNAL(finished()));
    QTest::qWait(50);
    delete third;
    QTest::qWait(50);
    QCOMPARE(spy.count(), 0);
}

void TestHttpClient::hugeHeaders()
{
    FakePeer peer;
    peer.answer = "HTTP/1.1 200 OK\r\nX: " + QByteArray(20 * 1024, 'x') + "\r\nContent-Length: 0\r\n\r\n";
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::ProtocolError);
}

namespace {
class EchoHandler : public HttpHandler
{
public:
    bool handles(const HttpRequest &request) const { return request.path == QLatin1String("/echo"); }
    HttpResponse handleRequest(const HttpRequest &request)
    {
        fingerprint = request.peerFingerprint;
        return HttpResponse(200, request.body);
    }
    QString fingerprint;
};
}

void TestHttpClient::againstHttpServer()
{
    EchoHandler handler;
    HttpServer server;
    server.addHandler(&handler);
    const quint16 port = freePort();
    QVERIFY(server.listen(port, true, true));
    QVERIFY(server.isHttps());
    HttpClient client;
    HttpReply *reply = client.post(QUrl(QString::fromLatin1("https://127.0.0.1:%1/echo").arg(port)),
                                   kJson, "hello", m_fingerprint);
    QVERIFY(wait(reply));
    QVERIFY2(reply->error() == HttpReply::NoError, qPrintable(reply->errorString()));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(reply->body(), QByteArray("hello"));
    QCOMPARE(handler.fingerprint, m_fingerprint);
}

static QByteArray testData(int size)
{
    QByteArray data(size, '\0');
    for (int i = 0; i < size; ++i)
        data[i] = char(i * 7 + i / 256 + i / 65536);
    return data;
}

// A file of these bytes for post(), which takes it over.
static QBuffer *testFile(const QByteArray &data)
{
    QBuffer *buffer = new QBuffer;
    buffer->setData(data);
    buffer->open(QIODevice::ReadOnly);
    return buffer;
}

static const char kBinary[] = "application/octet-stream";

void TestHttpClient::uploadFile()
{
    const int size = 3 * 1024 * 1024;
    const QByteArray data = testData(size);
    FakePeer peer(m_cert);
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(data), size, m_cert.fingerprint);
    QSignalSpy progress(reply, SIGNAL(uploadProgress(qint64,qint64)));
    QVERIFY(wait(reply));
    QVERIFY2(reply->error() == HttpReply::NoError, qPrintable(reply->errorString()));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(peer.requests.size(), 1);
    QVERIFY(peer.requests.first().body == data);
    QVERIFY(progress.count() > 5);
    qint64 last = 0;
    for (int i = 0; i < progress.count(); ++i) {
        const qint64 sent = progress.at(i).at(0).toLongLong();
        QVERIFY(sent >= last);
        QCOMPARE(progress.at(i).at(1).toLongLong(), qint64(size));
        last = sent;
    }
    QCOMPARE(last, qint64(size));
}

void TestHttpClient::uploadEmpty()
{
    FakePeer peer;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(QByteArray()), 0);
    QVERIFY(wait(reply));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(peer.requests.size(), 1);
    QCOMPARE(peer.requests.first().headers.value("content-length"), QByteArray("0"));
}

void TestHttpClient::uploadBoundedMemory()
{
    // More than the system's socket buffers can swallow.
    const int size = 32 * 1024 * 1024;
    FakePeer peer;
    peer.stopReading = true;
    HttpClient client;
    QBuffer *file = testFile(QByteArray(size, 'x'));
    HttpReply *reply = client.post(peer.url(), kBinary, file, size);
    qint64 sent = 0;
    QSignalSpy progress(reply, SIGNAL(uploadProgress(qint64,qint64)));
    QTest::qWait(1000);
    QVERIFY(!reply->isFinished());
    if (!progress.isEmpty())
        sent = progress.last().at(0).toLongLong();
    // What the system took is not in our memory.
    QVERIFY2(file->pos() - sent <= 256 * 1024,
             qPrintable(QString::fromLatin1("read %1, sent %2").arg(file->pos()).arg(sent)));
    const qint64 before = file->pos();
    QTest::qWait(300);
    QCOMPARE(file->pos(), before); // it has stopped
    QVERIFY(before < size);
}

void TestHttpClient::uploadShortFile()
{
    const QByteArray data = testData(100000);
    FakePeer peer(m_cert);
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(data), data.size() + 10);
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::ReadError);
    QTest::qWait(100);
    QCOMPARE(peer.requests.size(), 0);
    QCOMPARE(peer.closed, 1);
}

void TestHttpClient::uploadGrownFile()
{
    const QByteArray data = testData(100000);
    FakePeer peer(m_cert);
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(data), 70000);
    QVERIFY(wait(reply));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(peer.requests.size(), 1);
    QVERIFY(peer.requests.first().body == data.left(70000));
    QTest::qWait(100);
    // Nothing after it: the connection still works.
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    QCOMPARE(peer.requests.last().body, QByteArray("{}"));
}

void TestHttpClient::earlyAnswer()
{
    const int size = 3 * 1024 * 1024;
    FakePeer peer(m_cert);
    peer.answer = httpAnswer(403, "no");
    peer.answerEarly = true;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(testData(size)), size);
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::NoError);
    QCOMPARE(reply->status(), 403);
    QCOMPARE(reply->body(), QByteArray("no"));
    QVERIFY(peer.plainBytes < size);
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    QCOMPARE(peer.connections, 2);
}

void TestHttpClient::staleKeepAlive()
{
    const QByteArray data = testData(300000);
    FakePeer peer(m_cert);
    peer.closeAtRequest = 2;
    HttpClient client;
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    QCOMPARE(peer.connections, 1);
    HttpReply *reply = client.post(peer.url(), kBinary, testFile(data), data.size());
    QSignalSpy progress(reply, SIGNAL(uploadProgress(qint64,qint64)));
    QVERIFY(wait(reply));
    QVERIFY2(reply->error() == HttpReply::NoError, qPrintable(reply->errorString()));
    QCOMPARE(reply->status(), 200);
    QCOMPARE(peer.connections, 2);
    QCOMPARE(peer.requests.size(), 2);
    QVERIFY(peer.requests.last().body == data);
    qint64 last = 0;
    for (int i = 0; i < progress.count(); ++i) {
        QVERIFY(progress.at(i).at(0).toLongLong() >= last);
        last = progress.at(i).at(0).toLongLong();
    }
    QCOMPARE(last, qint64(data.size()));
}

// The peer took the request, and went away while its user was deciding.
void TestHttpClient::lateCloseNotRetried()
{
    FakePeer peer(m_cert);
    HttpClient client;
    QVERIFY(wait(client.post(peer.url(), kJson, "{}")));
    peer.answer.clear();
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QTimer::singleShot(2500, &peer, SLOT(closeAll()));
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::RemoteClosed);
    QTest::qWait(100);
    QCOMPARE(peer.connections, 1);
    QCOMPARE(peer.requests.size(), 2);
}

void TestHttpClient::freshCloseNotRetried()
{
    FakePeer peer(m_cert);
    peer.closeAtRequest = 1;
    HttpClient client;
    HttpReply *reply = client.post(peer.url(), kJson, "{}");
    QVERIFY(wait(reply));
    QCOMPARE(reply->error(), HttpReply::RemoteClosed);
    QTest::qWait(100);
    QCOMPARE(peer.connections, 1);
}
