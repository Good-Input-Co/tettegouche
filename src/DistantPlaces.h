/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QString>
#include <QStringList>

#include <climits>
#include <unistd.h>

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

    // The distant place a path is on, or nothing. Each folder on the way there
    // is looked for in the list before its link is read, and a link is read
    // without asking after what it points to, so no distant place is touched.
    QString placeOf(const QString &path) const
    {
        QStringList ahead = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        QString at;
        for (int links = 0; !ahead.isEmpty();) {
            const QString name = ahead.takeFirst();
            if (name == QLatin1String(".")) {
                continue;
            }
            if (name == QLatin1String("..")) {
                at.truncate(qMax(qsizetype(0), at.lastIndexOf(QLatin1Char('/'))));
                continue;
            }
            const QString here = at + QLatin1Char('/') + name;
            if (m_places.value(here)) {
                return here;
            }
            const QString target = linkAt(here);
            if (target.isEmpty()) {
                at = here;
                continue;
            }
            if (++links > MostLinks) {
                return {};
            }
            if (target.startsWith(QLatin1Char('/'))) {
                at.clear();
            }
            ahead = target.split(QLatin1Char('/'), Qt::SkipEmptyParts) + ahead;
        }
        return {};
    }

    // Whether a path is on one, by the system's list as it was within the last
    // second, for asking about many files at once.
    static bool holds(const QString &path)
    {
        static DistantPlaces places;
        static QElapsedTimer age;
        if (!age.isValid() || age.hasExpired(1000)) {
            places = now();
            age.start();
        }
        return !places.placeOf(path).isEmpty();
    }

private:
    // As many links as the system itself follows.
    static constexpr int MostLinks = 40;

    // What a link says, or nothing where there is none. Qt's own answer also
    // asks after the link's target, which would wait for a silent one.
    static QString linkAt(const QString &path)
    {
        QByteArray target(PATH_MAX, Qt::Uninitialized);
        const auto length = ::readlink(QFile::encodeName(path).constData(), target.data(), size_t(target.size()));
        return length > 0 ? QFile::decodeName(target.left(length)) : QString();
    }

    static bool distant(const QByteArray &kind)
    {
        static const QList<QByteArray> kinds{"nfs", "nfs4", "cifs", "smb3", "smbfs", "autofs", "afs", "ceph",
                                             "9p", "coda", "ncpfs", "ocfs2", "gfs2", "lustre", "glusterfs",
                                             "beegfs", "davfs", "virtiofs", "vboxsf"};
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
