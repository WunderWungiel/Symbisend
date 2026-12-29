// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TST_IDENTITY_H
#define TST_IDENTITY_H

#include <QObject>

// ClientIdentity: our certificate in the settings.
class TestIdentity : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanupTestCase();
    void createsOnce();
    void keepsStored();
    void replacesUnusable();
    void replacesMismatch();
};

#endif // TST_IDENTITY_H
