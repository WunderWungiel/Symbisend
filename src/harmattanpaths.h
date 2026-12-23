// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef HARMATTANPATHS_H
#define HARMATTANPATHS_H

#include <QDir>
#include <QFile>
#include <QString>

// Where user files live on MeeGo Harmattan. /home/user itself is a small
// partition for application data; MyDocs is the big one, and what the user
// sees over USB.
namespace HarmattanPaths
{
    inline QString myDocs()
    {
        return QDir::homePath() + QLatin1String("/MyDocs");
    }

    // In USB mass storage mode MyDocs belongs to the computer: the folder is
    // still there, but writing to it would fill the small partition below it.
    inline bool myDocsMounted()
    {
        QFile mounts(QLatin1String("/proc/mounts"));
        if (!mounts.open(QIODevice::ReadOnly))
            return true; // can't tell
        return mounts.readAll().contains(' ' + QFile::encodeName(myDocs()) + ' ');
    }

    // Whether files can be saved below path now.
    inline bool available(const QString &path)
    {
        return !(path + QLatin1Char('/')).startsWith(myDocs() + QLatin1Char('/')) || myDocsMounted();
    }
}

#endif // HARMATTANPATHS_H
