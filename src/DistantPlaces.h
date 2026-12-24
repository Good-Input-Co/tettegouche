/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QString>

// The folders where something other than this computer's own drives answers: a
// drive on the network, one opened on demand, or one a program provides. A
// question put to one that has stopped answering waits, perhaps for ever, so
// which one a path is on is told from its name and the system's own list,
// without asking the place itself anything.
class DistantPlaces final
{
public:
    static DistantPlaces now()
    {
        QFile list(QStringLiteral("/proc/self/mountinfo"));
        return DistantPlaces(list.open(QIODevice::ReadOnly) ? list.readAll() : QByteArray());
    }

    // The list as the kernel writes it: a line for each place, its folder
    // fifth, and what kind it is just after a dash of its own.
    explicit DistantPlaces(const QByteArray &list = {})
    {
        const auto lines = list.split('\n');
        for (const QByteArray &line : lines) {
            const auto fields = line.split(' ');
            const auto dash = fields.indexOf("-", 6);
            if (dash < 0 || dash + 1 >= fields.size()) {
                continue;
            }
            // A later one covers an earlier one at the same folder.
            m_places.insert(plain(fields.at(4)), distant(fields.at(dash + 1)));
        }
    }

    // The distant place a path is on, or nothing. A link is followed only
    // while it is on this computer's own drives.
    QString placeOf(const QString &path) const
    {
        QString place = QDir::cleanPath(path);
        for (int links = 0; links < MostLinks; ++links) {
            QString linked;
            // Each folder on the way there, from the top.
            for (qsizetype end = place.indexOf(QLatin1Char('/'), 1);; end = place.indexOf(QLatin1Char('/'), end + 1)) {
                const QString here = end < 0 ? place : place.left(end);
                if (m_places.value(here)) {
                    return here;
                }
                const QString target = QFile::symLinkTarget(here);
                if (!target.isEmpty()) {
                    linked = QDir::cleanPath(target + place.mid(here.size()));
                    break;
                }
                if (end < 0) {
                    break;
                }
            }
            if (linked.isEmpty()) {
                return {};
            }
            place = linked;
        }
        return {};
    }

private:
    // As many links as the system itself follows.
    static constexpr int MostLinks = 40;

    static bool distant(const QByteArray &kind)
    {
        static const QList<QByteArray> kinds{"nfs", "nfs4", "cifs", "smb3", "smbfs", "autofs", "afs", "ceph",
                                             "9p", "coda", "ncpfs", "ocfs2", "gfs2", "lustre", "glusterfs"};
        return kinds.contains(kind) || kind == "fuse" || kind.startsWith("fuse.");
    }

    // A space, a tab, a new line and a backslash are written as numbers.
    static QString plain(QByteArray folder)
    {
        folder.replace("\\040", " ").replace("\\011", "\t").replace("\\012", "\n").replace("\\134", "\\");
        return QFile::decodeName(folder);
    }

    QHash<QString, bool> m_places;
};
