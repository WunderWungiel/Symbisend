// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "thumbnailer.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QTimer>

#ifndef Q_OS_SYMBIAN
#include <QDesktopServices>
#endif

// What makes the thumbnails. Both classes have the same interface.
#if defined(Q_OS_SYMBIAN)
#include "symbianthumbs.h"
#define SYMBISEND_HAS_THUMBS
class PlatformThumbs : public SymbianThumbs
{
public:
    PlatformThumbs(int edge, QObject *parent) : SymbianThumbs(edge, parent) {}
};
#elif defined(SYMBISEND_HARMATTAN_UI)
#include "harmattanthumbs.h"
#define SYMBISEND_HAS_THUMBS
class PlatformThumbs : public HarmattanThumbs
{
public:
    PlatformThumbs(int edge, QObject *parent) : HarmattanThumbs(edge, parent) {}
};
#endif

namespace
{
#ifdef SYMBISEND_HARMATTAN_UI
    const int KMaxEdge = 220;           // 4/3 of a grid cell on the 480 px wide N9
#else
    const int KMaxEdge = 160;           // one grid cell, with a little to spare
#endif
    const int KJpegQuality = 82;
    const int KMaxRunning = 3;          // requests outstanding at the service
    const int KTimeoutMs = 20000;       // a request that never answers
    const int KWatchdogMs = 2000;
    const int KMaxAttempts = 3;         // first try and two retries
    const int KRetryDelayMs = 4000;     // times the attempt: 4 s, then 8 s
    const int KRetryCheckMs = 1000;

    QString g_cacheDir;

    QString privateFolder()
    {
#ifdef Q_OS_SYMBIAN
        // applicationDirPath() is the private folder: no capabilities needed,
        // and the gallery's folder scan never goes there.
        return QDir::fromNativeSeparators(QCoreApplication::applicationDirPath());
#else
        QString base = QDesktopServices::storageLocation(QDesktopServices::DataLocation);
        if (base.isEmpty())
            base = QDir::homePath() + QLatin1String("/.symbisend");
        return QDir::fromNativeSeparators(base);
#endif
    }
}

#ifndef SYMBISEND_HAS_THUMBS
// Neither Symbian nor Harmattan: no thumbnails.
class PlatformThumbs : public QObject
{
public:
    PlatformThumbs(int, QObject *parent) : QObject(parent) {}
    bool available() { return false; }
    int start(const QString &) { return -5; } // KErrNotSupported
    void cancel(int) {}
};
#endif

Thumbnailer::Thumbnailer(QObject *parent)
    : QObject(parent)
    , m_thumbs(new PlatformThumbs(KMaxEdge, this))
    , m_watchdog(new QTimer(this))
    , m_retryTimer(new QTimer(this))
    , m_pumpScheduled(false)
{
    cacheDir();
#ifdef SYMBISEND_HAS_THUMBS
    connect(m_thumbs, SIGNAL(done(int,QImage,int)), this, SLOT(finished(int,QImage,int)));
#endif
    m_watchdog->setInterval(KWatchdogMs);
    connect(m_watchdog, SIGNAL(timeout()), this, SLOT(checkTimeouts()));
    m_retryTimer->setInterval(KRetryCheckMs);
    connect(m_retryTimer, SIGNAL(timeout()), this, SLOT(retryDue()));
}

Thumbnailer::~Thumbnailer()
{
    delete m_thumbs; // before the members its callbacks use
}

QString Thumbnailer::cacheDir()
{
    if (g_cacheDir.isEmpty()) {
        g_cacheDir = privateFolder() + QLatin1String("/thumbnails");
        if (!QDir().mkpath(g_cacheDir))
            qWarning() << "Thumbs: cannot create the thumbnail cache" << g_cacheDir;
    }
    return g_cacheDir;
}

void Thumbnailer::discardLegacyCache()
{
    QDir dir(privateFolder() + QLatin1String("/thumbs"));
    if (!dir.exists())
        return;
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Hidden | QDir::System);
    for (int i = 0; i < files.size(); ++i)
        QFile::remove(files.at(i).absoluteFilePath());
    dir.cdUp();
    dir.rmdir(QLatin1String("thumbs"));
}

QString Thumbnailer::thumbPathFor(const QString &path)
{
    const QFileInfo fi(path);
    QByteArray key = path.toUtf8();
    key += '\0';
    key += QByteArray::number(qint64(fi.size()));
    key += '\0';
    key += QByteArray::number(qint64(fi.lastModified().toTime_t()));
    const QByteArray hash = QCryptographicHash::hash(key, QCryptographicHash::Md5).toHex();
    return cacheDir() + QLatin1Char('/') + QString::fromLatin1(hash) + QLatin1String(".jpg");
}

bool Thumbnailer::available()
{
    return m_thumbs->available();
}

bool Thumbnailer::known(const QString &path) const
{
    for (int i = 0; i < m_queue.size(); ++i)
        if (m_queue.at(i).path == path) return true;
    for (int i = 0; i < m_retry.size(); ++i)
        if (m_retry.at(i).path == path) return true;
    for (QHash<int, Running>::const_iterator it = m_running.constBegin(); it != m_running.constEnd(); ++it)
        if (it.value().path == path) return true;
    return false;
}

void Thumbnailer::request(const QString &path, int edge)
{
    if (known(path))
        return;
    Job job;
    job.path = path;
    job.edge = edge > 0 ? qMin(edge, KMaxEdge) : KMaxEdge;
    job.attempt = 0;
    m_queue.prepend(job); // the cells revealed last are the ones looked at
    schedulePump();
}

void Thumbnailer::clearQueue()
{
    m_queue.clear();
    m_retry.clear();
    m_retryTimer->stop();
}

void Thumbnailer::failed(const QString &path, int edge, int attempt)
{
    if (attempt + 1 >= KMaxAttempts) {
        qWarning() << "Thumbs: giving up on" << path << "after" << KMaxAttempts << "tries";
        emit ready(path, QString());
        return;
    }
    Job job;
    job.path = path;
    job.edge = edge;
    job.attempt = attempt + 1;
    job.due = QDateTime::currentMSecsSinceEpoch() + KRetryDelayMs * job.attempt;
    m_retry << job;
    if (!m_retryTimer->isActive())
        m_retryTimer->start();
}

void Thumbnailer::retryDue()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool moved = false;
    for (int i = m_retry.size() - 1; i >= 0; --i) {
        if (m_retry.at(i).due <= now) {
            const Job job = m_retry.takeAt(i);
            m_queue.prepend(job);
            moved = true;
        }
    }
    if (m_retry.isEmpty())
        m_retryTimer->stop();
    if (moved)
        schedulePump();
}

void Thumbnailer::schedulePump()
{
    if (m_pumpScheduled)
        return;
    m_pumpScheduled = true;
    // Queued: request() is called while QML builds a delegate, and the
    // service must not be called back into from its own callback.
    QMetaObject::invokeMethod(this, "pump", Qt::QueuedConnection);
}

void Thumbnailer::pump()
{
    m_pumpScheduled = false;
    while (m_running.size() < KMaxRunning && !m_queue.isEmpty()) {
        const Job job = m_queue.takeFirst();
        const QString out = thumbPathFor(job.path);
        if (QFile::exists(out)) {
            emit ready(job.path, out);
            continue;
        }
        const int id = m_thumbs->start(job.path);
        if (id <= 0) {
            qWarning() << "Thumbs: cannot request" << job.path << "error" << id;
            if (id == -5) { // KErrNotSupported: no service, retrying won't help
                emit ready(job.path, QString());
            } else {
                failed(job.path, job.edge, job.attempt);
            }
            continue;
        }
        Running r;
        r.path = job.path;
        r.edge = job.edge;
        r.attempt = job.attempt;
        r.started.start();
        m_running.insert(id, r);
    }
    if (!m_running.isEmpty() && !m_watchdog->isActive())
        m_watchdog->start();
}

void Thumbnailer::finished(int requestId, const QImage &image, int error)
{
    QHash<int, Running>::iterator it = m_running.find(requestId);
    if (it == m_running.end())
        return; // timed out meanwhile
    const Running r = it.value();
    m_running.erase(it);
    const int ms = r.started.elapsed();

    QString saved;
    if (image.isNull()) {
        qWarning() << "Thumbs: none for" << r.path << "error" << error << "after" << ms << "ms";
    } else {
        QImage scaled = image;
        if (scaled.width() > r.edge || scaled.height() > r.edge)
            scaled = scaled.scaled(r.edge, r.edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QString out = thumbPathFor(r.path);
        if (scaled.save(out, "JPEG", KJpegQuality)) {
            saved = out;
        } else {
            qWarning() << "Thumbs: cannot write" << out;
        }
    }
    if (image.isNull())
        failed(r.path, r.edge, r.attempt);
    else
        emit ready(r.path, saved);

    if (m_running.isEmpty())
        m_watchdog->stop();
    schedulePump();
}

void Thumbnailer::checkTimeouts()
{
    QList<int> late;
    for (QHash<int, Running>::const_iterator it = m_running.constBegin(); it != m_running.constEnd(); ++it)
        if (it.value().started.elapsed() > KTimeoutMs) late << it.key();
    foreach (int id, late) {
        const Running r = m_running.take(id);
        m_thumbs->cancel(id);
        qWarning() << "Thumbs: no answer for" << r.path << "in" << KTimeoutMs / 1000 << "s, cancelled";
        failed(r.path, r.edge, r.attempt);
    }
    if (m_running.isEmpty())
        m_watchdog->stop();
    if (!late.isEmpty())
        schedulePump();
}
