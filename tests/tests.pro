# SPDX-FileCopyrightText: 2026 Wunder Wungiel
# SPDX-License-Identifier: GPL-3.0-or-later

# The tests, one program for the PC (run_tests.bat). It compiles the sources it
# tests directly.
TEMPLATE = app
TARGET = tests
QT += network script declarative
CONFIG += qtestlib console

INCLUDEPATH += ../src

include(../external/mbedtls/mbedtls.pri)

SOURCES += main.cpp \
    fakepeer.cpp \
    testcerts.cpp \
    tst_httpbody.cpp \
    tst_httpclient.cpp \
    tst_identity.cpp \
    tst_tls.cpp \
    ../src/clientidentity.cpp \
    ../src/httpbody.cpp \
    ../src/httpclient.cpp \
    ../src/httpserver.cpp \
    ../src/json.cpp \
    ../src/tlsrandom.cpp \
    ../src/tlssession.cpp \
    ../src/verification.cpp

HEADERS += \
    fakepeer.h \
    testcerts.h \
    tst_httpbody.h \
    tst_httpclient.h \
    tst_identity.h \
    tst_tls.h \
    ../src/clientidentity.h \
    ../src/httpbody.h \
    ../src/httpclient.h \
    ../src/httpserver.h \
    ../src/json.h \
    ../src/tlsrandom.h \
    ../src/tlssession.h \
    ../src/verification.h
