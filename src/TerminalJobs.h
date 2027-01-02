/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QByteArrayList>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QString>

// What runs in a terminal window, read from the system's own process list: a
// shell waiting for a command is its terminal's foreground job, and while a
// command runs, that command is.
namespace TerminalJobs
{
struct Process {
    qint64 parent = 0;
    qint64 group = 0;
    qint64 session = 0;
    qint64 terminal = 0;
    qint64 foreground = 0;
};

inline QHash<qint64, Process> processes(const QString &proc = QStringLiteral("/proc"))
{
    QHash<qint64, Process> all;
    const QStringList entries = QDir(proc).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool isId = false;
        const qint64 id = entry.toLongLong(&isId);
        QFile stat(proc + QLatin1Char('/') + entry + QStringLiteral("/stat"));
        if (!isId || !stat.open(QIODevice::ReadOnly)) continue;
        // The program's name stands in brackets and may hold anything.
        const QByteArray line = stat.readAll();
        const QByteArrayList fields = line.mid(line.lastIndexOf(')') + 2).split(' ');
        if (fields.size() < 6) continue;
        all.insert(id, {fields.at(1).toLongLong(), fields.at(2).toLongLong(), fields.at(3).toLongLong(),
                        fields.at(4).toLongLong(), fields.at(5).toLongLong()});
    }
    return all;
}

// The command as the person typed it, without the folder it is in. An
// interpreter's first argument says more than the interpreter does.
inline QString commandOf(qint64 process, const QString &proc = QStringLiteral("/proc"))
{
    QFile file(proc + QStringLiteral("/%1/cmdline").arg(process));
    if (!file.open(QIODevice::ReadOnly)) return {};
    QStringList words;
    const QByteArrayList parts = file.readAll().split('\0');
    for (const QByteArray &part : parts) if (!part.isEmpty()) words.append(QString::fromLocal8Bit(part));
    if (words.isEmpty()) return {};
    words.first() = words.first().section(QLatin1Char('/'), -1);
    return words.join(QLatin1Char(' ')).left(80);
}

// How the terminal this process is stands: the command running in it, or
// nothing when its shell waits, and the folder its shell is in. With several
// shells, the first found running one.
struct Standing {
    QString runs;
    QString folder;
};

inline Standing standing(qint64 terminal, const QHash<qint64, Process> &all, const QString &proc = QStringLiteral("/proc"))
{
    Standing found;
    for (auto each = all.cbegin(); each != all.cend(); ++each) {
        // The shell leads its session, on a terminal of its own.
        if (each.key() != each->session || each->terminal == 0 || each->foreground <= 0) continue;
        qint64 above = each.key();
        for (int depth = 0; depth < 12 && above > 1 && above != terminal; ++depth) above = all.value(above).parent;
        if (above != terminal) continue;
        const QString folder = QFile::symLinkTarget(proc + QStringLiteral("/%1/cwd").arg(each.key()));
        found.folder = folder == QDir::homePath() ? QStringLiteral("~") : folder == QLatin1String("/") ? folder : folder.section(QLatin1Char('/'), -1);
        if (each->foreground == each->group) continue;
        found.runs = commandOf(each->foreground, proc);
        break;
    }
    return found;
}
}
