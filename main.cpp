// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QtGui/QApplication>
#include <QtDeclarative/QDeclarativeContext>
#include <QtDeclarative/QDeclarativeEngine>
#include <QDateTime>
#include <QDebug>
#include <QUrl>

#include "qmlapplicationviewer.h"
#include "src/logger.h"
#include "src/deviceinfo.h"
#include "src/peermodel.h"
#include "src/networkmanager.h"
#include "src/discovery.h"
#include "src/settings.h"
#include "src/i18n.h"
#include "src/picker.h"
#include "src/selectionmodel.h"
#include "src/foldermodel.h"
#include "src/gallerymodel.h"
#include "src/historymodel.h"
#include "src/httpclient.h"
#include "src/favoritesmodel.h"
#include "src/sender.h"
#include "src/receiver.h"
#include "src/receivefilesmodel.h"
#include "src/webshare.h"
#include "src/tlsrandom.h"
#include "src/verification.h"
#include "src/qrcode.h"

Q_DECL_EXPORT int main(int argc, char *argv[])
{
    QScopedPointer<QApplication> app(createApplication(argc, argv));
    app->setOrganizationName(QLatin1String("Symbisend"));
    app->setApplicationName(QLatin1String("Symbisend"));
    qsrand(QDateTime::currentDateTime().toTime_t() ^ quintptr(app.data()));

    Logger::install();
    Settings settings;
    Logger::instance()->setFileLogging(settings.debugLogging());
    if (settings.debugLogging() && !Logger::instance()->fileLogging())
        settings.setDebugLogging(false);
    qDebug() << "Symbisend starting, Qt runtime" << qVersion() << "(built with" << QT_VERSION_STR << ")";
    if (Logger::instance()->fileLogging())
        qDebug() << "Log file:" << Logger::instance()->logFilePath();
    TlsRandom::init();

    // The UI's strings; follows settings.language.
    I18n i18n(&settings);
    Picker picker;
    SelectionModel selection;
    // The Send page's multi-select file browser (FileBrowserPage.qml).
    FolderModel fileBrowser;
#ifdef SYMBISEND_HARMATTAN_UI
    // For choosing a folder: Harmattan has no native picker (FolderPickerPage.qml).
    FolderModel folderBrowser;
    folderBrowser.setFoldersOnly(true);
#endif
    GalleryModel gallery;
    // Everything picked on the Send page goes into the selection.
    QObject::connect(&picker, SIGNAL(filesPicked(QStringList)), &selection, SLOT(addFiles(QStringList)));
    QObject::connect(&picker, SIGNAL(folderPicked(QString)), &selection, SLOT(addFolder(QString)));
    DeviceInfo device;
    PeerModel peers;
    HistoryModel history;
    FavoritesModel favorites;
    favorites.watchPeers(&peers);
    peers.watchFavorites(&favorites);
    NetworkManager network;
    // Everything we send goes through it.
    HttpClient httpClient;
    // Also picks http/https for the server (settings.encryption, webShare.encrypted).
    Discovery discovery(&device, &peers, &favorites, &network, &settings, &httpClient);
    Sender sender(&device, &peers, &favorites, &selection, &network, &discovery, &settings,
                  &httpClient);
    // Serves / and /i18n.json (the browser pages) on discovery's HTTP server.
    WebShare webShare(&discovery, &settings, &network, &device);
    // Serves prepare-upload/upload/cancel on discovery's HTTP server.
    Receiver receiver(discovery.httpServer(), &settings, &network, &webShare, &history, &favorites,
                      &httpClient);
    // A receiver cancelling what we send arrives at our server, like any /cancel.
    QObject::connect(&receiver, SIGNAL(cancelReceived(QString,QString)),
                     &sender, SLOT(onCancelReceived(QString,QString)));
    qDebug() << "Identity:" << device.alias() << "fingerprint" << device.fingerprint();

    QmlApplicationViewer viewer;
    QDeclarativeContext *ctx = viewer.rootContext();
    ctx->setContextProperty(QLatin1String("logger"), Logger::instance());
    ctx->setContextProperty(QLatin1String("myDevice"), &device);
    ctx->setContextProperty(QLatin1String("peerModel"), &peers);
    ctx->setContextProperty(QLatin1String("network"), &network);
    ctx->setContextProperty(QLatin1String("discovery"), &discovery);
    ctx->setContextProperty(QLatin1String("settings"), &settings);
    ctx->setContextProperty(QLatin1String("i18n"), &i18n);
    ctx->setContextProperty(QLatin1String("picker"), &picker);
    ctx->setContextProperty(QLatin1String("selection"), &selection);
    ctx->setContextProperty(QLatin1String("fileBrowser"), &fileBrowser);
#ifdef SYMBISEND_HARMATTAN_UI
    ctx->setContextProperty(QLatin1String("folderBrowser"), &folderBrowser);
#endif
    ctx->setContextProperty(QLatin1String("gallery"), &gallery);
    ctx->setContextProperty(QLatin1String("sender"), &sender);
    ctx->setContextProperty(QLatin1String("receiver"), &receiver);
    ctx->setContextProperty(QLatin1String("receiveFiles"), receiver.offeredFiles());
    ctx->setContextProperty(QLatin1String("webShare"), &webShare);
    ctx->setContextProperty(QLatin1String("history"), &history);
    ctx->setContextProperty(QLatin1String("favorites"), &favorites);
    // image://verify/<name>/<rrggbb>, the Verify dialog's icons
    viewer.engine()->addImageProvider(QLatin1String("verify"), new VerifyIconProvider);
    viewer.engine()->addImageProvider(QLatin1String("qrcode"), new QrCodeProvider);

#ifdef SYMBISEND_HARMATTAN_UI
    // The components turn the UI themselves, page by page.
    viewer.setSource(QUrl(QLatin1String("qrc:/qml/harmattan/main.qml")));
#else
    viewer.setOrientation(QmlApplicationViewer::ScreenOrientationAuto);
    viewer.setSource(QUrl(QLatin1String("qrc:/qml/symbian/main.qml")));
#endif
    viewer.showExpanded();

    network.connectNetwork();

    const int result = app->exec();
#ifdef SYMBISEND_HARMATTAN_UI
    // Harmattan's libraries still log after main(), when the Logger is gone.
    qInstallMsgHandler(0);
#endif
    return result;
}
