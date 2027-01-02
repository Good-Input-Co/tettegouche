/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "TerminalProvider.h"
#include "KadunceClient.h"
#include "TerminalJobs.h"

#include <KConfigGroup>
#include <KIO/CommandLauncherJob>
#include <KService>
#include <KSharedConfig>
#include <KShell>

#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFile>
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

QVariantMap rect(const QRectF &place)
{
    return {{QStringLiteral("x"), place.x()}, {QStringLiteral("y"), place.y()},
            {QStringLiteral("width"), place.width()}, {QStringLiteral("height"), place.height()}};
}

QString desktopFileOf(const QString &program)
{
    const QString name = QFileInfo(program).fileName();
    return name == QLatin1String("konsole") ? QStringLiteral("org.kde.konsole")
        : name == QLatin1String("ghostty") ? QStringLiteral("com.mitchellh.ghostty") : name;
}

// Whether the person set the room round a terminal's text, which is then theirs
// to keep.
bool setsGhosttyRoom()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/ghostty/");
    for (const char *name : {"config", "config.ghostty"}) {
        QFile file(folder + QLatin1String(name));
        if (!file.open(QIODevice::ReadOnly)) continue;
        while (!file.atEnd()) if (file.readLine().trimmed().startsWith("window-padding-")) return true;
    }
    return false;
}

bool setsKonsoleRoom()
{
    const QString profile = KSharedConfig::openConfig(QStringLiteral("konsolerc"))->group(QStringLiteral("Desktop Entry"))
        .readEntry("DefaultProfile", QString());
    const QString file = profile.isEmpty() ? QString()
        : QStandardPaths::locate(QStandardPaths::GenericDataLocation, QLatin1String("konsole/") + profile);
    return !file.isEmpty() && KConfig(file, KConfig::SimpleConfig).group(QStringLiteral("General")).hasKey("TerminalMargin");
}

QString icon()
{
    const auto service = KService::serviceByDesktopName(desktopFileOf(TerminalProvider::command().value(0)));
    return service && !service->icon().isEmpty() ? service->icon() : QStringLiteral("utilities-terminal");
}

// In a unit of its own, as anything started from a launcher is, so that it
// outlives the panel.
bool startTerminal(const QString &id)
{
    QStringList command = TerminalProvider::command();
    if (command.isEmpty()) return false;
    const QString desktop = desktopFileOf(command.first());
    // A terminal that fails, as a crash does, says so before it is gone. One
    // that is closed or told to leave ends without a word.
    command = QStringList{QStringLiteral("-c"),
        QStringLiteral("word=$1; shift; \"$@\"; end=$?; case $end in 129|130|137|143) ;; *) [ $end -lt 128 ] || : > \"$word\" ;; esac"),
        QStringLiteral("sh"), TerminalProvider::failure(id)} + command;
    auto *job = new KIO::CommandLauncherJob(QStringLiteral("/bin/sh"), command);
    job->setDesktopName(desktop);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("KADUNCE_HOLD"), id);
    job->setProcessEnvironment(environment);
    job->setWorkingDirectory(QDir::homePath());
    job->start();
    return true;
}
}

QString TerminalProvider::failure(const QString &id)
{
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QLatin1String("/tettegouche-") + id + QLatin1String("-failed");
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
        // The corners are round, and a line to pull lies at the foot.
        if (name == QLatin1String("ghostty")) {
            command << QStringLiteral("--gtk-single-instance=false") << QStringLiteral("--window-decoration=none")
                    << QStringLiteral("--confirm-close-surface=false") << QStringLiteral("--resize-overlay=never");
            if (!setsGhosttyRoom()) command << QStringLiteral("--window-padding-x=14") << QStringLiteral("--window-padding-y=14,26");
        } else if (name == QLatin1String("konsole")) {
            command << QStringLiteral("--separate") << QStringLiteral("--hide-menubar") << QStringLiteral("--hide-tabbar")
                    << QStringLiteral("--hide-toolbars");
            if (!setsKonsoleRoom()) command << QStringLiteral("-p") << QStringLiteral("TerminalMargin=14");
        }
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
    m_looking.setInterval(2000);
    connect(&m_looking, &QTimer::timeout, this, [this] { if (look()) update(); });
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
        m_icon = icon();
        const QJsonArray windows = QJsonDocument::fromJson(reply.value().toUtf8()).array();
        for (const QJsonValue &window : windows) take(window.toObject());
        std::stable_partition(m_sessions.begin(), m_sessions.end(), [](const Session &each) { return !each.folded; });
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
    m_stopped = false;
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
    found->workspace = window.value(QLatin1String("workspace")).toString();
    found->moving = !found->open || window.value(QLatin1String("moving")).toBool();
    found->typing = window.value(QLatin1String("typing")).toBool();
    found->presses = window.value(QLatin1String("presses")).toInt();
    if (window.contains(QLatin1String("x")))
        found->place = QRectF(window.value(QLatin1String("x")).toDouble(), window.value(QLatin1String("y")).toDouble(),
                              window.value(QLatin1String("width")).toDouble(), window.value(QLatin1String("height")).toDouble());
    if (window.value(QLatin1String("along")).toBool()) m_along = true;
}

void TerminalProvider::onGone(const QString &id)
{
    const qsizetype index = indexOf(id);
    if (index < 0) return;
    const bool seen = !m_sessions.at(index).away();
    m_sessions.removeAt(index);
    m_asks.clear();
    // Its word comes as it ends, a moment after its window.
    QTimer::singleShot(300, this, [this, id, seen] {
        if (!QFile::remove(failure(id)) || !seen || !m_available || (!m_sessions.isEmpty() && !m_sessions.first().away())) return;
        m_stopped = true;
        update();
    });
    update();
}

qsizetype TerminalProvider::indexOf(const QString &id) const
{
    for (qsizetype each = 0; each < m_sessions.size(); ++each)
        if (m_sessions.at(each).id == id) return each;
    return -1;
}

void TerminalProvider::tell(const QString &method, const QVariantList &arguments)
{
    QDBusMessage message = held(method);
    message.setArguments(arguments);
    m_bus.asyncCall(message);
}

void TerminalProvider::show(qsizetype index, const QVariantMap &asked)
{
    // What the one going away runs is told from here on.
    look();
    for (qsizetype each = 0; each < m_sessions.size(); ++each)
        if (each != index && !m_sessions.at(each).folded) {
            m_sessions[each].folded = true;
            if (asked.contains(QStringLiteral("toX")))
                tell(QStringLiteral("origin"), {m_sessions.at(each).id, asked.value(QStringLiteral("toX")).toDouble(), asked.value(QStringLiteral("toY")).toDouble()});
            tell(QStringLiteral("fold"), {m_sessions.at(each).id});
        }
    m_sessions.move(index, 0);
    Session &session = m_sessions.first();
    session.folded = false;
    session.here = true;
    session.finished.clear();
    tell(QStringLiteral("show"), {session.id});
}

void TerminalProvider::from(const QString &id, const QVariantMap &point)
{
    if (point.contains(QStringLiteral("fromX")))
        tell(QStringLiteral("origin"), {id, point.value(QStringLiteral("fromX")).toDouble(), point.value(QStringLiteral("fromY")).toDouble()});
}

void TerminalProvider::open(const QVariantMap &asked)
{
    const QRectF place = placeIn(asked);
    if (place.isEmpty()) return;
    m_place = place;
    const QString id = QStringLiteral("terminal-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    // Kadunce knows of it before its window can come.
    tell(QStringLiteral("hold"), {id, place.x(), place.y(), place.width(), place.height()});
    from(id, asked);
    if (m_along) tell(QStringLiteral("follow"), {id, true});
    m_missing = !m_start(id);
    m_icon = icon();
    if (m_missing) {
        tell(QStringLiteral("release"), {id});
        return;
    }
    Session &session = m_sessions.emplaceBack();
    session.id = id;
    session.place = place;
    // The one in sight goes to the island, not back into the button.
    show(m_sessions.size() - 1, asked);
}

void TerminalProvider::end(const QVariant &value, bool ask)
{
    const QVariantMap asked = value.toMap();
    const QString id = asked.value(QStringLiteral("id"), asked.isEmpty() ? value : QVariant()).toString();
    qsizetype index = indexOf(id);
    if (index < 0 && id.isEmpty() && !m_sessions.isEmpty() && !m_sessions.first().away()) index = 0;
    if (index < 0) return;
    look();
    const QString runs = m_sessions.at(index).runs;
    if (!ask || runs.isEmpty()) {
        tell(QStringLiteral("close"), {m_sessions.at(index).id});
        return;
    }
    if (m_sessions.at(index).away()) {
        if (const QRectF place = placeIn(asked); !place.isEmpty())
            tell(QStringLiteral("place"), {m_sessions.at(index).id, place.x(), place.y(), place.width(), place.height()});
        from(m_sessions.at(index).id, asked);
        show(index, asked);
    }
    m_asks = runs;
}

void TerminalProvider::invoke(const QString &action, const QVariant &value)
{
    if (!m_available) return;
    m_asks.clear();
    if (action != QLatin1String("along")) m_missing = m_stopped = false;
    if (action == QLatin1String("new")) {
        open(value.toMap());
    } else if (action == QLatin1String("minimize")) {
        if (!m_sessions.isEmpty() && !m_sessions.first().away()) {
            look();
            m_sessions.first().folded = true;
            from(m_sessions.first().id, value.toMap());
            tell(QStringLiteral("fold"), {m_sessions.first().id});
        }
    } else if (action == QLatin1String("show")) {
        const QVariantMap asked = value.toMap();
        if (const qsizetype index = indexOf(asked.value(QStringLiteral("id"), value).toString()); index >= 0) {
            // It opens on the side its island is on, which may have changed.
            if (const QRectF place = placeIn(value); !place.isEmpty())
                tell(QStringLiteral("place"), {m_sessions.at(index).id, place.x(), place.y(), place.width(), place.height()});
            from(m_sessions.at(index).id, asked);
            show(index, asked);
        }
    } else if (action == QLatin1String("along")) {
        m_along = value.toBool();
        for (const Session &session : std::as_const(m_sessions)) tell(QStringLiteral("follow"), {session.id, m_along});
    } else if (action == QLatin1String("end") || action == QLatin1String("endNow")) {
        end(value, action == QLatin1String("end"));
    } else if (action == QLatin1String("release")) {
        for (const Session &session : std::as_const(m_sessions)) tell(QStringLiteral("release"), {session.id});
    }
    update();
}

bool TerminalProvider::look()
{
    bool changed = false;
    const auto all = TerminalJobs::processes();
    for (Session &session : m_sessions) {
        if (session.process <= 0) continue;
        const auto now = TerminalJobs::standing(session.process, all);
        if (now.runs == session.runs && now.folder == session.folder) continue;
        // One that was running when it was put away, or since, has finished.
        if (now.runs.isEmpty() && !session.runs.isEmpty() && session.away()) session.finished = session.runs;
        else if (!now.runs.isEmpty()) session.finished.clear();
        session.runs = now.runs;
        session.folder = now.folder;
        changed = true;
    }
    return changed;
}

void TerminalProvider::update()
{
    const bool away = std::any_of(m_sessions.cbegin(), m_sessions.cend(), [](const Session &each) { return each.away(); });
    if (!away) m_looking.stop();
    else if (!m_looking.isActive()) {
        look();
        m_looking.start();
    }
    Q_EMIT changed();
}

QVariantList TerminalProvider::activities() const
{
    if (!m_available) return {};
    QVariantList sessions;
    for (const Session &session : m_sessions)
        sessions.append(QVariantMap{{QStringLiteral("id"), session.id}, {QStringLiteral("title"), session.title},
                                    {QStringLiteral("folder"), session.folder}, {QStringLiteral("runs"), session.runs},
                                    {QStringLiteral("finished"), session.finished}, {QStringLiteral("away"), session.away()},
                                    {QStringLiteral("workspace"), session.here || session.folded ? QString() : session.workspace},
                                    {QStringLiteral("place"), rect(session.place)},
                                    {QStringLiteral("settled"), !session.moving}, {QStringLiteral("typing"), session.typing},
                                    {QStringLiteral("presses"), session.presses}});
    const bool open = !m_sessions.isEmpty() && !m_sessions.first().away();
    QVariantMap able;
    for (const char *each : {"new", "minimize", "show", "along", "end", "endNow", "keep", "dismiss"}) able.insert(QString::fromLatin1(each), true);
    return {QVariantMap{
        {QStringLiteral("id"), QString::fromLatin1(Id)}, {QStringLiteral("generation"), 1},
        {QStringLiteral("kind"), QString::fromLatin1(Id)},
        {QStringLiteral("state"), m_sessions.isEmpty() ? QStringLiteral("none") : open ? QStringLiteral("open") : QStringLiteral("away")},
        {QStringLiteral("along"), m_along}, {QStringLiteral("asks"), m_asks}, {QStringLiteral("missing"), m_missing},
        {QStringLiteral("stopped"), m_stopped}, {QStringLiteral("icon"), m_icon}, {QStringLiteral("place"), rect(m_place)}, {QStringLiteral("capabilities"), able},
        {QStringLiteral("sessions"), sessions}}};
}
