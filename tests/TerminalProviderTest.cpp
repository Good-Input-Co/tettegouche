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

    void opensFoldsAndComesBackAsTheSameOne() {
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        provider.invoke(QStringLiteral("toggle"), place);
        QTRY_COMPARE(kadunce.asked, QStringList({QStringLiteral("hold"), QStringLiteral("show")}));
        QCOMPARE(started.size(), 1);
        opens(started.first());
        QTRY_COMPARE(state(provider), QStringLiteral("open"));
        provider.invoke(QStringLiteral("toggle"), place);
        QCOMPARE(state(provider), QStringLiteral("folded"));
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("fold"));
        provider.invoke(QStringLiteral("toggle"), place);
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("show"));
        QCOMPARE(state(provider), QStringLiteral("open"));
        QCOMPARE(started.size(), 1);
        // Left on another workspace, a press brings it here.
        kadunce.set(started.first(), QStringLiteral("here"), false);
        QTRY_COMPARE(state(provider), QStringLiteral("folded"));
        provider.invoke(QStringLiteral("toggle"), place);
        QCOMPARE(state(provider), QStringLiteral("open"));
    }

    void severalTakeTurnsAndAnEndBringsTheNext() {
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
        QCOMPARE(row(provider).value(QStringLiteral("current")).toString(), started.at(1));
        provider.invoke(QStringLiteral("end"));
        QTRY_COMPARE(count(provider), 1);
        QCOMPARE(row(provider).value(QStringLiteral("current")).toString(), started.at(0));
        QCOMPARE(state(provider), QStringLiteral("open"));
        provider.invoke(QStringLiteral("end"));
        QTRY_COMPARE(state(provider), QStringLiteral("none"));
        QVERIFY(row(provider).value(QStringLiteral("along")).toBool());
    }

    // A panel that starts again finds the terminals it left.
    void findsWhatIsHeldAndGoesWithKadunce() {
        kadunce.held = {{{QStringLiteral("id"), QStringLiteral("terminal-a")}, {QStringLiteral("open"), true}, {QStringLiteral("here"), true}, {QStringLiteral("folded"), true}},
                        {{QStringLiteral("id"), QStringLiteral("other-b")}, {QStringLiteral("open"), true}}};
        TerminalProvider provider(QDBusConnection::sessionBus(), nullptr, [this](const QString &id) { return start(id); });
        QTRY_COMPARE(state(provider), QStringLiteral("folded"));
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
        provider.invoke(QStringLiteral("toggle"), place);
        QVERIFY(row(provider).value(QStringLiteral("missing")).toBool());
        QTRY_COMPARE(kadunce.asked.last(), QStringLiteral("release"));
        provider.invoke(QStringLiteral("toggle"), place);
        QVERIFY(!row(provider).value(QStringLiteral("missing")).toBool());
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
        process(100, "1 100 100 0 -1", "ghostty");
        process(101, "100 101 101 34816 101", "bash");
        QCOMPARE(TerminalJobs::running(100, proc.path()), QString());
        process(101, "100 101 101 34816 102", "bash");
        process(102, QByteArray("101 102 101 34816 102"), QByteArray("/usr/bin/sleep\0" "600\0", 19));
        QCOMPARE(TerminalJobs::running(100, proc.path()), QStringLiteral("sleep 600"));
        QCOMPARE(TerminalJobs::running(200, proc.path()), QString());
    }
};

QTEST_GUILESS_MAIN(TerminalProviderTest)
#include "TerminalProviderTest.moc"
