// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef HARMATTANTHUMBS_H
#define HARMATTANTHUMBS_H

#include <QHash>
#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>

// Makes the gallery's thumbnails on MeeGo Harmattan, for Thumbnailer (which
// caches them). Photos are decoded here, scaled down by the JPEG decoder and
// turned as their EXIF orientation says, in a worker thread. Videos come from
// the system's thumbnail service, Tumbler (D-Bus), which leaves its pictures
// in ~/.thumbnails. The counterpart of SymbianThumbs, with the same interface.
class HarmattanThumbs : public QObject
{
    Q_OBJECT

public:
    // edge: the longest side of a decoded photo.
    explicit HarmattanThumbs(int edge, QObject *parent = 0);

    bool available() { return true; }
    // Returns a request id (> 0); done() follows, never from inside this call.
    int start(const QString &path);
    // done() won't come for this request any more.
    void cancel(int id);

    // The orientation tag of a JPEG (1-8), 1 if there is none.
    static int exifOrientation(const QString &path);
    static QImage decode(const QString &path, int edge);

signals:
    // image is null on failure.
    void done(int id, const QImage &image, int error);

private slots:
    void photoDecoded();
    void lookForVideo(int id);
    void tumblerReady(uint handle, const QStringList &uris);
    void tumblerError(uint handle, const QStringList &uris, int code, const QString &message);

private:
    static QImage systemThumbnail(const QString &uri);
    void finishVideo(const QString &uri, int error);

    int m_edge;
    int m_lastId;
    QHash<int, QString> m_photos;    // request id -> path
    QHash<int, QString> m_videos;    // request id -> file:// URI
};

#endif // HARMATTANTHUMBS_H
