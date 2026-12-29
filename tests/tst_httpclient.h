// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TST_HTTPCLIENT_H
#define TST_HTTPCLIENT_H

#include <QObject>

#include "testcerts.h"

class HttpReply;

// HttpClient against FakePeer, and against our own HttpServer.
class TestHttpClient : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void httpPost();
    void httpsPost();
    void chunkedAnswer();
    void untilCloseAnswer();
    void skips100();
    void noContent();
    void encodedQuery();
    void keepAliveReused();
    void otherPinNotReused();
    void pinMismatch();
    void refused();
    void refusedQuietly();
    void offline();
    void httpsToHttpServer();
    void silentPeer();
    void connectTimeout();
    void abortInHandshake();
    void deleteInFinished();
    void hugeHeaders();
    void againstHttpServer();
    void uploadFile();
    void uploadEmpty();
    void uploadBoundedMemory();
    void uploadShortFile();
    void uploadGrownFile();
    void earlyAnswer();
    void staleKeepAlive();
    void lateCloseNotRetried();
    void freshCloseNotRetried();

private:
    TestCert m_cert;       // the peer's
    QString m_fingerprint; // ours
};

// Deletes the reply in its finished() slot, and posts again.
class DeletingPoster : public QObject
{
    Q_OBJECT
public:
    DeletingPoster() : client(0), second(0) {}
    class HttpClient *client;
    class QUrl *url;
    HttpReply *second;
public slots:
    void onFinished();
};

#endif // TST_HTTPCLIENT_H
