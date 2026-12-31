/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KIO/CommandLauncherJob>
#include <KService>
#include <KShell>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>

// The settings page for a switch, or for sound: in Shuffle Settings where it
// is installed, otherwise in System Settings. False where neither is.
inline bool openSettingsPage(const QString &kind)
{
    const KService::Ptr suite = KService::serviceByDesktopName(QStringLiteral("co.goodinput.Shuffle.Settings"));
    const QString program = suite ? KShell::splitArgs(suite->exec()).value(0) : QString();
    const QString page = kind == QLatin1String("bluetooth") ? QStringLiteral("bluetooth")
        : kind == QLatin1String("doNotDisturb") ? QStringLiteral("notifications")
        : kind == QLatin1String("keepAwake") ? QStringLiteral("power")
        : kind == QLatin1String("sound") ? QStringLiteral("sound") : QString();
    if (!program.isEmpty() && !page.isEmpty()) {
        auto *job = new KIO::CommandLauncherJob(program, {page});
        job->setDesktopName(suite->desktopEntryName());
        job->start();
        return true;
    }
    const QString module = kind == QLatin1String("bluetooth") ? QStringLiteral("kcm_bluetooth")
        : kind == QLatin1String("doNotDisturb") ? QStringLiteral("kcm_notifications")
        : kind == QLatin1String("keepAwake") ? QStringLiteral("kcm_powerdevilprofilesconfig")
        : kind == QLatin1String("sound") ? QStringLiteral("kcm_pulseaudio") : QString();
    if (module.isEmpty()) return false;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.interface() && bus.interface()->isServiceRegistered(QStringLiteral("org.kde.systemsettings")).value()) {
        QDBusMessage request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.systemsettings"),
            QStringLiteral("/org/kde/systemsettings"), QStringLiteral("org.kde.KDBusService"), QStringLiteral("CommandLine"));
        request.setArguments({QStringList{QStringLiteral("systemsettings"), module}, QDir::currentPath(), QVariantMap{}});
        const QDBusReply<int> reply = bus.call(request, QDBus::Block, 1000);
        if (reply.isValid() && reply.value() == 0) return true;
    }
    const QString executable = QStandardPaths::findExecutable(QStringLiteral("systemsettings"));
    return !executable.isEmpty() && QProcess::startDetached(executable, {module});
}
