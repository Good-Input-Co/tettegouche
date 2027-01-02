/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "TerminalProvider.h"
#include "KadunceClient.h"
#include "TerminalJobs.h"

#include <KConfigGroup>
#include <KIO/CommandLauncherJob>
#include <KSharedConfig>
#include <KShell>

#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace
{
QDBusMessage held(const QString &method)
{
    return QDBusMessage::createMethodCall(Kadunce::service(), Kadunce::HeldPath, Kadunce::HeldInterface, method);
}

QRectF placeIn(const QVariant &value)
{
    const QVariantMap place = value.toMap();
    return {place.value(QStringLiteral("x")).toDouble(), place.value(QStringLiteral("y")).toDouble(),
            place.value(QStringLiteral("width")).toDouble(), place.value(QStringLiteral("height")).toDouble()};
}

// In a unit of its own, as anything started from a launcher is, so that it
// outlives the panel.
bool startTerminal(const QString &id)
{
    QStringList command = TerminalProvider::command();
    if (command.isEmpty()) return false;
    const QString program = command.takeFirst();
    auto *job = new KIO::CommandLauncherJob(program, command);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("KADUNCE_HOLD"), id);
    job->setProcessEnvironment(environment);
    job->setWorkingDirectory(QDir::homePath());
    job->start();
    return true;
}
}

QStringList TerminalProvider::command()
{
    // KDE's own choice of terminal first, then the ones a desktop comes with.
    const KConfigGroup general(KSharedConfig::openConfig(QStringLiteral("kdeglobals")), QStringLiteral("General"));
    QStringList candidates{general.readEntry("TerminalApplication", QString()),
                           QStringLiteral("ghostty"), QStringLiteral("konsole")};
    for (const QString &candidate : std::as_const(candidates)) {
        QStringList command = KShell::splitArgs(candidate);
        if (command.isEmpty() || QStandardPaths::findExecutable(command.first()).isEmpty()) continue;
        const QString name = QFileInfo(command.first()).fileName();
        // The held window has no title bar, and the row asks before it ends
        // one that runs something, so the terminal need not ask again.
        if (name == QLatin1String("ghostty"))
            command << QStringLiteral("--gtk-single-instance=false") << QStringLiteral("--window-decoration=none")
                    << QStringLiteral("--confirm-close-surface=false") << QStringLiteral("--resize-overlay=never");
        else if (name == QLatin1String("konsole"))
            command << QStringLiteral("--separate") << QStringLiteral("--hide-menubar") << QStringLiteral("--hide-tabbar");
        return command;
    }
    return {};
}

TerminalProvider::TerminalProvider(const QDBusConnection &bus, QObject *parent, Start start)
    : QObject(parent), m_bus(bus), m_start(start ? std::move(start) : Start(startTerminal))
{
    const auto listen = [this](const char *signal, const char *slot) {
        m_bus.connect(Kadunce::service(), Kadunce::HeldPath, Kadunce::HeldInterface, QString::fromLatin1(signal), this, slot);
    };
    listen("available", SLOT(onAvailable(bool)));
    listen("changed", SLOT(onChanged(QString)));
    listen("gone", SLOT(onGone(QString)));
    auto *watcher = new QDBusServiceWatcher(Kadunce::service(), m_bus, QDBusServiceWatcher::WatchForUnregistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { onAvailable(false); });
    read();
}

// Asked at the start, for the terminals a panel that restarts left open.
void TerminalProvider::read()
{
    auto *call = new QDBusPendingCallWatcher(m_bus.asyncCall(held(QStringLiteral("windows"))), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *done) {
        done->deleteLater();
        const QDBusPendingReply<QString> reply = *done;
        if (reply.isError()) { onAvailable(false); return; }
        m_available = true;
        const QJsonArray windows = QJsonDocument::fromJson(reply.value().toUtf8()).array();
        for (const QJsonValue &window : windows) take(window.toObject());
        update();
    });
}

void TerminalProvider::onAvailable(bool here)
{
    if (here) { read(); return; }
    if (!m_available && m_sessions.isEmpty()) return;
    // Kadunce gave each window back to the desktop as it stopped.
    m_available = false;
    m_sessions.clear();
    m_asks.clear();
    update();
}

void TerminalProvider::onChanged(const QString &window)
{
    take(QJsonDocument::fromJson(window.toUtf8()).object());
    update();
}

void TerminalProvider::take(const QJsonObject &window)
{
    const QString id = window.value(QLatin1String("id")).toString();
    if (!id.startsWith(QLatin1String("terminal-"))) return;
    auto found = std::find_if(m_sessions.begin(), m_sessions.end(), [&id](const Session &each) { return each.id == id; });
    if (found == m_sessions.end()) {
        m_sessions.emplaceBack();
        found = std::prev(m_sessions.end());
        found->id = id;
    }
    found->title = window.value(QLatin1String("title")).toString();
    found->process = window.value(QLatin1String("process")).toInteger();
    found->open = window.value(QLatin1String("open")).toBool();
    found->folded = window.value(QLatin1String("folded")).toBool();
    found->here = !found->open || window.value(QLatin1String("here")).toBool();
    if (window.value(QLatin1String("along")).toBool()) m_along = true;
    if (!found->folded) m_current = int(std::distance(m_sessions.begin(), found));
}

void TerminalProvider::onGone(const QString &id)
{
    const auto found = std::find_if(m_sessions.cbegin(), m_sessions.cend(), [&id](const Session &each) { return each.id == id; });
    if (found == m_sessions.cend()) return;
    const int index = int(std::distance(m_sessions.cbegin(), found));
    const bool seen = index == m_current && !found->folded;
    m_sessions.erase(found);
    m_asks.clear();
    if (m_current > index || m_current >= m_sessions.size()) m_current = std::max(0, m_current - 1);
    // The next one takes the place of one that ended in sight.
    if (seen && !m_sessions.isEmpty()) show(m_current);
    update();
}

bool TerminalProvider::inSight() const
{
    return m_current < m_sessions.size() && !m_sessions.at(m_current).folded && m_sessions.at(m_current).here;
}

void TerminalProvider::tell(const QString &method, const QVariantList &arguments)
{
    QDBusMessage message = held(method);
    message.setArguments(arguments);
    m_bus.asyncCall(message);
}

void TerminalProvider::show(int index)
{
    for (int each = 0; each < m_sessions.size(); ++each)
        if (each != index && !m_sessions.at(each).folded) {
            m_sessions[each].folded = true;
            tell(QStringLiteral("fold"), {m_sessions.at(each).id});
        }
    m_current = index;
    Session &session = m_sessions[index];
    session.folded = false;
    session.here = true;
    tell(QStringLiteral("show"), {session.id});
}

void TerminalProvider::open(const QRectF &place)
{
    if (place.isEmpty()) return;
    const QString id = QStringLiteral("terminal-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    // Kadunce knows of it before its window can come.
    tell(QStringLiteral("hold"), {id, place.x(), place.y(), place.width(), place.height()});
    if (m_along) tell(QStringLiteral("follow"), {id, true});
    m_missing = !m_start(id);
    if (m_missing) {
        tell(QStringLiteral("release"), {id});
        return;
    }
    m_sessions.emplaceBack().id = id;
    show(int(m_sessions.size()) - 1);
}

void TerminalProvider::invoke(const QString &action, const QVariant &value)
{
    if (!m_available) return;
    const QString asked = std::exchange(m_asks, QString());
    if (action == QLatin1String("toggle")) {
        if (m_missing) m_missing = false;
        else if (m_sessions.isEmpty()) open(placeIn(value));
        else if (inSight()) {
            m_sessions[m_current].folded = true;
            tell(QStringLiteral("fold"), {m_sessions.at(m_current).id});
        } else {
            const QRectF place = placeIn(value);
            if (!place.isEmpty())
                tell(QStringLiteral("place"), {m_sessions.at(m_current).id, place.x(), place.y(), place.width(), place.height()});
            show(m_current);
        }
    } else if (action == QLatin1String("new")) {
        open(placeIn(value));
    } else if (action == QLatin1String("along")) {
        m_along = value.toBool();
        for (const Session &session : std::as_const(m_sessions)) tell(QStringLiteral("follow"), {session.id, m_along});
    } else if (action == QLatin1String("show")) {
        for (int each = 0; each < m_sessions.size(); ++each)
            if (m_sessions.at(each).id == value.toString()) { show(each); break; }
    } else if ((action == QLatin1String("end") || action == QLatin1String("endNow")) && m_current < m_sessions.size()) {
        const Session &session = m_sessions.at(m_current);
        const QString runs = action == QLatin1String("end") && session.process > 0 ? TerminalJobs::running(session.process) : QString();
        // What was asked about may have ended while the person read it.
        if (!runs.isEmpty() && asked.isEmpty()) m_asks = runs;
        else tell(QStringLiteral("close"), {session.id});
    }
    update();
}

void TerminalProvider::update()
{
    ++m_generation;
    Q_EMIT changed();
}

QVariantList TerminalProvider::activities() const
{
    if (!m_available) return {};
    QVariantList sessions;
    for (const Session &session : m_sessions)
        sessions.append(QVariantMap{{QStringLiteral("id"), session.id}, {QStringLiteral("title"), session.title}});
    return {QVariantMap{
        {QStringLiteral("id"), QString::fromLatin1(Id)}, {QStringLiteral("generation"), m_generation},
        {QStringLiteral("kind"), QString::fromLatin1(Id)},
        {QStringLiteral("state"), m_sessions.isEmpty() ? QStringLiteral("none") : inSight() ? QStringLiteral("open") : QStringLiteral("folded")},
        {QStringLiteral("along"), m_along}, {QStringLiteral("asks"), m_asks}, {QStringLiteral("missing"), m_missing},
        {QStringLiteral("current"), m_sessions.isEmpty() ? QString() : m_sessions.at(m_current).id},
        {QStringLiteral("sessions"), sessions}}};
}
