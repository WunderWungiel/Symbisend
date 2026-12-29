// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TST_HTTPBODY_H
#define TST_HTTPBODY_H

#include <QObject>

// HttpBodyReader: Content-Length and chunked bodies.
class TestHttpBody : public QObject
{
    Q_OBJECT
private slots:
    void length();
    void zeroLength();
    void chunked();
    void chunkedByBytes();
    void trailer();
    void badSize();
};

#endif // TST_HTTPBODY_H
