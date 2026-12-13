/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QVariantList>

class QDBusServiceWatcher;

// The Show desktop island: a disc that sets every window aside so the desktop
// shows, and brings them back, the same switch as Plasma's Peek at Desktop.
// It reads and sets KWin's own showing-desktop state over KWin's interface,
// so a window that comes forward meanwhile ends it there too. The row is
// there while KWin answers on the session bus, and it is never set aside.
class ShowDesktopProvider : public QObject
{
    Q_OBJECT

public:
    static constexpr char Service[] = "org.kde.KWin";
    static constexpr char Path[] = "/KWin";
    static constexpr char Interface[] = "org.kde.KWin";
    static constexpr char Id[] = "desktop";

    explicit ShowDesktopProvider(const QDBusConnection &bus, QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool showing() const { return m_showing; }
    // The island's one row while KWin answers: state "showing" or "hidden".
    QVariantList activities() const;
    // The island's tap: the desktop shows, or the windows come back.
    void toggle();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void onShowingDesktopChanged(bool showing);

private:
    void read();
    void setState(bool available, bool showing);

    QDBusConnection m_bus;
    QDBusServiceWatcher *m_watcher = nullptr;
    bool m_available = false;
    bool m_showing = false;
    int m_generation = 0;
};
