// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QtTest>

#include "tlsrandom.h"
#include "tst_tls.h"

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
    {
        TestTls test;
        failed += QTest::qExec(&test, argc, argv);
    }

    QFile::remove(QSettings().fileName());
    QDir().rmdir(dir + QLatin1String("/Symbisend"));
    QDir().rmdir(dir);
    return failed;
}
