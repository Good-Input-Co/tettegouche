/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KLocalizedString>
#include <KService>

#include <QDir>
#include <QString>

// Where an installed app came from, said where two installed apps share a
// name: the same app installed twice reads as one app shown twice otherwise.
// By its entry where there is one, else by the path of its desktop file.
inline QString applicationSourceOf(const KService::Ptr &service, const QString &fallbackPath = QString())
{
    const auto path = service ? service->entryPath() : fallbackPath;
    if ((service && !service->property<QString>(QStringLiteral("X-Flatpak")).isEmpty())
        || path.contains(QStringLiteral("/flatpak/")))
        return i18nc("where an app was installed from", "Flatpak");
    if ((service && !service->property<QString>(QStringLiteral("X-SnapInstanceName")).isEmpty())
        || path.contains(QStringLiteral("/snapd/")))
        return i18nc("where an app was installed from", "Snap");
    if (!path.isEmpty() && path.startsWith(QDir::homePath() + QLatin1Char('/')))
        return i18nc("where an app was installed from", "Installed for you");
    return i18nc("where an app was installed from", "System package");
}
