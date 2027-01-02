/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusConnection>
#include <QList>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <functional>

// The person's own terminal as an island: its live window, held beside the
// cards by Kadunce (its docs/REQUESTS.md, A window held beside the cards).
// Minimized, it is out of sight and what runs in it goes on, and the island
// beside the dock stands for it. One is in sight at a time. The row is there
// while Kadunce can hold a window; without it, or with one that has no such
// call, there is none.
class TerminalProvider : public QObject
{
    Q_OBJECT

public:
    static constexpr char Id[] = "terminal";

    // Starts the terminal with this id in its environment; false when there
    // is no terminal application.
    using Start = std::function<bool(const QString &id)>;

    explicit TerminalProvider(const QDBusConnection &bus, QObject *parent = nullptr, Start start = {});

    // The one row. `state` is "open" while one is in sight. `sessions` has
    // the one used last first, each with its `id`, `title`, `folder`, what it
    // `runs`, what `finished` in it while it was away, whether it is `away`,
    // and the `workspace` it was left open on, if that isn't this one. For the
    // one in sight, `place` is where it stands, {x, y, width, height}, `settled`
    // whether it has stopped moving there, `typing` whether it is being typed
    // in, and `presses` counts the presses on it.
    QVariantList activities() const;

    // "new" opens one at {x, y, width, height}, and the one in sight goes
    // away. "minimize" puts that one away. Each, and "show", may say
    // {fromX, fromY}, the point a terminal comes out of or goes into, and
    // {toX, toY}, where the one it sends away goes. "show" and "end" take a session's
    // id, and "show" may take {id, x, y, width, height} to open it somewhere
    // else; "end" without an id means the one in sight. "along" is whether they go
    // from workspace to workspace. "end" asks only where something runs at
    // that moment: it comes into sight and `asks` in the row holds what, until
    // "endNow" or "keep". "dismiss" answers `missing`, no terminal application,
    // and `stopped`, one whose application failed. "release" gives every one
    // back to the desktop as an ordinary window.
    void invoke(const QString &action, const QVariant &value = {});

    // The command that starts the person's terminal as one window of its own,
    // empty when none is installed. Every session is a process of its own, so
    // that ending one never ends another.
    static QStringList command();
    // Where a terminal that fails leaves word of it.
    static QString failure(const QString &id);

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void onAvailable(bool here);
    void onChanged(const QString &window);
    void onGone(const QString &id);

private:
    struct Session {
        QString id;
        QString title;
        QString folder;
        QString runs;
        QString finished;
        QString workspace;
        qint64 process = 0;
        bool open = false;
        bool folded = false;
        bool here = true;
        QRectF place;
        bool moving = true;
        bool typing = false;
        int presses = 0;
        bool away() const { return folded || !here; }
    };
    void read();
    void take(const QJsonObject &window);
    void tell(const QString &method, const QVariantList &arguments);
    [[nodiscard]] qsizetype indexOf(const QString &id) const;
    void show(qsizetype index, const QVariantMap &asked = {});
    void open(const QVariantMap &place);
    void from(const QString &id, const QVariantMap &point);
    void end(const QVariant &asked, bool ask);
    // What runs in them now; whether anything changed.
    bool look();
    void update();

    QDBusConnection m_bus;
    Start m_start;
    bool m_available = false;
    bool m_along = false;
    // The one used last first.
    QList<Session> m_sessions;
    // While one is away, for what its island says.
    QTimer m_looking;
    QString m_asks;
    bool m_missing = false;
    bool m_stopped = false;
    // The terminal application's picture, and where one was last asked for.
    QString m_icon = QStringLiteral("utilities-terminal");
    QRectF m_place;
};
