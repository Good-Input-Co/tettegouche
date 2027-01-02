#pragma once
#include "MprisActivityProvider.h"
#include "DesktopJobProvider.h"
#include "DriveActivityProvider.h"
#include "FinishNotices.h"
#include "ScreenShareProvider.h"
#include "WaitingAppProvider.h"
#include "IncomingFileProvider.h"
#include "TetteTransferProvider.h"
#include "CoreFactProvider.h"
#include "MovedWindowsProvider.h"
#include "NotesIslandProvider.h"
#include "ShowDesktopProvider.h"
#include "TerminalProvider.h"
#include <memory>
#include <QPointer>
#include <QSet>
#include <QTimer>

class ActivityModel : public QObject {
    Q_OBJECT
public:
    static std::shared_ptr<ActivityModel> acquire();
    // The window in use, and the keys back to it: Plasma leaves them with a
    // panel that has stopped asking for them, unless Esc was pressed there.
    void keepWindowInUse();
    void returnToWindow();
    // Whether this Plasma is the one the build read Plasma's window list and
    // job list for (PlasmaMatch.h). On another, waiting applications and
    // Plasma's desktop jobs stay off, with a warning in the log.
    static bool readsPlasma();
    // `windows` is Plasma's window list, for applications waiting on the
    // person; without one, none wait.
    explicit ActivityModel(const QDBusConnection &bus, const QString &downloads, QAbstractItemModel *windows = nullptr,
                           QObject *parent = nullptr);
    QVariantList activities() const { return m_rows; }
    // Split Rock's Core, whose facts Search finds as well.
    CoreFactProvider *core() { return &m_core; }
    // Whether this panel shows the quick note's island, so folded notes are
    // left to it.
    void showNoteIsland(const void *panel, bool shown) { m_noteIsland.setShownBy(panel, shown); }
    // Whether this panel has room for the terminals' island. With nowhere
    // left to bring one back from, each becomes an ordinary window.
    void showTerminals(const void *panel, bool shown);
    void letTerminalsGo() { m_terminal.invoke(QStringLiteral("release")); }
    void invoke(const QString &id, int generation, const QString &action, const QVariant &value = {});
    QUrl destinationForReveal(const QString &id, int generation) const;
    // Show in Files was used on this row; an end waiting there goes no further.
    void revealed(const QString &id, int generation);
    // The person set this row aside: media until it starts playing again,
    // anything else until its source ends. An end or a drive waiting out its
    // minute is filed now, and a transfer set aside is filed as soon as it ends.
    // The quick note's island is never set aside.
    void setAside(const QString &id, int generation);
Q_SIGNALS:
    void changed();
    // Show in Files was chosen on the notice of a file that arrived.
    void revealRequested(const QString &path);
    // A drive plugged in was chosen, in Ambient or on its notice.
    void driveOpenRequested(const QString &udi);
    // A drive with nothing on it was chosen: open where it can be formatted.
    void driveFormatRequested(const QString &udi);
private:
    friend class ActivityProviderTest;
    void refresh();
    // After a player's Raise, the window that plays it, through Plasma's
    // window list (bringPlayerForward in ActivityModel.cpp).
    void bringPlayerForward(uint pid, const QString &title);
    void reconcile(const QVariantList &transfers, const QVariantList &media, const QVariantList &files,
                   const QVariantList &drives = {});
    MprisActivityProvider m_media;
    QPointer<QAbstractItemModel> m_windows;
    QPersistentModelIndex m_windowInUse;
    DesktopJobProvider m_jobs;
    IncomingFileProvider m_files;
    TetteTransferProvider m_tette;
    FinishNotices m_notices;
    DriveActivityProvider m_drives;
    ScreenShareProvider m_screen;
    WaitingAppProvider m_waiting;
    CoreFactProvider m_core;
    MovedWindowsProvider m_moved;
    NotesIslandProvider m_noteIsland;
    ShowDesktopProvider m_desktop;
    TerminalProvider m_terminal;
    QSet<const void *> m_terminalPanels;
    QTimer m_terminalsAdrift;
    QVariantList m_rows;
    QMap<QString, QVariantMap> m_routes;
    QMap<QString, QString> m_presentations;
    QMap<QString, QSet<QString>> m_destinations;
    QMap<QString, QSet<QString>> m_claimedFiles;
    QMap<QString, qint64> m_consumedFiles;
    // Media set aside, and the state it was last seen in; other sources set aside.
    QHash<QString, QString> m_asideMedia;
    QSet<QString> m_aside;
    // Media paused leaves after a few minutes, until it plays again: when each
    // player stopped playing, and the timer for the next to leave.
    QHash<QString, qint64> m_pausedSince;
    qint64 m_pausedLingerUs = 180000000;
    // Media shows once it has played this long without a break, and from
    // then on for as long as its player lasts; zero shows it at once.
    QHash<QString, qint64> m_playingSince;
    QSet<QString> m_settledMedia;
    qint64 m_mediaSettleUs = 3000000;
    QTimer m_rest;
    QVariantList m_lastTransfers, m_lastMedia, m_lastFiles, m_lastDrives;
    int m_token = 0;
    bool m_refreshPending = false;
};
