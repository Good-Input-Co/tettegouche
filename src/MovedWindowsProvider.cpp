/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "MovedWindowsProvider.h"
#include "KadunceClient.h"

#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace std::chrono_literals;

namespace
{
// How far apart Core's word and Kadunce's of one layout can be.
constexpr int SameLayoutMs = 3000;
}

MovedWindowsProvider::MovedWindowsProvider(const QDBusConnection &bus, QObject *parent)
    : QObject(parent), m_bus(bus)
{
    m_waits.setSingleShot(true);
    m_waits.setInterval(250ms);
    connect(&m_waits, &QTimer::timeout, this, &MovedWindowsProvider::changed);
    m_lasts.setSingleShot(true);
    m_lasts.setInterval(1min);
    connect(&m_lasts, &QTimer::timeout, this, &MovedWindowsProvider::forget);
    m_bus.connect(Kadunce::service(), Kadunce::path(), Kadunce::interface(), Kadunce::BroughtOverChanged, this, SLOT(ask()));
    ask();
}

QVariantList MovedWindowsProvider::activities() const
{
    if (m_token.isEmpty() || m_waits.isActive()) return {};
    return {QVariantMap{
        {QStringLiteral("id"), QString(QLatin1String(Prefix) + m_token)}, {QStringLiteral("generation"), m_generation},
        {QStringLiteral("kind"), QStringLiteral("moved")}, {QStringLiteral("state"), QStringLiteral("running")},
        {QStringLiteral("count"), m_count}, {QStringLiteral("name"), m_name}, {QStringLiteral("layout"), m_layout},
        {QStringLiteral("capabilities"), QVariantMap{{QStringLiteral("back"), true}}}}};
}

void MovedWindowsProvider::layoutOpened(const QString &name)
{
    m_layoutAge.start();
    if (m_layout == name && !m_waits.isActive()) return;
    m_layout = name;
    m_waits.stop();
    if (!m_token.isEmpty()) Q_EMIT changed();
}

void MovedWindowsProvider::invoke(const QString &id, int generation, const QString &action)
{
    if (action != QLatin1String("back") || m_token.isEmpty() || generation != m_generation
        || id != QLatin1String(Prefix) + m_token) return;
    // Kadunce says when they have gone back. Where it could not, as with a
    // window in hand, the row stays; with no Kadunce to ask, it goes.
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(Kadunce::method(Kadunce::PutBackBroughtOver, {m_token}), 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, token = m_token] {
        if (watcher->isError() && token == m_token) forget();
        watcher->deleteLater();
    });
}

// Asked once at the start, for the desktop that comes back within the minute,
// and when Kadunce says it changed, never on a timer.
void MovedWindowsProvider::ask()
{
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(Kadunce::method(Kadunce::BroughtOver), 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        watcher->deleteLater();
        take(reply.isError() ? QVariantMap() : reply.value());
    });
}

void MovedWindowsProvider::take(const QVariantMap &moved)
{
    const QString token = moved.value(QStringLiteral("token")).toString();
    const int count = moved.value(QStringLiteral("count")).toInt();
    if (token.isEmpty() || count <= 0) { forget(); return; }
    if (token == m_done) return;
    const QStringList names = moved.value(QStringLiteral("names")).toStringList();
    m_count = count;
    m_name = count == 1 ? names.value(0) : QString();
    if (token != m_token) {
        m_token = token;
        ++m_generation;
        m_lasts.start();
        if (!m_layoutAge.isValid() || m_layoutAge.hasExpired(SameLayoutMs)) {
            m_layout.clear();
            m_waits.start();
            return;
        }
    }
    Q_EMIT changed();
}

void MovedWindowsProvider::forget()
{
    if (m_token.isEmpty()) return;
    m_done = m_token;
    m_token.clear();
    m_waits.stop();
    m_lasts.stop();
    Q_EMIT changed();
}
