/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusConnection>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

// The windows a saved layout brought here from other workspaces, because their
// apps open only the one: read from Kadunce, which moved them and can put them
// back. One row says how many, or the app's name for one, and which layout, for
// a minute, or until they are put back, set aside, closed or moved on by hand.
// Without Kadunce, or with one that has no such call, there is none.
class MovedWindowsProvider : public QObject
{
    Q_OBJECT
public:
    static constexpr char Prefix[] = "moved:";

    explicit MovedWindowsProvider(const QDBusConnection &bus, QObject *parent = nullptr);
    QVariantList activities() const;
    // Split Rock's Core opened a layout of this name. Kadunce knows the
    // windows and not the name, and either may be heard from first.
    void layoutOpened(const QString &name);
    // "back" puts them where they were.
    void invoke(const QString &id, int generation, const QString &action);
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void ask();
private:
    void take(const QVariantMap &moved);
    void forget();
    QDBusConnection m_bus;
    QString m_token;
    int m_count = 0;
    QString m_name;
    QString m_layout;
    QElapsedTimer m_layoutAge;
    // A moment for the layout's name to come, so the island opens whole.
    QTimer m_waits;
    QTimer m_lasts;
    // A minute over, its windows' closing brings nothing back.
    QString m_done;
    int m_generation = 0;
};
