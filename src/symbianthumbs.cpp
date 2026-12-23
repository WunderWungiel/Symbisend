// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "symbianthumbs.h"

#include <QDebug>
#include <QDir>
#include <QPixmap>

#include <e32base.h>
#include <e32std.h>
#include <thumbnaildata.h>
#include <thumbnailmanager.h>
#include <thumbnailmanagerobserver.h>
#include <thumbnailobjectsource.h>

namespace
{
    // Ordinals in thumbnailmanager.dll, from the frozen export table
    // (imagehandlingutilities/thumbnailmanager/thumbnailclient/eabi/
    // thumbnailmanageru.def in the Symbian Foundation sources). Symbian's
    // binary compatibility rules keep frozen ordinals fixed across releases;
    // later ones only append.
    //   @1 _ZN17CThumbnailManager4NewLER25MThumbnailManagerObserver
    //   @4 _ZN22CThumbnailObjectSource4NewLERK7TDesC16S2_
    const TInt KOrdinalManagerNewL = 1;
    const TInt KOrdinalSourceNewL = 4;

    typedef CThumbnailManager *(*ManagerNewL)(MThumbnailManagerObserver &);
    typedef CThumbnailObjectSource *(*SourceNewL)(const TDesC &, const TDesC &);

    // Both classes' destructors are virtual but not exported: deleting
    // through CBase goes through the vtable and links against nothing.
    template <typename T> void destroy(T *p)
    {
        delete static_cast<CBase *>(p);
    }
}

class SymbianThumbsPrivate : public MThumbnailManagerObserver
{
public:
    explicit SymbianThumbsPrivate(SymbianThumbs *q)
        : q(q), m_tried(false), m_loaded(false), m_broken(false),
          m_managerNewL(0), m_sourceNewL(0), m_manager(0)
    {
    }

    ~SymbianThumbsPrivate()
    {
        if (m_manager)
            destroy(m_manager); // cancels what is still outstanding
        if (m_loaded)
            m_lib.Close();
    }

    bool load()
    {
        if (m_tried)
            return m_loaded && !m_broken;
        m_tried = true;
        const TInt err = m_lib.Load(_L("thumbnailmanager.dll"));
        if (err != KErrNone) {
            qWarning() << "Thumbs: cannot load thumbnailmanager.dll, error" << err
                       << "- the gallery gets no thumbnails";
            return false;
        }
        m_managerNewL = reinterpret_cast<ManagerNewL>(m_lib.Lookup(KOrdinalManagerNewL));
        m_sourceNewL = reinterpret_cast<SourceNewL>(m_lib.Lookup(KOrdinalSourceNewL));
        if (!m_managerNewL || !m_sourceNewL) {
            qWarning() << "Thumbs: thumbnailmanager.dll lacks the expected exports"
                       << "- the gallery gets no thumbnails";
            m_lib.Close();
            return false;
        }
        m_loaded = true;
        return true;
    }

    // The session with the thumbnail server, opened on the first request.
    bool ensureManager()
    {
        if (m_manager)
            return true;
        if (!load())
            return false;
        CThumbnailManager *manager = 0;
        TRAPD(err, manager = m_managerNewL(*this));
        if (err != KErrNone || !manager) {
            qWarning() << "Thumbs: cannot open the thumbnail service, error" << err;
            m_broken = true;
            return false;
        }
        // Exactly what the Photos app asks for in its grid (glxcachemanager.cpp
        // in the Symbian Foundation sources), so the service hands back the
        // thumbnails it already keeps for Photos instead of making new ones.
        // A failed setting is logged and the service's default used.
        TRAP(err, manager->SetDisplayModeL(EColor64K));
        if (err != KErrNone)
            qWarning() << "Thumbs: cannot set the display mode, error" << err;
        TRAP(err, manager->SetFlagsL(CThumbnailManager::ECropToAspectRatio));
        if (err != KErrNone)
            qWarning() << "Thumbs: cannot set crop to aspect ratio, error" << err;
        TRAP(err, manager->SetQualityPreferenceL(CThumbnailManager::EOptimizeForPerformance));
        if (err != KErrNone)
            qWarning() << "Thumbs: cannot set the quality preference, error" << err;
        TRAP(err, manager->SetThumbnailSizeL(EGridThumbnailSize));
        if (err != KErrNone)
            qWarning() << "Thumbs: cannot set the grid size, error" << err;
        m_manager = manager;
        return true;
    }

    // A request id (> 0), or a Symbian error (< 0).
    int start(const QString &path)
    {
        if (!ensureManager())
            return KErrNotSupported;
        const QString native = QDir::toNativeSeparators(path);
        const TPtrC uri(reinterpret_cast<const TUint16 *>(native.utf16()), native.length());
        CThumbnailObjectSource *source = 0;
        TRAPD(err, source = m_sourceNewL(uri, KNullDesC));
        if (err != KErrNone || !source)
            return err != KErrNone ? err : KErrNoMemory;
        TThumbnailRequestId id = 0;
        TRAP(err, id = m_manager->GetThumbnailL(*source));
        destroy(source); // the request has copied what it needs
        if (err != KErrNone)
            return err;
        return id > 0 ? int(id) : KErrGeneral;
    }

    void cancel(int id)
    {
        if (m_manager)
            m_manager->CancelRequest(id);
    }

    void ThumbnailPreviewReady(MThumbnailData &, TThumbnailRequestId)
    {
    }

    // Runs in the service's active object: must not leave or throw.
    void ThumbnailReady(TInt aError, MThumbnailData &aThumbnail, TThumbnailRequestId aId)
    {
        try {
            QImage image;
            if (aError == KErrNone) {
                CFbsBitmap *bitmap = aThumbnail.Bitmap();
                // Copied out now: the bitmap is the service's and goes when
                // this returns.
                if (bitmap)
                    image = QPixmap::fromSymbianCFbsBitmap(bitmap).toImage();
            }
            emit q->done(int(aId), image, int(aError));
        } catch (...) {
            qWarning() << "Thumbs: exception in the thumbnail callback";
        }
    }

private:
    SymbianThumbs *q;
    bool m_tried;
    bool m_loaded;
    bool m_broken;
    RLibrary m_lib;
    ManagerNewL m_managerNewL;
    SourceNewL m_sourceNewL;
    CThumbnailManager *m_manager;
};

// The edge is not used: the service has its own fixed sizes, and Thumbnailer
// scales down what is larger.
SymbianThumbs::SymbianThumbs(int, QObject *parent)
    : QObject(parent), d(new SymbianThumbsPrivate(this))
{
}

SymbianThumbs::~SymbianThumbs()
{
    delete d;
}

bool SymbianThumbs::available()
{
    return d->load();
}

int SymbianThumbs::start(const QString &path)
{
    return d->start(path);
}

void SymbianThumbs::cancel(int id)
{
    d->cancel(id);
}
