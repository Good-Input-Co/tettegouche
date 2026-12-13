/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "ShowDesktopProvider.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QVariantMap>

ShowDesktopProvider::ShowDesktopProvider(const QDBusConnection &bus, QObject *parent)
    : QObject(parent), m_bus(bus)
{
    m_bus.connect(QString::fromLatin1(Service), QString::fromLatin1(Path), QString::fromLatin1(Interface),
                  QStringLiteral("showingDesktopChanged"), this, SLOT(onShowingDesktopChanged(bool)));
    m_watcher = new QDBusServiceWatcher(QString::fromLatin1(Service), m_bus,
        QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, &ShowDesktopProvider::read);
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { setState(false, false); });
    read();
}

// Asked, never waited on: the island comes once KWin has answered.
void ShowDesktopProvider::read()
{
    auto message = QDBusMessage::createMethodCall(QString::fromLatin1(Service), QString::fromLatin1(Path),
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    message << QString::fromLatin1(Interface) << QStringLiteral("showingDesktop");
    auto *call = new QDBusPendingCallWatcher(m_bus.asyncCall(message), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *done) {
        done->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *done;
        if (reply.isError()) { setState(false, false); return; }
        setState(true, reply.value().variant().toBool());
    });
}

void ShowDesktopProvider::onShowingDesktopChanged(bool showing)
{
    setState(true, showing);
}

void ShowDesktopProvider::setState(bool available, bool showing)
{
    if (available == m_available && showing == m_showing) return;
    m_available = available;
    m_showing = available && showing;
    ++m_generation;
    Q_EMIT changed();
}

QVariantList ShowDesktopProvider::activities() const
{
    if (!m_available) return {};
    return {QVariantMap{{QStringLiteral("id"), QString::fromLatin1(Id)}, {QStringLiteral("generation"), m_generation},
                        {QStringLiteral("kind"), QStringLiteral("desktop")},
                        {QStringLiteral("state"), m_showing ? QStringLiteral("showing") : QStringLiteral("hidden")},
                        {QStringLiteral("capabilities"), QVariantMap{{QStringLiteral("toggle"), true}}}}};
}

void ShowDesktopProvider::toggle()
{
    if (!m_available) return;
    auto message = QDBusMessage::createMethodCall(QString::fromLatin1(Service), QString::fromLatin1(Path),
        QString::fromLatin1(Interface), QStringLiteral("showDesktop"));
    message << !m_showing;
    m_bus.call(message, QDBus::NoBlock);
    // KWin's signal settles it; meanwhile the disc already answers the tap.
    setState(true, !m_showing);
}
