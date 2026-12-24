/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "DockFolderLook.h"

#include <KConfig>
#include <KConfigGroup>
#include <KDirWatch>

#include <QColor>
#include <QStandardPaths>

namespace
{
const QString DockFile = QStringLiteral("shuffledockrc");
const QString LookFile = QStringLiteral("shufflelookrc");
const QString Badge = QStringLiteral("badge");
}

DockFolderLook::DockFolderLook(QObject *parent)
    : QObject(parent)
{
    // Watched by path, so a file that is not there yet is seen to arrive.
    auto *files = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    files->addFile(folder + QLatin1Char('/') + DockFile);
    files->addFile(folder + QLatin1Char('/') + LookFile);
    connect(files, &KDirWatch::dirty, this, &DockFolderLook::read);
    connect(files, &KDirWatch::created, this, &DockFolderLook::read);
    connect(files, &KDirWatch::deleted, this, &DockFolderLook::read);
    read();
}

void DockFolderLook::read()
{
    const KConfig dock(DockFile, KConfig::SimpleConfig);
    QString look = dock.group(QStringLiteral("Pins")).readEntry("folderLook", Badge);
    if (look != QLatin1String("pearl") && look != QLatin1String("color")) look = Badge;

    const KConfig appearance(LookFile, KConfig::SimpleConfig);
    const QColor color(appearance.group(QStringLiteral("Look")).readEntry("Main", QString()));
    const QString mainColor = color.isValid() ? color.name() : QString();

    if (look == m_look && mainColor == m_mainColor) return;
    m_look = look;
    m_mainColor = mainColor;
    Q_EMIT changed();
}
