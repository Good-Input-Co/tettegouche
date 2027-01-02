/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "KadunceClient.h"
#include "TerminalJobs.h"
#include "TerminalProvider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

// Kadunce's half: the windows it holds, and what it was asked, in order.
class FakeHeld : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce.Held")
public:
    QStringList asked;
    QList<QJsonObject> held;
    QJsonObject *find(const QString &id) {
        for (QJsonObject &each : held) if (each.value(QLatin1String("id")).toString() == id) return &each;
        return nullptr;
    }
    void tell(const QJsonObject &window) { Q_EMIT changed(QString::fromUtf8(QJsonDocument(window).toJson(QJsonDocument::Compact))); }
    void set(const QString &id, const QString &key, const QJsonValue &value) {
        if (auto *window = find(id)) { window->insert(key, value); tell(*window); }
    }
    void leave(const QString &id) {
        held.removeIf([&id](const QJsonObject &each) { return each.value(QLatin1String("id")).toString() == id; });
        Q_EMIT gone(id);
    }
    void say(bool here) { Q_EMIT available(here); }
public Q_SLOTS:
    bool hold(const QString &id, double, double, double, double) {
        asked << QStringLiteral("hold"); held.append({{QStringLiteral("id"), id}, {QStringLiteral("open"), false}}); return true;
    }
    void show(const QString &id) { asked << QStringLiteral("show"); set(id, QStringLiteral("folded"), false); }
    void place(const QString &, double, double, double, double) { asked << QStringLiteral("place"); }
    void origin(const QString &, double, double) { asked << QStringLiteral("origin"); }
    void fold(const QString &id) { asked << QStringLiteral("fold"); set(id, QStringLiteral("folded"), true); }
    void follow(const QString &id, bool along) { asked << (along ? QStringLiteral("along") : QStringLiteral("stay")); set(id, QStringLiteral("along"), along); }
    void close(const QString &id) { asked << QStringLiteral("close"); leave(id); }
    void release(const QString &id) { asked << QStringLiteral("release"); leave(id); }
    QString windows() {
        QJsonArray all; for (const QJsonObject &each : std::as_const(held)) all.append(each);
        return QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact));
    }
Q_SIGNALS:
    void available(bool here);
    void changed(const QString &window);
    void gone(const QString &id);
};

class TerminalProviderTest : public QObject {
    Q_OBJECT
    FakeHeld kadunce;
    QStringList started;
    bool installed = true;
    const QVariantMap place{{QStringLiteral("x"), 600}, {QStringLiteral("y"), 200}, {QStringLiteral("width"), 660}, {QStringLiteral("height"), 460}};
    QVariantMap session(const TerminalProvider &provider, int index = 0) { return row(provider).value(QStringLiteral("sessions")).toList().value(index).toMap(); }
    QString front(const TerminalProvider &provider) { return session(provider).value(QStringLiteral("id")).toString(); }
    QVariantMap row(const TerminalProvider &provider) { return provider.activities().value(0).toMap(); }
    QString state(const TerminalProvider &provider) { return row(provider).value(QStringLiteral("state")).toString(); }
    qsizetype count(const TerminalProvider &provider) { return row(provider).value(QStringLiteral("sessions")).toList().size(); }
    void opens(const QString &id) {
        kadunce.set(id, QStringLiteral("here"), true);
        kadunce.set(id, QStringLiteral("title"), QStringLiteral("~"));
        kadunce.set(id, QStringLiteral("open"), true);
    }
    bool start(const QString &id) { if (installed) started << id; return installed; }
private Q_SLOTS:
    void initTestCase() {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService(Kadunce::service()));
        QVERIFY(bus.registerObject(Kadunce::HeldPath, &kadunce, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
    }
    void init() { kadunce.asked.clear(); kadunce.held.clear(); started.clear(); installed = true; }

    void minimizesAndComesBackAsTheSameOne() {
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        provider.invoke(QStringLiteral("new"), place);
        QTRY_COMPARE(kadunce.asked, QStringList({QStringLiteral("hold"), QStringLiteral("show")}));
        QCOMPARE(started.size(), 1);
        opens(started.first());
        QTRY_COMPARE(state(provider), QStringLiteral("open"));
        provider.invoke(QStringLiteral("minimize"));
        QCOMPARE(state(provider), QStringLiteral("away"));
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("fold"));
        provider.invoke(QStringLiteral("show"), started.first());
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("show"));
        QCOMPARE(state(provider), QStringLiteral("open"));
        QCOMPARE(started.size(), 1);
        // Its island on the other side of the dock, it opens over there.
        provider.invoke(QStringLiteral("minimize"));
        QVariantMap there = place;
        there.insert(QStringLiteral("x"), 8);
        there.insert(QStringLiteral("id"), started.first());
        provider.invoke(QStringLiteral("show"), there);
        QTRY_COMPARE(kadunce.asked.mid(kadunce.asked.size() - 2), QStringList({QStringLiteral("place"), QStringLiteral("show")}));
        // Left on another workspace, its island says which.
        kadunce.set(started.first(), QStringLiteral("workspace"), QStringLiteral("Desktop 1"));
        kadunce.set(started.first(), QStringLiteral("here"), false);
        QTRY_COMPARE(state(provider), QStringLiteral("away"));
        QTRY_COMPARE(session(provider).value(QStringLiteral("workspace")).toString(), QStringLiteral("Desktop 1"));
        provider.invoke(QStringLiteral("show"), started.first());
        QCOMPARE(state(provider), QStringLiteral("open"));
        QCOMPARE(session(provider).value(QStringLiteral("workspace")).toString(), QString());
    }

    // Each press of the corner opens another, and the one in sight goes away.
    void everyNewOneSendsTheLastAway() {
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        provider.invoke(QStringLiteral("along"), true);
        provider.invoke(QStringLiteral("new"), place);
        opens(started.at(0));
        provider.invoke(QStringLiteral("new"), place);
        opens(started.at(1));
        QTRY_COMPARE(kadunce.asked, QStringList({QStringLiteral("hold"), QStringLiteral("along"), QStringLiteral("show"),
            QStringLiteral("hold"), QStringLiteral("along"), QStringLiteral("fold"), QStringLiteral("show")}));
        QCOMPARE(count(provider), 2);
        QCOMPARE(front(provider), started.at(1));
        QVERIFY(session(provider, 1).value(QStringLiteral("away")).toBool());
        // They change places.
        provider.invoke(QStringLiteral("show"), started.at(0));
        QCOMPARE(front(provider), started.at(0));
        QTRY_VERIFY(session(provider, 1).value(QStringLiteral("away")).toBool());
        // One that ends leaves the other where it is.
        provider.invoke(QStringLiteral("end"));
        QTRY_COMPARE(count(provider), 1);
        QCOMPARE(front(provider), started.at(1));
        QCOMPARE(state(provider), QStringLiteral("away"));
        provider.invoke(QStringLiteral("end"), started.at(1));
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        QVERIFY(row(provider).value(QStringLiteral("along")).toBool());
    }

    // A panel that starts again finds the terminals it left.
    void findsWhatIsHeldAndGoesWithKadunce() {
        kadunce.held = {{{QStringLiteral("id"), QStringLiteral("terminal-a")}, {QStringLiteral("open"), true}, {QStringLiteral("here"), true}, {QStringLiteral("folded"), true}},
                        {{QStringLiteral("id"), QStringLiteral("other-b")}, {QStringLiteral("open"), true}}};
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("away"));
        QCOMPARE(count(provider), 1);
        kadunce.say(false);
        QTRY_VERIFY(provider.activities().isEmpty());
        kadunce.held.clear();
        kadunce.say(true);
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
    }

    void saysWhenThereIsNoTerminal() {
        installed = false;
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        provider.invoke(QStringLiteral("new"), place);
        QVERIFY(row(provider).value(QStringLiteral("missing")).toBool());
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("release"));
        provider.invoke(QStringLiteral("dismiss"));
        QVERIFY(!row(provider).value(QStringLiteral("missing")).toBool());
    }

    // A terminal that fails leaves word of it; one that is ended doesn't.
    void saysWhenOneFailed() {
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        provider.invoke(QStringLiteral("new"), place);
        opens(started.at(0));
        QTRY_COMPARE(state(provider), QStringLiteral("open"));
        kadunce.leave(started.at(0));
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        QTest::qWait(500);
        QVERIFY(!row(provider).value(QStringLiteral("stopped")).toBool());
        provider.invoke(QStringLiteral("new"), place);
        opens(started.at(1));
        QTRY_COMPARE(state(provider), QStringLiteral("open"));
        QFile word(TerminalProvider::failure(started.at(1)));
        QVERIFY(word.open(QIODevice::WriteOnly));
        word.close();
        kadunce.leave(started.at(1));
        QTRY_VERIFY(row(provider).value(QStringLiteral("stopped")).toBool());
        QVERIFY(!word.exists());
        QCOMPARE(row(provider).value(QStringLiteral("place")).toMap(), place);
        provider.invoke(QStringLiteral("dismiss"));
        QVERIFY(!row(provider).value(QStringLiteral("stopped")).toBool());
    }

    // Where the last one goes as another takes its place, and where that one
    // comes from.
    void comesFromAndGoesIntoItsIsland() {
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        QVariantMap asked = place;
        for (const char *each : {"fromX", "fromY", "toX", "toY"}) asked.insert(QString::fromLatin1(each), 100);
        provider.invoke(QStringLiteral("new"), asked);
        opens(started.at(0));
        kadunce.asked.clear();
        provider.invoke(QStringLiteral("new"), asked);
        QTRY_COMPARE(kadunce.asked, QStringList({QStringLiteral("hold"), QStringLiteral("origin"),
            QStringLiteral("origin"), QStringLiteral("fold"), QStringLiteral("show")}));
    }

    // A waiting shell is its terminal's foreground job; a command in it takes
    // that place. Another terminal's command isn't this one's.
    void readsWhatRuns() {
        QTemporaryDir proc;
        const auto process = [&proc](int id, const QByteArray &rest, const QByteArray &command) {
            const QString folder = proc.filePath(QString::number(id));
            QDir().mkpath(folder);
            QFile stat(folder + QStringLiteral("/stat")), line(folder + QStringLiteral("/cmdline"));
            QVERIFY(stat.open(QIODevice::WriteOnly) && line.open(QIODevice::WriteOnly));
            stat.write(QByteArray::number(id) + " (odd) name) S " + rest + " 0 0 0\n"); line.write(command);
        };
        const auto runs = [&proc](qint64 terminal) { return TerminalJobs::standing(terminal, TerminalJobs::processes(proc.path()), proc.path()).runs; };
        process(100, "1 100 100 0 -1", "ghostty");
        process(101, "100 101 101 34816 101", "bash");
        QVERIFY(QFile::link(QStringLiteral("/srv/cabin-site"), proc.filePath(QStringLiteral("101/cwd"))));
        QCOMPARE(TerminalJobs::standing(100, TerminalJobs::processes(proc.path()), proc.path()).folder, QStringLiteral("cabin-site"));
        QCOMPARE(runs(100), QString());
        process(101, "100 101 101 34816 102", "bash");
        process(102, QByteArray("101 102 101 34816 102"), QByteArray("/usr/bin/sleep\0" "600\0", 19));
        QCOMPARE(runs(100), QStringLiteral("sleep 600"));
        QCOMPARE(runs(200), QString());
    }
};

QTEST_GUILESS_MAIN(TerminalProviderTest)
#include "TerminalProviderTest.moc"
