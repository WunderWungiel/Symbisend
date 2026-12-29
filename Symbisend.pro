# SPDX-FileCopyrightText: 2026 Wunder Wungiel
# SPDX-License-Identifier: GPL-3.0-or-later

# The QML and images are compiled into the binary, so no loose folders are
# deployed. List every new file under qml/<folder>/ in qml-<folder>.qrc.
DEPLOYMENTFOLDERS =

# Additional import path used to resolve QML modules in Creator's code model
QML_IMPORT_PATH =

QT += network script

# App version: on Symbian it goes into the .sis header (major 0-127,
# minor 0-99, patch 0-32767). An update must not be lower than what is installed.
VERSION = 1.4.0

symbian:TARGET.UID3 = 0xE62546C5

# Vendor shown by the Symbian installer
symbian {
    vendorinfo = \
        "%{\"Wunder Wungiel\"}" \
        ":\"Wunder Wungiel\""
    symbisend_deployment.pkg_prerules = vendorinfo
    DEPLOYMENT += symbisend_deployment
}

# Smart Installer package's UID
# This UID is from the protected range and therefore the package will
# fail to install if self-signed. By default qmake uses the unprotected
# range value if unprotected UID is defined for the application and
# 0x2002CCCF value if protected UID is given to the application
#symbian:DEPLOYMENT.installer_header = 0x2002CCCF

# Allow network access on Symbian
symbian:TARGET.CAPABILITY += NetworkServices

# Native Avkon file/folder pickers (AknCommonDialogsDynMem)
symbian:LIBS += -lcommondialogs
# Native information notes (CAknInformationNote)
symbian:LIBS += -lavkon -leikdlg -leikctl

# History page's Open folder: starts the File manager app (src/historymodel.cpp)
symbian:LIBS += -lapgrfx -lapparc -lcone -lws32
# Received files keep the time of the original (src/receiver.cpp)
symbian:LIBS += -lefsrv

# Gallery thumbnails: ThumbnailManager's headers (the DLL is loaded at run
# time, see src/symbianthumbs.cpp, as the SDK has no import library for it)
symbian:MMP_RULES += "SYSTEMINCLUDE /epoc32/include/platform/mw"
# The system gallery picker (MGFetch), used before, needed all of these (it
# left with -46 otherwise; ReadUserData/WriteUserData alone were not enough on
# a Belle 808). ReadDeviceData, WriteDeviceData and SwEvent are developer-certificate
# capabilities: the self-signed .sis then only installs on phones that accept
# unsigned packages (patched installserver).
symbian:TARGET.CAPABILITY += ReadUserData WriteUserData UserEnvironment LocalServices     ReadDeviceData WriteDeviceData SwEvent

symbian:TARGET.EPOCHEAPSIZE = 0x20000 0x2000000

# GCCE builds Thumb-1 by default, which has no 32x32 to 64 bit multiply: that
# is what RSA and ECC in mbedTLS spend their time on, on the UI thread.
symbian:MMP_RULES += ALWAYS_BUILD_AS_ARM

# TLS client certificate (src/clientidentity.cpp), created with mbedTLS. Not
# with the system libcrypto: an export missing from the phone's Open C copy
# keeps the app from starting ("Feature not supported").
symbian|unix:DEFINES += SYMBISEND_CLIENT_CERT

# Speed up launching on MeeGo/Harmattan when using applauncherd daemon
CONFIG += qdeclarative-boostable

# Qt Quick Components for Symbian
symbian:CONFIG += qt-components

INCLUDEPATH += src external/qrcodegen

# mbedTLS, compiled in (no system-wide TLS library needed)
include(external/mbedtls/mbedtls.pri)

SOURCES += main.cpp \
    src/logger.cpp \
    src/json.cpp \
    src/deviceinfo.cpp \
    src/peermodel.cpp \
    src/networkmanager.cpp \
    src/httpserver.cpp \
    src/multicastreceiver.cpp \
    src/discovery.cpp \
    src/settings.cpp \
    src/i18n.cpp \
    src/picker.cpp \
    src/selectionmodel.cpp \
    src/foldermodel.cpp \
    src/gallerymodel.cpp \
    src/thumbnailer.cpp \
    src/historymodel.cpp \
    src/favoritesmodel.cpp \
    src/sender.cpp \
    src/receiver.cpp \
    src/receivefilesmodel.cpp \
    src/webshare.cpp \
    src/clientidentity.cpp \
    src/tlsrandom.cpp \
    src/tlssession.cpp \
    src/sha256hash.cpp \
    src/verification.cpp \
    src/qrcode.cpp \
    external/qrcodegen/qrcodegen.c

HEADERS += \
    src/logger.h \
    src/json.h \
    src/deviceinfo.h \
    src/peermodel.h \
    src/networkmanager.h \
    src/httpserver.h \
    src/multicastreceiver.h \
    src/discovery.h \
    src/settings.h \
    src/i18n.h \
    src/picker.h \
    src/selectionmodel.h \
    src/foldermodel.h \
    src/gallerymodel.h \
    src/thumbnailer.h \
    src/historymodel.h \
    src/favoritesmodel.h \
    src/sender.h \
    src/receiver.h \
    src/receivefilesmodel.h \
    src/webshare.h \
    src/clientidentity.h \
    src/tlsrandom.h \
    src/tlssession.h \
    src/sha256hash.h \
    src/verification.h \
    src/qrcode.h \
    external/qrcodegen/qrcodegen.h

# Pages served to web browsers (official LocalSend assets, see web/README.md)
RESOURCES += web.qrc

# UI strings: the official LocalSend translations and ours (i18n/README.md)
RESOURCES += i18n.qrc

# The Symbian counterparts of the Harmattan files below
symbian {
    SOURCES += src/symbianthumbs.cpp
    HEADERS += src/symbianthumbs.h src/symbianpaths.h
}

# QML UI: one for each platform, and what they share (images)
# "CONFIG+=harmattan_ui" builds the Harmattan UI on the desktop, to look at it
# with the Qt SDK's MeeGo components (see CLAUDE.md).
RESOURCES += qml-common.qrc
contains(MEEGO_EDITION, harmattan): CONFIG += harmattan_ui
harmattan_ui {
    DEFINES += SYMBISEND_HARMATTAN_UI
    RESOURCES += qml-harmattan.qrc
    SOURCES += src/harmattanthumbs.cpp
    HEADERS += src/harmattanthumbs.h src/harmattanpaths.h
    unix: QT += dbus
} else {
    RESOURCES += qml-symbian.qrc
}

# LocalSend's Verify icons (fingerprint-icons/README.md)
RESOURCES += fingerprint-icons.qrc

# Please do not modify the following two lines. Required for deployment.
include(qmlapplicationviewer/qmlapplicationviewer.pri)
qtcAddDeployment()

OTHER_FILES += \
    qtc_packaging/debian_harmattan/rules \
    qtc_packaging/debian_harmattan/README \
    qtc_packaging/debian_harmattan/manifest.aegis \
    qtc_packaging/debian_harmattan/copyright \
    qtc_packaging/debian_harmattan/control \
    qtc_packaging/debian_harmattan/compat \
    qtc_packaging/debian_harmattan/changelog
