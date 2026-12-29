// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TESTCERTS_H
#define TESTCERTS_H

#include <QByteArray>
#include <QString>

// A self-signed certificate like those of LocalSend devices.
struct TestCert
{
    QByteArray certPem, keyPem;
    QString fingerprint; // SHA-256 of the DER form, uppercase hex
};

enum TestKey { RsaKey, EcKey };

// Validity as YYYYMMDDhhmmss. All empty if it fails (which is logged).
TestCert makeTestCert(TestKey key, const char *from = "20000101000000",
                      const char *to = "40960101000000");

#endif // TESTCERTS_H
