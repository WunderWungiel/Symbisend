// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SYMBIANPATHS_H
#define SYMBIANPATHS_H

#include <QDir>
#include <QString>

// Where user files live on Symbian: on the memory card (F:), the mass memory
// (E:) or the phone memory (C:, below C:/Data). The counterpart of
// HarmattanPaths.
namespace SymbianPaths
{
    // The default download folder, created on the first of these drives that
    // is there. Empty if it couldn't be created on any.
    inline QString downloadFolder()
    {
        const char *const candidates[] = { "F:/download/Symbisend", "E:/download/Symbisend",
                                           "C:/Data/download/Symbisend" };
        for (unsigned i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
            const QString path = QString::fromLatin1(candidates[i]);
            if (QDir(path.left(3)).exists() && QDir().mkpath(path))
                return path;
        }
        return QString();
    }

    // The folder that holds user files on the drive path is on: "E:", "C:/Data".
    inline QString userRoot(const QString &path)
    {
        const QString drive = path.left(2).toUpper();
        if (drive.size() != 2 || drive.at(1) != QLatin1Char(':') || drive == QLatin1String("C:"))
            return QLatin1String("C:/Data");
        return drive;
    }
}

#endif // SYMBIANPATHS_H
