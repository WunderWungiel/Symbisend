// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tst_identity.h"

#include <QSettings>
#include <QtTest>

#include "clientidentity.h"
#include "testcerts.h"

static const char kCert[] = "identity/certificate";
static const char kKey[] = "identity/privateKey";

static void store(const QByteArray &certPem, const QByteArray &keyPem)
{
    QSettings settings;
    settings.setValue(QLatin1String(kCert), certPem);
    settings.setValue(QLatin1String(kKey), keyPem);
}

static bool isFingerprint(const QString &s)
{
    return QRegExp(QLatin1String("[0-9A-F]{64}")).exactMatch(s);
}

void TestIdentity::init()
{
    QSettings().remove(QLatin1String("identity"));
}

void TestIdentity::cleanupTestCase()
{
    QSettings().remove(QLatin1String("identity"));
}

void TestIdentity::createsOnce()
{
    QByteArray cert, key;
    QVERIFY(!ClientIdentity::identity(&cert, &key));
    const QString first = ClientIdentity::install();
    QVERIFY2(isFingerprint(first), qPrintable(first));
    QVERIFY(ClientIdentity::identity(&cert, &key));
    QCOMPARE(ClientIdentity::install(), first);
}

void TestIdentity::keepsStored()
{
    const TestCert stored = makeTestCert(RsaKey);
    store(stored.certPem, stored.keyPem);
    QCOMPARE(ClientIdentity::install(), stored.fingerprint);
    QSettings settings;
    QCOMPARE(settings.value(QLatin1String(kCert)).toByteArray(), stored.certPem);
    QCOMPARE(settings.value(QLatin1String(kKey)).toByteArray(), stored.keyPem);
}

void TestIdentity::replacesUnusable()
{
    store("garbage", makeTestCert(RsaKey).keyPem);
    const QString fingerprint = ClientIdentity::install();
    QVERIFY2(isFingerprint(fingerprint), qPrintable(fingerprint));
    QByteArray cert, key;
    QVERIFY(ClientIdentity::identity(&cert, &key));
    QVERIFY(cert != "garbage");
    QCOMPARE(ClientIdentity::install(), fingerprint);
}

void TestIdentity::replacesMismatch()
{
    const TestCert a = makeTestCert(RsaKey);
    const TestCert b = makeTestCert(RsaKey);
    store(a.certPem, b.keyPem);
    const QString fingerprint = ClientIdentity::install();
    QVERIFY2(isFingerprint(fingerprint), qPrintable(fingerprint));
    QVERIFY(fingerprint != a.fingerprint);
    QVERIFY(fingerprint != b.fingerprint);
    QCOMPARE(ClientIdentity::install(), fingerprint);
}
