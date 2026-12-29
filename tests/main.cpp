// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QtTest>

#include "tlsrandom.h"
#include "tst_httpbody.h"
#include "tst_httpclient.h"
#include "tst_identity.h"
#include "tst_tls.h"

static int run(QObject *test, int argc, char *argv[])
{
    return QTest::qExec(test, argc, argv);
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // The same names as the app, but the settings go into a file of our own.
    app.setOrganizationName(QLatin1String("Symbisend"));
    app.setApplicationName(QLatin1String("Symbisend"));
    const QString dir = QDir::tempPath() + QString::fromLatin1("/symbisend-tests-%1")
            .arg(QCoreApplication::applicationPid());
    QDir().mkpath(dir);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir);
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dir);

    int failed = 0;
    if (!TlsRandom::init())
        ++failed;
    TestTls tls;
    failed += run(&tls, argc, argv);
    TestHttpBody httpBody;
    failed += run(&httpBody, argc, argv);
    TestIdentity identity;
    failed += run(&identity, argc, argv);
    TestHttpClient httpClient;
    failed += run(&httpClient, argc, argv);

    QFile::remove(QSettings().fileName());
    QDir().rmdir(dir + QLatin1String("/Symbisend"));
    QDir().rmdir(dir);
    return failed;
}
