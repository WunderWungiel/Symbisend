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
    testcerts.cpp \
    tst_tls.cpp \
    ../src/tlsrandom.cpp \
    ../src/tlssession.cpp \
    ../src/verification.cpp

HEADERS += \
    testcerts.h \
    tst_tls.h \
    ../src/tlsrandom.h \
    ../src/tlssession.h \
    ../src/verification.h
