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
#include <QVariantList>

#include <functional>

// The terminal beside the dock: the person's own terminal application, its
// live window held beside the cards by Kadunce (its docs/REQUESTS.md, A window
// held beside the cards). A press opens one, puts it out of sight or brings it
// back, and nothing that runs in it ends meanwhile. Several take turns in one
// place. The row is there while Kadunce can hold a window; without it, or with
// one that has no such call, there is none.
class TerminalProvider : public QObject
{
    Q_OBJECT

public:
    static constexpr char Id[] = "terminal";

    // Starts the terminal with this id in its environment; false when there
    // is no terminal application.
    using Start = std::function<bool(const QString &id)>;

    explicit TerminalProvider(const QDBusConnection &bus, QObject *parent = nullptr, Start start = {});

    // The one row: `state` is "none", "open" (in sight) or "folded" (away, or
    // on another workspace), with `along`, `current` and the `sessions`, each
    // an `id` and a `title`.
    QVariantList activities() const;

    // "toggle" and "new" take the place as {x, y, width, height}; "show" and
    // "end" a session's id, "along" whether it goes from workspace to
    // workspace. "end" asks first where something runs: `asks` in the row
    // then holds what, until "endNow" or "keep".
    void invoke(const QString &action, const QVariant &value = {});

    // The command that starts the person's terminal as one window of its own,
    // empty when none is installed. Every session is a process of its own, so
    // that ending one never ends another.
    static QStringList command();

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
        qint64 process = 0;
        bool open = false;
        bool folded = false;
        bool here = true;
    };
    void read();
    void take(const QJsonObject &window);
    void tell(const QString &method, const QVariantList &arguments);
    void show(int index);
    void open(const QRectF &place);
    [[nodiscard]] bool inSight() const;
    void update();

    QDBusConnection m_bus;
    Start m_start;
    bool m_available = false;
    bool m_along = false;
    QList<Session> m_sessions;
    int m_current = 0;
    QString m_asks;
    bool m_missing = false;
    int m_generation = 0;
};
