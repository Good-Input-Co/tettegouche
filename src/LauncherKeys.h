/* SPDX-License-Identifier: GPL-2.0-or-later */

#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>

#include <functional>
#include <memory>
#include <utility>

class QAction;

// Meta+G for Apps, Meta+E for Files and Meta+N for a quick note, listed once per Plasma
// process in KDE's own shortcut settings under Tettegouche, however many
// Tettegouche widgets that process holds. A press goes to the earliest widget
// still present, so exactly one launcher answers it.
class LauncherKeys final : public QObject
{
    Q_OBJECT

public:
    using Opener = std::function<void(const QString &drawer)>;

    static std::shared_ptr<LauncherKeys> acquire();
    ~LauncherKeys() override;

    void attach(QObject *owner, Opener open);
    void detach(QObject *owner);
    QAction *action(const QString &drawer) const;

private:
    LauncherKeys();
    void press(const QString &drawer);

    QList<std::pair<QPointer<QObject>, Opener>> m_owners;
    QAction *m_apps = nullptr;
    QAction *m_files = nullptr;
    QAction *m_note = nullptr;
    // The drawer whose key was last pressed, until it is let go.
    static constexpr int RepeatGapMs = 1000;
    QString m_heldDrawer;
    QElapsedTimer m_heldSince;
};
