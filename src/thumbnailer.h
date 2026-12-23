// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef THUMBNAILER_H
#define THUMBNAILER_H

#include <QHash>
#include <QImage>
#include <QList>
#include <QObject>
#include <QString>
#include <QTime>

class QTimer;
class PlatformThumbs;

// Thumbnails of photos and videos for GalleryPage.qml, cached on disk as small
// JPEGs so QML can show them as file:// URLs and a second visit costs one
// small file read per cell.
//
// The platform's class makes them: SymbianThumbs (the system's
// ThumbnailManager) or HarmattanThumbs (our own decoding, and Tumbler for
// videos). This one has what they share: the queue, the retries and the
// cache. Where there is neither, or the service can't be loaded, available()
// is false and the grid shows placeholders.
//
// A few requests are outstanding at once; the rest wait newest first, so a
// fast scroll doesn't leave the user waiting behind cells already gone past.
//
// A failed or unanswered request is tried again a little later (twice) before
// ready() reports it as failed: a video just recorded is still being indexed
// and thumbnailed by the system when the gallery first asks for it, and the
// service fails or doesn't answer in the meantime.
class Thumbnailer : public QObject
{
    Q_OBJECT

public:
    explicit Thumbnailer(QObject *parent = 0);
    ~Thumbnailer();

    // <private folder>/thumbnails.
    static QString cacheDir();
    // Deletes the cache of the earlier gallery (<private folder>/thumbs).
    static void discardLegacyCache();
    // The cache file a picture or video would use, whether or not it exists
    // yet. Keyed on path, size and modification time, so an edited or
    // replaced file gets a new thumbnail by itself.
    static QString thumbPathFor(const QString &path);

    // Whether this phone can make thumbnails.
    bool available();

    // Queues a file. Returns at once; ready() comes later, never from inside
    // this call.
    void request(const QString &path, int edge);
    // Drops what has not been sent to the service yet.
    void clearQueue();

signals:
    // thumbPath is the cache file now on disk, or empty if no thumbnail could
    // be made (unreadable file, unsupported codec, timeout, cache not
    // writable).
    void ready(const QString &path, const QString &thumbPath);

private slots:
    void pump();
    void checkTimeouts();
    void retryDue();
    // From the platform class: image is null on failure.
    void finished(int requestId, const QImage &image, int error);

private:
    void schedulePump();
    // Another try later, or ready() with no thumbnail when out of tries.
    void failed(const QString &path, int edge, int attempt);
    bool known(const QString &path) const;

    struct Job {
        QString path;
        int edge;
        int attempt;   // 0 for the first try
        qint64 due;    // retries only: when to try again, ms since epoch
    };
    struct Running {
        QString path;
        int edge;
        int attempt;
        QTime started;
    };

    PlatformThumbs *m_thumbs;
    QList<Job> m_queue;
    QHash<int, Running> m_running;   // request id -> job
    QList<Job> m_retry;              // failed, waiting to be tried again
    QTimer *m_watchdog;
    QTimer *m_retryTimer;
    bool m_pumpScheduled;
};

#endif // THUMBNAILER_H
