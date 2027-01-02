/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The launcher against a stand-in Kadunce on a private bus: the guest
// handshake it speaks, what it asks and tells as it opens, launches and
// closes, a slow Kadunce that holds nothing up, an open application brought
// forward, and, with no Kadunce, Plasma's window list in its place. The stand-in answers from a thread of its own on
// a connection of its own, so the launcher's waiting calls are answered as
// KWin answers them. Nothing of the person's is read or written.

#include "ApplicationCatalog.h"
#include "FileBrowser.h"
#include "LauncherController.h"
#include "VoiceClient.h"
#include "OmniResults.h"
#include "OpenWindows.h"

#include <KRunner/RunnerManager>
#include <KSycoca>

#include <QDBusConnection>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QQuickView>
#include <QScopeGuard>
#include <QScreen>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <memory>

namespace
{
const QString KWinName = QStringLiteral("org.kde.KWin");

QString contextWith(const QString &appId, const QString &windowId, bool elsewhere = false)
{
    const QJsonObject application{{QStringLiteral("windowId"), windowId}, {QStringLiteral("appId"), appId},
                                  {QStringLiteral("title"), appId}};
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("schema"), QStringLiteral("co.goodinput.kadunce.workspace-context")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("applications"), elsewhere ? QJsonArray() : QJsonArray{application}},
        {QStringLiteral("elsewhere"), elsewhere ? QJsonArray{application} : QJsonArray()}}).toJson(QJsonDocument::Compact));
}
}

// Made by the stand-in terminal's New window.
QString newWindowMark() { return qEnvironmentVariable("XDG_DATA_HOME") + QStringLiteral("/new-window-opened"); }

// Kadunce as the launcher sees it: each call it was asked, in order, and the
// answers it is set to give.
class StandInKadunce : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce")
public:
    int protocol = 3;
    bool accepts = true;
    bool activates = true;
    // How long a guest's begin takes to answer, as a busy KWin takes.
    int delay = 0;
    // How long bringing a window forward takes to answer.
    int activateDelay = 0;
    QString output;
    QString context;

    QStringList calls()
    {
        QMutexLocker locked(&m_lock);
        return m_calls;
    }
    void forget()
    {
        QMutexLocker locked(&m_lock);
        m_calls.clear();
    }
    void set(const std::function<void(StandInKadunce &)> &change)
    {
        QMutexLocker locked(&m_lock);
        change(*this);
    }

public Q_SLOTS:
    Q_SCRIPTABLE int launcherGuestProtocolVersion() { return note(QStringLiteral("launcherGuestProtocolVersion"), protocol); }
    Q_SCRIPTABLE QString beginLauncherGuest(const QString &launcher)
    {
        int wait = 0;
        {
            QMutexLocker locked(&m_lock);
            wait = delay;
        }
        QThread::msleep(wait);
        QMutexLocker locked(&m_lock);
        m_calls << QStringLiteral("beginLauncherGuest ") + launcher;
        const QJsonObject card{{QStringLiteral("x"), 100}, {QStringLiteral("y"), 50},
                               {QStringLiteral("width"), 600}, {QStringLiteral("height"), 400}};
        return QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("protocol"), protocol}, {QStringLiteral("accepted"), accepts},
            {QStringLiteral("output"), output}, {QStringLiteral("card"), accepts ? card : QJsonObject()},
            {QStringLiteral("active"), card}}).toJson(QJsonDocument::Compact));
    }
    Q_SCRIPTABLE void endLauncherGuest() { note(QStringLiteral("endLauncherGuest"), 0); }
    Q_SCRIPTABLE void resizeLauncherGuest(double width, double height)
    {
        note(QStringLiteral("resizeLauncherGuest ") + QString::number(width) + QLatin1Char(' ') + QString::number(height), 0);
    }
    Q_SCRIPTABLE void updateLauncherGuest(double delta) { note(QStringLiteral("updateLauncherGuest ") + QString::number(delta), 0); }
    Q_SCRIPTABLE bool finishLauncherGuest(double delta) { return note(QStringLiteral("finishLauncherGuest ") + QString::number(delta), true); }
    Q_SCRIPTABLE bool prepareLauncherGuestLaunch(const QStringList &identities, const QString &token)
    {
        QMutexLocker locked(&m_lock);
        m_calls << QStringLiteral("prepareLauncherGuestLaunch ") + identities.join(QLatin1Char(','));
        m_token = token;
        return true;
    }
    Q_SCRIPTABLE void cancelLauncherGuestLaunch() { note(QStringLiteral("cancelLauncherGuestLaunch"), 0); }
    Q_SCRIPTABLE bool activateApplicationWindow(const QString &window)
    {
        int wait;
        {
            QMutexLocker locked(&m_lock);
            wait = activateDelay;
        }
        if (wait > 0) QThread::msleep(wait);
        return note(QStringLiteral("activateApplicationWindow ") + window, activates);
    }
    Q_SCRIPTABLE QString workspaceContext()
    {
        QMutexLocker locked(&m_lock);
        m_calls << QStringLiteral("workspaceContext");
        return context;
    }

public:
    QString token()
    {
        QMutexLocker locked(&m_lock);
        return m_token;
    }

private:
    template<typename T>
    T note(const QString &call, T answer)
    {
        QMutexLocker locked(&m_lock);
        m_calls << call;
        return answer;
    }
    QMutex m_lock;
    QStringList m_calls;
    QString m_token;
};

// Plasma's window list as its QML module serves it: rows with its role
// names, and requestActivate.
class StandInWindows : public QStandardItemModel
{
    Q_OBJECT
public:
    StandInWindows()
    {
        setItemRoleNames({{Qt::DisplayRole, "display"}, {Qt::UserRole + 1, "AppId"}, {Qt::UserRole + 2, "AppName"},
                          {Qt::UserRole + 3, "IsWindow"}, {Qt::UserRole + 4, "WinIdList"},
                          {Qt::UserRole + 5, "SkipTaskbar"}, {Qt::UserRole + 6, "IsActive"}});
    }
    void addWindow(const QString &appId, const QString &name, const QString &window, bool skip = false)
    {
        auto *item = new QStandardItem(name);
        item->setData(appId, Qt::UserRole + 1);
        item->setData(name, Qt::UserRole + 2);
        item->setData(true, Qt::UserRole + 3);
        item->setData(QVariantList{window}, Qt::UserRole + 4);
        item->setData(skip, Qt::UserRole + 5);
        appendRow(item);
    }
    QStringList activated;
    Q_INVOKABLE void requestActivate(const QModelIndex &index)
    {
        activated << index.data(Qt::UserRole + 4).toList().value(0).toString();
    }
};

class LauncherControllerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The chooser stands over the window that asked: the application's own
    // latest window, else the one in focus, out of Kadunce's context.
    void pickParentFrame()
    {
        const QString context = QStringLiteral(R"({"applications":[
            {"appId":"org.kde.kate","focused":true,"minimized":false,"lastActivated":5,
             "corners":{"frame":"0,0 800x600"}},
            {"appId":"shuffle-settings","focused":false,"minimized":false,"lastActivated":3,
             "corners":{"frame":"1280,40 1200x1500"}},
            {"appId":"shuffle-settings","focused":false,"minimized":false,"lastActivated":7,
             "corners":{"frame":"1300.5,60 1000x1400"}},
            {"appId":"shuffle-settings","focused":false,"minimized":true,"lastActivated":9,
             "corners":{"frame":"10,10 100x100"}}]})");
        QCOMPARE(LauncherController::parentFrame(context, QStringLiteral("shuffle-settings")),
                 QRectF(1300.5, 60, 1000, 1400));
        QCOMPARE(LauncherController::parentFrame(context, QString()), QRectF(0, 0, 800, 600));
        QCOMPARE(LauncherController::parentFrame(context, QStringLiteral("other")), QRectF(0, 0, 800, 600));
        QVERIFY(LauncherController::parentFrame(QStringLiteral("{}"), QString()).isEmpty());
        QVERIFY(LauncherController::parentFrame(QStringLiteral("not json"), QStringLiteral("x")).isEmpty());
    }

    void initTestCase()
    {
        const QString applications = qEnvironmentVariable("XDG_DATA_HOME") + QStringLiteral("/applications/");
        QVERIFY(QDir().mkpath(applications));
        QFile alpha(applications + QStringLiteral("alpha.desktop"));
        QVERIFY(alpha.open(QIODevice::WriteOnly));
        alpha.write("[Desktop Entry]\nType=Application\nName=Alpha\nExec=true\n");
        alpha.close();
        QFile terminal(applications + QStringLiteral("terminal.desktop"));
        QVERIFY(terminal.open(QIODevice::WriteOnly));
        terminal.write("[Desktop Entry]\nType=Application\nName=Terminal\nExec=true\nActions=quiet;new-window;\n\n"
                       "[Desktop Action quiet]\nName=Quiet\nExec=true\n\n"
                       "[Desktop Action new-window]\nName=New Window\nExec=touch " + newWindowMark().toUtf8() + "\n");
        terminal.close();
        KSycoca::self()->ensureCacheValid();

        m_kadunce.output = QGuiApplication::primaryScreen()->name();
        m_kadunce.moveToThread(&m_kwinThread);
        m_kwinThread.start();
        m_kwin = std::make_unique<QDBusConnection>(
            QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("stand-in-kwin")));
        QVERIFY(m_kwin->isConnected());
        QVERIFY(m_kwin->registerObject(QStringLiteral("/Kadunce"), &m_kadunce, QDBusConnection::ExportScriptableSlots));
        QVERIFY(m_kwin->registerService(KWinName));

        m_view = std::make_unique<QQuickView>();
        m_view->resize(1280, 800);
        // No runner is loaded. Each installed runner has a thread of its own
        // that the manager only asks to stop as it goes, so on a computer with
        // Plasma's runners one could still be running as the test exits.
        m_runners.setAllowedRunners({QStringLiteral("no-runner")});
        m_results.setRunnerManager(&m_runners);
        m_catalog = std::make_unique<ApplicationCatalog>();
        m_controller = std::make_unique<LauncherController>(m_view.get(), &m_runners, &m_results, m_catalog.get(), true);
        m_openWindows = std::make_unique<OpenWindows>([this](QObject *) -> QAbstractItemModel * { return &m_windows; });
        m_controller->setOpenWindows(m_openWindows.get());
        QTest::qWait(100);
        QVERIFY(m_catalog->applicationRow(QStringLiteral("alpha.desktop")) >= 0);
    }

    // Kadunce speaking protocol 3 takes the launcher as its guest, knowing it
    // by its connection's name; closing ends the guest.
    void becomesKadunceGuest()
    {
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(m_controller->guestMode());
        QCOMPARE(m_controller->guestWidth(), 600);
        QCOMPARE(m_controller->guestHeight(), 400);
        // What is open is read alongside, in whichever order it is answered.
        QStringList calls = m_kadunce.calls();
        calls.removeAll(QStringLiteral("workspaceContext"));
        QCOMPARE(calls.value(0), QStringLiteral("launcherGuestProtocolVersion"));
        QCOMPARE(calls.value(1), QStringLiteral("beginLauncherGuest ") + QDBusConnection::sessionBus().baseService());

        m_controller->updateGuestDrag(12);
        QVERIFY(m_controller->finishGuestDrag(30));
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("updateLauncherGuest 12")));
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("finishLauncherGuest 30")));

        m_controller->close();
        QVERIFY(!m_view->isVisible());
        QVERIFY(!m_controller->guestMode());
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("endLauncherGuest")));
    }

    // Kadunce speaking protocol 4 lets Search size itself: it stands centred
    // on the middle card's centre at its own size and says that size once.
    void sizesItselfUnderProtocolFour()
    {
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.protocol = 4; });
        QVERIFY(QMetaObject::invokeMethod(m_controller.get(), "bridgeLost"));
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(m_controller->guestMode());
        QVERIFY(m_controller->guestSizesItself());
        QCOMPARE(m_controller->guestCardHeight(), 400);
        m_controller->sizeGuest(840, 300);
        QCOMPARE(m_controller->guestWidth(), 840);
        QCOMPARE(m_controller->guestHeight(), 300);
        // Centred on the card exactly: the card's place, less half the difference.
        QCOMPARE(m_controller->guestX(), 100 + (600 - 840) / 2);
        QCOMPARE(m_controller->guestY(), 50 + (400 - 300) / 2);
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("resizeLauncherGuest 840 300")));
        // A new height is said too: Kadunce takes a tap inside it as Search's.
        m_kadunce.forget();
        m_controller->sizeGuest(840, 380);
        QCOMPARE(m_controller->guestHeight(), 380);
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("resizeLauncherGuest 840 380")));
        // The same size again says nothing.
        m_kadunce.forget();
        m_controller->sizeGuest(840, 380);
        QTest::qWait(50);
        QVERIFY(!m_kadunce.calls().join(QLatin1Char('\n')).contains(QStringLiteral("resizeLauncherGuest")));
        m_controller->close();
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("endLauncherGuest")));
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.protocol = 3; });
        QVERIFY(QMetaObject::invokeMethod(m_controller.get(), "bridgeLost"));
        // Protocol 3 is asked again and kept for the tests that follow.
        m_controller->open();
        QTRY_VERIFY(m_controller->guestMode());
        QVERIFY(!m_controller->guestSizesItself());
        m_controller->close();
    }

    // The protocol is asked once for each Kadunce. Any other protocol, from
    // a Kadunce come since, or a guest declined, leaves the launcher floating.
    void floatsOtherwise()
    {
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(!m_kadunce.calls().contains(QStringLiteral("launcherGuestProtocolVersion")));
        m_controller->close();

        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.protocol = 2; });
        QVERIFY(QMetaObject::invokeMethod(m_controller.get(), "bridgeLost"));
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(!m_controller->guestMode());
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("launcherGuestProtocolVersion")));
        QVERIFY(!m_kadunce.calls().join(QLatin1Char('\n')).contains(QStringLiteral("beginLauncherGuest")));
        m_controller->close();

        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.protocol = 3; kadunce.accepts = false; });
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(!m_controller->guestMode());
        m_controller->close();
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.accepts = true; });
    }

    // A Kadunce slow to answer holds nothing up: open returns at once, the
    // launcher shows on its own once its wait has passed, and the place
    // Kadunce made when it does answer is given back.
    void showsWithoutWaitingOnKadunce()
    {
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.delay = 1500; });
        m_kadunce.forget();
        QElapsedTimer opening;
        opening.start();
        m_controller->open();
        QVERIFY(opening.elapsed() < 300);
        QVERIFY(!m_view->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(m_view->isVisible(), 1000);
        QVERIFY(opening.elapsed() < 1200);
        QVERIFY(!m_controller->guestMode());
        QTRY_VERIFY_WITH_TIMEOUT(m_kadunce.calls().contains(QStringLiteral("endLauncherGuest")), 3000);
        m_controller->close();
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.delay = 0; });
    }

    // A launch from Search as a guest is awaited as a card, by the
    // application's identity, until Kadunce says its window came.
    void awaitsALaunchedWindow()
    {
        m_controller->open();
        QTRY_VERIFY(m_controller->guestMode());
        const int alpha = m_catalog->applicationRow(QStringLiteral("alpha.desktop"));
        QVERIFY(m_controller->beginGuestApplicationLaunch(alpha, true));
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("prepareLauncherGuestLaunch alpha.desktop")));
        QSignalSpy ready(m_controller.get(), &LauncherController::guestLaunchReady);
        m_controller->completeGuestLaunch(QStringLiteral("another"));
        QCOMPARE(ready.count(), 0);
        m_controller->completeGuestLaunch(m_kadunce.token());
        QCOMPARE(ready.count(), 1);
        m_controller->finishLaunch();
        QVERIFY(!m_view->isVisible());
        QTest::qWait(800);
        QVERIFY(!m_view->isVisible());
    }

    // An application Kadunce says is open is brought forward rather than
    // started; one no longer open is started.
    void bringsAnOpenApplicationForward()
    {
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.context = contextWith(QStringLiteral("alpha"), QStringLiteral("w1")); });
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_controller->contextAvailable());
        const int alpha = m_catalog->applicationRow(QStringLiteral("alpha.desktop"));
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 1);
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("activateApplicationWindow w1")));

        m_kadunce.set([](StandInKadunce &kadunce) {
            kadunce.activates = false;
            kadunce.context = contextWith(QStringLiteral("zulu"), QStringLiteral("w2"));
        });
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 0);

        // Kadunce answering late, busy bringing the window, still brought it.
        m_kadunce.set([](StandInKadunce &kadunce) {
            kadunce.activates = true;
            kadunce.activateDelay = 900;
            kadunce.context = contextWith(QStringLiteral("alpha"), QStringLiteral("w6"));
        });
        m_controller->close();
        m_controller->open();
        QTRY_VERIFY(m_controller->contextAvailable());
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 1);
        QTRY_VERIFY(m_kadunce.calls().contains(QStringLiteral("activateApplicationWindow w6")));
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.activateDelay = 0; kadunce.activates = true; kadunce.context.clear(); });
        QTest::qWait(600);
        m_controller->close();
    }

    // Open on another workspace only, an application that offers New window
    // opens one here, and its window there is left alone, whatever Kadunce
    // would answer; one that keeps one window is asked for as before.
    void opensANewWindowHere()
    {
        QFile::remove(newWindowMark());
        const int terminal = m_catalog->applicationRow(QStringLiteral("terminal.desktop"));
        const int alpha = m_catalog->applicationRow(QStringLiteral("alpha.desktop"));
        QVERIFY(terminal >= 0);
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.context = contextWith(QStringLiteral("terminal"), QStringLiteral("w3"), true); });
        m_kadunce.forget();
        m_controller->open();
        QTRY_VERIFY(m_controller->contextAvailable());
        QCOMPARE(m_controller->activateCatalogIfOpen(terminal), 1);
        QTRY_VERIFY(QFile::exists(newWindowMark()));
        QVERIFY(!m_kadunce.calls().contains(QStringLiteral("activateApplicationWindow w3")));
        m_controller->close();

        // Open here, it comes forward and nothing new opens.
        QFile::remove(newWindowMark());
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.context = contextWith(QStringLiteral("terminal"), QStringLiteral("w4")); });
        m_controller->open();
        QTRY_VERIFY(m_controller->contextAvailable());
        QCOMPARE(m_controller->activateCatalogIfOpen(terminal), 1);
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("activateApplicationWindow w4")));
        QTest::qWait(300);
        QVERIFY(!QFile::exists(newWindowMark()));
        m_controller->close();

        // One window only: Kadunce brings it, and where it says the window
        // did not come, the application is started.
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.context = contextWith(QStringLiteral("alpha"), QStringLiteral("w5"), true); });
        m_controller->open();
        QTRY_VERIFY(m_controller->contextAvailable());
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 1);
        QVERIFY(m_kadunce.calls().contains(QStringLiteral("activateApplicationWindow w5")));
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.activates = false; });
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 0);
        m_kadunce.set([](StandInKadunce &kadunce) { kadunce.activates = true; kadunce.context.clear(); });
        m_controller->close();
    }

    // With the pointer on one display and the asking window on the other, the
    // chooser opens on the window's, and stands where the window is there.
    void picksOnTheAskingDisplay()
    {
        QCOMPARE(QGuiApplication::screens().size(), 2);
        // An answer to an earlier open is let in first; it would stand for this one's.
        QTest::qWait(200);
        QScreen *first = QGuiApplication::screens().at(0);
        QScreen *second = QGuiApplication::screens().at(1);
        m_files = std::make_unique<FileBrowser>();
        m_controller->setFileBrowser(m_files.get());
        const auto putBack = qScopeGuard([&] {
            m_controller->cancelPick();
            m_controller->close();
            m_kadunce.set([&](StandInKadunce &kadunce) {
                kadunce.accepts = true;
                kadunce.output = first->name();
                kadunce.context.clear();
            });
        });
        const auto ask = [&](QScreen *window, QScreen *pointer) {
            const QPoint corner = window->geometry().topLeft();
            m_kadunce.set([&](StandInKadunce &kadunce) {
                kadunce.accepts = false;
                kadunce.output = pointer->name();
                kadunce.context = QStringLiteral(R"({"applications":[{"appId":"alpha","focused":true,"minimized":false,
                    "lastActivated":1,"corners":{"frame":"%1,%2 400x300"}}]})").arg(corner.x() + 40).arg(corner.y() + 30);
            });
            m_controller->pickFiles({{QStringLiteral("handle"), QStringLiteral("/one")},
                                     {QStringLiteral("kind"), QStringLiteral("open")},
                                     {QStringLiteral("appId"), QStringLiteral("alpha")}});
        };
        for (const auto &[window, pointer] : {std::pair(second, first), std::pair(first, second), std::pair(second, second)}) {
            ask(window, pointer);
            QTRY_VERIFY(m_view->isVisible());
            QVERIFY(!m_controller->guestMode());
            QCOMPARE(m_view->screen(), window);
            QCOMPARE(m_controller->pickParent(), QRectF(40, 30, 400, 300));
            m_controller->cancelPick();
            QVERIFY(!m_view->isVisible());
        }
        // Search itself still opens where the person is working.
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QCOMPARE(m_view->screen(), second);
        m_controller->close();
        m_kadunce.set([&](StandInKadunce &kadunce) { kadunce.output = first->name(); });
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QCOMPARE(m_view->screen(), first);
    }

    // With no Kadunce, the launcher floats, and what is open comes from
    // Plasma's window list, which brings the window forward.
    void withoutKadunceReadsPlasma()
    {
        QVERIFY(m_kwin->unregisterService(KWinName));
        QTest::qWait(100);
        m_windows.addWindow(QStringLiteral("alpha"), QStringLiteral("Alpha"), QStringLiteral("{uuid-1}"));
        m_windows.addWindow(QStringLiteral("beta"), QStringLiteral("Beta question"), QStringLiteral("{uuid-2}"), true);
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        QVERIFY(!m_controller->guestMode());
        QTRY_VERIFY(m_controller->contextAvailable());
        const int alpha = m_catalog->applicationRow(QStringLiteral("alpha.desktop"));
        QCOMPARE(m_controller->activateCatalogIfOpen(alpha), 1);
        QCOMPARE(m_windows.activated, QStringList{QStringLiteral("{uuid-1}")});
        m_windows.clear();
        QTRY_COMPARE(m_controller->activateCatalogIfOpen(alpha), 0);
        m_controller->close();
    }

    // Asked to leave for other settings, a hidden launcher with nothing
    // keeping it leaves; shown, or for its own settings, it stays.
    void leavesOnlyForOtherSettings()
    {
        m_controller->setStartedWith({QStringLiteral("--no-recent")});
        QVERIFY(!m_controller->leaveFor({QStringLiteral("--no-recent")}));
        m_controller->open();
        QVERIFY(!m_controller->leaveFor({}));
        m_controller->close();
        QVERIFY(m_controller->leaveFor({}));
    }

    // Asked to open while hidden after its program was replaced, the
    // launcher starts the new program with its settings and the request and
    // leaves; shown, it keeps the request. Asked to leave for its own
    // settings, it leaves as well.
    void handsOverOnceReplaced()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString program = dir.filePath(QStringLiteral("tettegouche"));
        const QString heard = dir.filePath(QStringLiteral("heard"));
        QFile script(program);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\necho \"$@\" > \"$(dirname \"$0\")/heard\"\n");
        script.close();
        QVERIFY(script.setPermissions(script.permissions() | QFileDevice::ExeOwner));
        m_controller->setProgram(program);
        m_controller->setStartedWith({QStringLiteral("--no-recent")});

        // Not replaced, the request stays here.
        m_controller->openDrawer(QStringLiteral("apps"));
        QTRY_VERIFY(m_view->isVisible());
        m_controller->close();
        QVERIFY(!m_controller->leaveFor({QStringLiteral("--no-recent")}));

        QVERIFY(script.open(QIODevice::ReadOnly));
        QVERIFY(script.setFileTime(QDateTime::currentDateTime().addSecs(60), QFileDevice::FileModificationTime));
        script.close();

        // Shown, it keeps the request.
        m_controller->open();
        QTRY_VERIFY(m_view->isVisible());
        m_controller->openDrawer(QStringLiteral("apps"));
        QVERIFY(m_view->isVisible());
        QVERIFY(!QFile::exists(heard));
        // Hidden, the new program takes it.
        m_controller->close();
        m_controller->openDrawer(QStringLiteral("files"));
        QVERIFY(!m_view->isVisible());
        const auto told = [&heard] {
            QFile file(heard);
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
        };
        QTRY_COMPARE(told(), QStringLiteral("--no-recent --drawer files"));
        QVERIFY(QFile::remove(heard));
        m_controller->openFilesWindow();
        QTRY_COMPARE(told(), QStringLiteral("--no-recent --folder"));
        QVERIFY(QFile::remove(heard));
        m_controller->openWindow(QStringLiteral("apps"));
        QTRY_COMPARE(told(), QStringLiteral("--no-recent --drawer apps --window"));
        QVERIFY(m_controller->leaveFor({QStringLiteral("--no-recent")}));

        m_controller->setProgram(QCoreApplication::applicationFilePath());
    }

    // Only the panel's own program can make Search listen, and Search going
    // out of sight ends it.
    void listensOnlyForThePanel()
    {
        QTemporaryDir folder;
        const QString script = folder.filePath(QStringLiteral("voice.sh"));
        QFile file(script);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("while read order; do case $order in listen) echo 'level 0.4';; stop) echo 'final hello';; esac; done\n");
        file.close();
        VoiceClient voice;
        voice.setProgram(QStringLiteral("/bin/sh"), {script});
        QVERIFY(voice.available());
        QSignalSpy said(&voice, &VoiceClient::said);
        m_controller->setVoice(&voice);
        auto session = QDBusConnection::sessionBus();
        QVERIFY(session.registerObject(QStringLiteral("/Launcher"), m_controller.get(),
                                       QDBusConnection::ExportScriptableSlots));
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("another-program"));
        const auto ask = [&session](QDBusConnection &from, const QString &what, const QVariantList &arguments) {
            auto call = QDBusMessage::createMethodCall(session.baseService(), QStringLiteral("/Launcher"),
                QStringLiteral("io.github.carlsonjm.Tettegouche"), what);
            call.setArguments(arguments);
            QDBusPendingCallWatcher watcher(from.asyncCall(call));
            QSignalSpy done(&watcher, &QDBusPendingCallWatcher::finished);
            if (!done.count()) done.wait();
            return watcher.reply();
        };
        const QVariantList words{QStringLiteral("ferries"), QString(), false, false};
        const QString saidIt = QStringLiteral("said"), place = QStringLiteral("pearlAt"),
                      open = QStringLiteral("applicationOpen"), bring = QStringLiteral("bringApplication");
        const auto at = [this](int size) { return QVariantList{m_view->screen()->name(), 10, 10, size, size}; };
        QSignalSpy asked(m_controller.get(), &LauncherController::saidRequested);
        const auto refused = QDBusMessage::ErrorMessage, answered = QDBusMessage::ReplyMessage;
        // Nobody but the panel is answered, not even what is open.
        QCOMPARE(ask(other, saidIt, words).type(), refused);
        QCOMPARE(ask(other, place, at(40)).type(), refused);
        QCOMPARE(ask(other, open, {QStringLiteral("none.desktop")}).type(), refused);
        QCOMPARE(ask(other, bring, {QStringLiteral("none.desktop")}).type(), refused);
        QVERIFY(!m_view->isVisible());
        QVERIFY(m_controller->panelPearl().isNull());

        auto panel = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("stand-in-panel"));
        QVERIFY(panel.registerService(QStringLiteral("org.kde.plasmashell")));
        const QDBusMessage none = ask(panel, open, {QStringLiteral("none.desktop")});
        QCOMPARE(none.type(), answered);
        QCOMPARE(none.arguments().constFirst().toBool(), false);
        QCOMPARE(ask(panel, bring, {QStringLiteral("none.desktop")}).arguments().constFirst().toInt(), 0);
        QVERIFY(!m_view->isVisible());
        // What was said opens Search with the words, and no microphone here.
        QCOMPARE(ask(panel, saidIt, words).type(), answered);
        QTRY_COMPARE(asked.count(), 1);
        QVERIFY(m_view->isVisible());
        QCOMPARE(asked.first().first().toMap().value(QStringLiteral("typed")).toString(), QStringLiteral("ferries"));
        QVERIFY(!voice.listening());
        QCOMPARE(ask(panel, place, at(400)).type(), answered);
        QVERIFY(m_controller->panelPearl().isNull());
        ask(panel, place, at(40));
        QCOMPARE(m_controller->panelPearl(), QRect(10, 10, 40, 40));

        // Closed, Search never listens.
        voice.begin(true);
        QTRY_VERIFY(voice.hearing());
        m_controller->close();
        QVERIFY(!voice.listening());
        QCOMPARE(said.count(), 0);
        QVERIFY(m_controller->panelPearl().isNull());

        m_controller->setVoice(nullptr);
        session.unregisterObject(QStringLiteral("/Launcher"));
        QDBusConnection::disconnectFromBus(QStringLiteral("another-program"));
        QDBusConnection::disconnectFromBus(QStringLiteral("stand-in-panel"));
    }

    void cleanupTestCase()
    {
        m_controller.reset();
        m_kwin->unregisterObject(QStringLiteral("/Kadunce"));
        m_kwinThread.quit();
        m_kwinThread.wait();
    }

private:
    StandInKadunce m_kadunce;
    QThread m_kwinThread;
    std::unique_ptr<QDBusConnection> m_kwin;
    StandInWindows m_windows;
    KRunner::RunnerManager m_runners;
    OmniResults m_results;
    std::unique_ptr<QQuickView> m_view;
    std::unique_ptr<ApplicationCatalog> m_catalog;
    std::unique_ptr<OpenWindows> m_openWindows;
    std::unique_ptr<FileBrowser> m_files;
    std::unique_ptr<LauncherController> m_controller;
};

int main(int argc, char **argv)
{
    QTemporaryDir home;
    if (!home.isValid()) return 1;
    qputenv("HOME", home.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", (home.path() + QStringLiteral("/config")).toUtf8());
    qputenv("XDG_DATA_HOME", (home.path() + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_DATA_DIRS", (home.path() + QStringLiteral("/system")).toUtf8());
    qputenv("XDG_CACHE_HOME", (home.path() + QStringLiteral("/cache")).toUtf8());
    // Two displays side by side, as a tablet with a monitor.
    QFile displays(home.path() + QStringLiteral("/displays.json"));
    if (!displays.open(QIODevice::WriteOnly)) return 1;
    displays.write(R"({"screens":[{"name":"one","x":0,"y":0,"width":1280,"height":800,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1},
                                  {"name":"two","x":1280,"y":0,"width":1600,"height":1000,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]})");
    displays.close();
    qputenv("QT_QPA_PLATFORM", (QStringLiteral("offscreen:configfile=") + displays.fileName()).toUtf8());
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("tettegouche-test"));
    app.setApplicationName(QStringLiteral("launcher-controller-test"));
    LauncherControllerTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "LauncherControllerTest.moc"
