// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SYMBIANTHUMBS_H
#define SYMBIANTHUMBS_H

#include <QImage>
#include <QObject>
#include <QString>

class SymbianThumbsPrivate;

// Makes the gallery's thumbnails on Symbian, for Thumbnailer (which caches
// them). The counterpart of HarmattanThumbs, with the same interface.
//
// They come from the system thumbnail service (ThumbnailManager, what Photos
// and Videos use): it decodes with the phone's own codecs (hardware JPEG and
// video), honours EXIF orientation, and often has a grid thumbnail already
// from the camera or the media harvester. It is asked with the Photos app's
// own grid settings, so those come straight from its store. The SDK ships
// its headers but no import library, so thumbnailmanager.dll is loaded at
// run time and its two factory functions are looked up by ordinal (frozen,
// see the .cpp); all the rest is virtual.
//
// The service is asynchronous and runs on this (the UI) thread's active
// scheduler, so there is no worker thread.
class SymbianThumbs : public QObject
{
    Q_OBJECT

public:
    explicit SymbianThumbs(int edge, QObject *parent = 0);
    ~SymbianThumbs();

    // Whether the service could be loaded (tried once, on first call).
    bool available();
    // Returns a request id (> 0), and done() follows; or a Symbian error (< 0).
    int start(const QString &path);
    // done() won't come for this request any more.
    void cancel(int id);

signals:
    // image is null on failure.
    void done(int id, const QImage &image, int error);

private:
    friend class SymbianThumbsPrivate;
    SymbianThumbsPrivate *d;
};

#endif // SYMBIANTHUMBS_H
