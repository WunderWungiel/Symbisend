// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tst_httpbody.h"

#include <QtTest>

#include "httpbody.h"

// Takes pieces until more data is needed or the body is complete.
static bool takeAll(HttpBodyReader &reader, QByteArray *buffer, QByteArray *body, bool *complete)
{
    forever {
        QByteArray piece;
        if (!reader.take(buffer, &piece, complete))
            return false;
        body->append(piece);
        if (*complete || piece.isEmpty())
            return true;
    }
}

void TestHttpBody::length()
{
    HttpBodyReader reader;
    reader.startLength(5);
    QByteArray buffer("helloX"), piece;
    bool complete = false;
    QVERIFY(reader.take(&buffer, &piece, &complete));
    QCOMPARE(piece, QByteArray("hello"));
    QVERIFY(complete);
    QCOMPARE(buffer, QByteArray("X"));
}

void TestHttpBody::zeroLength()
{
    HttpBodyReader reader;
    reader.startLength(0);
    QByteArray buffer, piece;
    bool complete = false;
    QVERIFY(reader.take(&buffer, &piece, &complete));
    QVERIFY(complete);
    QVERIFY(piece.isEmpty());
}

static const char kChunked[] = "3\r\nabc\r\n2;x=y\r\nde\r\n0\r\n\r\n";

void TestHttpBody::chunked()
{
    HttpBodyReader reader;
    reader.startChunked();
    QByteArray buffer(kChunked), body;
    bool complete = false;
    QVERIFY(takeAll(reader, &buffer, &body, &complete));
    QCOMPARE(body, QByteArray("abcde"));
    QVERIFY(complete);
    QVERIFY(buffer.isEmpty());
}

void TestHttpBody::chunkedByBytes()
{
    HttpBodyReader reader;
    reader.startChunked();
    const QByteArray input(kChunked);
    QByteArray buffer, body;
    bool complete = false;
    for (int i = 0; i < input.size(); ++i) {
        QVERIFY(!complete);
        buffer.append(input.at(i));
        QVERIFY(takeAll(reader, &buffer, &body, &complete));
    }
    QCOMPARE(body, QByteArray("abcde"));
    QVERIFY(complete);
}

void TestHttpBody::trailer()
{
    HttpBodyReader reader;
    reader.startChunked();
    QByteArray buffer("0\r\nA: b\r\n\r\n"), body;
    bool complete = false;
    QVERIFY(takeAll(reader, &buffer, &body, &complete));
    QVERIFY(complete);
    QVERIFY(body.isEmpty());
    QVERIFY(buffer.isEmpty());
}

void TestHttpBody::badSize()
{
    HttpBodyReader reader;
    reader.startChunked();
    QByteArray buffer("zz\r\n"), piece;
    bool complete = false;
    QVERIFY(!reader.take(&buffer, &piece, &complete));
}
