// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FAKEPEER_H
#define FAKEPEER_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QStringList>
#include <QTcpServer>
#include <QUrl>

#include "testcerts.h"

class QTcpSocket;
class TlsConfig;
class TlsSession;

// A scriptable HTTP(S) server on a free localhost port. It answers with the
// raw bytes the test sets, right or wrong.
class FakePeer : public QObject
{
    Q_OBJECT
public:
    struct Request
    {
        QByteArray line; // "POST /path?query HTTP/1.1"
        QHash<QByteArray, QByteArray> headers; // lower-case names
        QByteArray body;
        QString peerFingerprint; // of the client's certificate
    };

    explicit FakePeer(QObject *parent = 0);                       // http
    explicit FakePeer(const TestCert &cert, QObject *parent = 0); // https
    ~FakePeer();

    QUrl url(const QByteArray &pathAndQuery = "/") const;

    // Set by the test.
    QByteArray answer;     // to every request; 200 "ok" by default, empty: none
    bool silent;           // accept connections, never send anything
    bool closeAfterAnswer;
    bool answerEarly;      // right after the headers; the rest is ignored
    bool stopReading;      // take nothing more from connections made from now on
    int closeAtRequest;    // drop the connection when the headers of this request
                           // (counted from 1, over all connections) are in

    // What came in.
    int connections;
    QList<Request> requests;
    int plainBytes;        // request bytes, after decryption
    int started;           // requests whose headers came in
    int closed;            // connections that ended

public slots:
    void closeAll();       // drop all connections

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

private:
    struct Client;
    void init();
    void received(Client *c, const QByteArray &data);
    void send(Client *c, const QByteArray &data);

    QTcpServer m_server;
    QSharedPointer<TlsConfig> m_tls;
    QHash<QTcpSocket *, Client *> m_clients;
};

QByteArray httpAnswer(int status, const QByteArray &body);

#endif // FAKEPEER_H
