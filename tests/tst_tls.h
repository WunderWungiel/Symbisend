// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TST_TLS_H
#define TST_TLS_H

#include <QObject>

#include "testcerts.h"

// TlsSession: a client and a server connected in memory.
class TestTls : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void handshakeRsa();
    void handshakeEcServer();
    void prefersChaCha();
    void dataBothWays();
    void pinMatches();
    void pinMismatch();
    void expiredServer();
    void notYetValidServer();
    void notTls();
    void serverRequiresCert();

private:
    // Runs the handshake with a server that has this certificate, and checks
    // that the client refuses it.
    void refused(const TestCert &serverCert);

    TestCert m_client, m_server; // RSA
};

#endif // TST_TLS_H
