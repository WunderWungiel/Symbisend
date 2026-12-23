// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "harmattanthumbs.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImageReader>
#include <QMetaObject>
#include <QTransform>
#include <QUrl>
#include <QVariant>
#include <QtConcurrentRun>

// The Harmattan UI can also be built on the desktop (CONFIG+=harmattan_ui),
// where there is no Tumbler: videos then have no thumbnail.
#ifdef Q_OS_LINUX
#include <QDBusConnection>
#include <QDBusMessage>
#define SYMBISEND_TUMBLER
#endif

namespace
{
    const int KErrorDecode = -1;
    const int KErrorNoService = -2;

    const char *const KVideoTypes[][2] = {
        { "mp4", "video/mp4" }, { "m4v", "video/mp4" },
        { "3gp", "video/3gpp" }, { "3g2", "video/3gpp2" },
        { "mov", "video/quicktime" }, { "avi", "video/x-msvideo" },
        { "mkv", "video/x-matroska" }, { "wmv", "video/x-ms-wmv" }
    };

    // "" if path isn't a video.
    QString videoType(const QString &path)
    {
        const QString suffix = QFileInfo(path).suffix().toLower();
        for (unsigned i = 0; i < sizeof(KVideoTypes) / sizeof(KVideoTypes[0]); ++i) {
            if (suffix == QLatin1String(KVideoTypes[i][0]))
                return QLatin1String(KVideoTypes[i][1]);
        }
        return QString();
    }

#ifdef SYMBISEND_TUMBLER
    const char *const KTumblerService = "org.freedesktop.thumbnails.Thumbnailer1";
    const char *const KTumblerPath = "/org/freedesktop/thumbnails/Thumbnailer1";
#endif
}

HarmattanThumbs::HarmattanThumbs(int edge, QObject *parent)
    : QObject(parent), m_edge(edge), m_lastId(0)
{
#ifdef SYMBISEND_TUMBLER
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString service = QLatin1String(KTumblerService);
    const QString path = QLatin1String(KTumblerPath);
    if (!bus.connect(service, path, service, QLatin1String("Ready"),
                     this, SLOT(tumblerReady(uint,QStringList)))
            || !bus.connect(service, path, service, QLatin1String("Error"),
                            this, SLOT(tumblerError(uint,QStringList,int,QString))))
        qWarning() << "Thumbs: no connection to the thumbnail service, videos will have none";
#endif
}

int HarmattanThumbs::start(const QString &path)
{
    const int id = ++m_lastId;
    if (videoType(path).isEmpty()) {
        m_photos.insert(id, path);
        QFutureWatcher<QImage> *watcher = new QFutureWatcher<QImage>(this);
        watcher->setProperty("requestId", id);
        connect(watcher, SIGNAL(finished()), this, SLOT(photoDecoded()));
        watcher->setFuture(QtConcurrent::run(&HarmattanThumbs::decode, path, m_edge));
    } else {
        m_videos.insert(id, QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()));
        QMetaObject::invokeMethod(this, "lookForVideo", Qt::QueuedConnection, Q_ARG(int, id));
    }
    return id;
}

void HarmattanThumbs::cancel(int id)
{
    m_photos.remove(id);
    m_videos.remove(id);
}

// ---------------------------------------------------------------- photos

void HarmattanThumbs::photoDecoded()
{
    QFutureWatcher<QImage> *watcher = static_cast<QFutureWatcher<QImage> *>(sender());
    const int id = watcher->property("requestId").toInt();
    const QImage image = watcher->result();
    watcher->deleteLater();
    if (m_photos.remove(id))
        emit done(id, image, image.isNull() ? KErrorDecode : 0);
}

QImage HarmattanThumbs::decode(const QString &path, int edge)
{
    QImageReader reader(path);
    QSize size = reader.size();
    if (size.isValid() && (size.width() > edge || size.height() > edge)) {
        size.scale(edge, edge, Qt::KeepAspectRatio);
        reader.setScaledSize(size.expandedTo(QSize(1, 1)));
    }
    // Below 50 the JPEG decoder takes its fast paths; plenty for a thumbnail.
    reader.setQuality(49);
    QImage image = reader.read();
    if (image.isNull())
        return image;
    if (image.width() > edge || image.height() > edge)
        image = image.scaled(edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QTransform turn;
    switch (exifOrientation(path)) {
    case 2: return image.mirrored(true, false);
    case 3: return image.mirrored(true, true);
    case 4: return image.mirrored(false, true);
    case 5: image = image.mirrored(true, false); turn.rotate(270); break;
    case 6: turn.rotate(90); break;
    case 7: image = image.mirrored(true, false); turn.rotate(90); break;
    case 8: turn.rotate(270); break;
    default: return image;
    }
    return image.transformed(turn);
}

int HarmattanThumbs::exifOrientation(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return 1;
    QDataStream in(&file); // big-endian, like JPEG's segment headers
    quint16 marker = 0;
    in >> marker;
    if (marker != 0xFFD8)
        return 1;
    // Segments up to the picture data; EXIF is in an APP1 near the start.
    for (int i = 0; i < 16; ++i) {
        quint16 length = 0;
        in >> marker >> length;
        if (in.status() != QDataStream::Ok || (marker & 0xFF00) != 0xFF00
                || marker == 0xFFDA || length < 2)
            return 1;
        const qint64 next = file.pos() + length - 2;
        if (marker == 0xFFE1) {
            const QByteArray data = file.read(length - 2);
            if (data.startsWith(QByteArray("Exif\0\0", 6))) {
                const QByteArray tiff = data.mid(6);
                QDataStream t(tiff);
                if (tiff.startsWith("II"))
                    t.setByteOrder(QDataStream::LittleEndian);
                else if (!tiff.startsWith("MM"))
                    return 1;
                quint32 ifd = 0;
                quint16 count = 0;
                t.device()->seek(4);
                t >> ifd;
                if (ifd >= quint32(tiff.size()) || !t.device()->seek(ifd))
                    return 1;
                t >> count;
                for (int e = 0; e < count && t.status() == QDataStream::Ok; ++e) {
                    quint16 tag = 0, type = 0, value = 0, unused = 0;
                    quint32 number = 0;
                    t >> tag >> type >> number >> value >> unused;
                    if (tag == 0x0112)
                        return value >= 1 && value <= 8 ? value : 1;
                }
                return 1;
            }
        }
        if (!file.seek(next))
            return 1;
    }
    return 1;
}

// ---------------------------------------------------------------- videos

QImage HarmattanThumbs::systemThumbnail(const QString &uri)
{
    const QString name = QString::fromLatin1(
                QCryptographicHash::hash(uri.toLatin1(), QCryptographicHash::Md5).toHex());
    // "grid" is what the phone's Gallery makes, if it has shown the video.
    const char *const flavors[] = { "grid", "normal" };
    const char *const suffixes[] = { ".jpeg", ".png" };
    for (int f = 0; f < 2; ++f) {
        for (int s = 0; s < 2; ++s) {
            const QImage image(QDir::homePath() + QLatin1String("/.thumbnails/") + QLatin1String(flavors[f])
                               + QLatin1Char('/') + name + QLatin1String(suffixes[s]));
            if (!image.isNull())
                return image;
        }
    }
    return QImage();
}

void HarmattanThumbs::lookForVideo(int id)
{
    const QString uri = m_videos.value(id);
    if (uri.isEmpty())
        return; // cancelled
    const QImage image = systemThumbnail(uri);
    if (!image.isNull()) {
        m_videos.remove(id);
        emit done(id, image, 0);
        return;
    }
#ifdef SYMBISEND_TUMBLER
    QDBusMessage call = QDBusMessage::createMethodCall(
                QLatin1String(KTumblerService), QLatin1String(KTumblerPath),
                QLatin1String(KTumblerService), QLatin1String("Queue"));
    call << QStringList(uri) << QStringList(videoType(QUrl::fromEncoded(uri.toLatin1()).toLocalFile()))
         << QString::fromLatin1("normal") << QString::fromLatin1("foreground") << uint(0);
    // The answer is only a handle; Ready or Error follows with the URI. If
    // neither does, Thumbnailer gives up after a while.
    if (QDBusConnection::sessionBus().send(call))
        return;
#endif
    finishVideo(uri, KErrorNoService);
}

void HarmattanThumbs::tumblerReady(uint, const QStringList &uris)
{
    foreach (const QString &uri, uris)
        finishVideo(uri, KErrorDecode);
}

void HarmattanThumbs::tumblerError(uint, const QStringList &uris, int code, const QString &)
{
    foreach (const QString &uri, uris)
        finishVideo(uri, code ? code : KErrorDecode);
}

// Ready and Error also arrive for other applications' requests.
void HarmattanThumbs::finishVideo(const QString &uri, int error)
{
    const int id = m_videos.key(uri, 0);
    if (!id)
        return;
    m_videos.remove(id);
    const QImage image = systemThumbnail(uri);
    emit done(id, image, image.isNull() ? error : 0);
}
