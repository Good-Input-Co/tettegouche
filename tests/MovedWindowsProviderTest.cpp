/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "KadunceClient.h"
#include "MovedWindowsProvider.h"

#include <QDBusMetaType>
#include <QSignalSpy>
#include <QTest>

// Kadunce's half: what a layout brought over, and putting it back.
class FakeKadunce : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce")
public:
    QVariantMap moved;
    QStringList back;
    int asked = 0;
    void moves(const QString &token, const QStringList &names) {
        moved = names.isEmpty() ? QVariantMap()
            : QVariantMap{{QStringLiteral("token"), token}, {QStringLiteral("count"), int(names.size())}, {QStringLiteral("names"), names}};
        Q_EMIT layoutBroughtOverChanged();
    }
public Q_SLOTS:
    QVariantMap layoutBroughtOver() { ++asked; return moved; }
    int putBackBroughtOver(const QString &token) {
        back.append(token);
        const int count = moved.value(QStringLiteral("count")).toInt();
        moves({}, {});
        return count;
    }
Q_SIGNALS:
    void layoutBroughtOverChanged();
};

class MovedWindowsProviderTest : public QObject {
    Q_OBJECT
    FakeKadunce kadunce;
    QVariantMap row(const MovedWindowsProvider &provider) { return provider.activities().value(0).toMap(); }
private Q_SLOTS:
    void initTestCase() {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService(Kadunce::service()));
        QVERIFY(bus.registerObject(Kadunce::path(), &kadunce, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
    }
    void init() { kadunce.moved = {}; kadunce.back.clear(); kadunce.asked = 0; }

    // Asked once at the start, then only as Kadunce says something came over,
    // and Put back names what it said.
    void saysWhatMovedAndPutsItBack() {
        MovedWindowsProvider provider(QDBusConnection::sessionBus());
        QTest::qWait(100);
        QCOMPARE(kadunce.asked, 1);
        QVERIFY(provider.activities().isEmpty());
        provider.layoutOpened(QStringLiteral("Work"));
        kadunce.moves(QStringLiteral("t1"), {QStringLiteral("Claude"), QStringLiteral("Mail"), QStringLiteral("Spotify")});
        QTRY_COMPARE(provider.activities().size(), 1);
        QCOMPARE(row(provider).value(QStringLiteral("id")).toString(), QStringLiteral("moved:t1"));
        QCOMPARE(row(provider).value(QStringLiteral("count")).toInt(), 3);
        QCOMPARE(row(provider).value(QStringLiteral("name")).toString(), QString());
        QCOMPARE(row(provider).value(QStringLiteral("layout")).toString(), QStringLiteral("Work"));
        const int generation = row(provider).value(QStringLiteral("generation")).toInt();
        // One moved on by hand leaves the rest, and one left is named.
        kadunce.moves(QStringLiteral("t1"), {QStringLiteral("Claude")});
        QTRY_COMPARE(row(provider).value(QStringLiteral("name")).toString(), QStringLiteral("Claude"));
        QCOMPARE(row(provider).value(QStringLiteral("layout")).toString(), QStringLiteral("Work"));
        provider.invoke(QStringLiteral("moved:t0"), generation, QStringLiteral("back"));
        provider.invoke(QStringLiteral("moved:t1"), generation + 1, QStringLiteral("back"));
        provider.invoke(QStringLiteral("moved:t1"), generation, QStringLiteral("open"));
        QTest::qWait(100);
        QVERIFY(kadunce.back.isEmpty());
        provider.invoke(QStringLiteral("moved:t1"), generation, QStringLiteral("back"));
        QTRY_COMPARE(kadunce.back, QStringList{QStringLiteral("t1")});
        QTRY_VERIFY(provider.activities().isEmpty());
    }

    // Kadunce heard first: the island waits a moment for the layout's name,
    // and does without it if none comes.
    void theLayoutsNameMayComeLater() {
        MovedWindowsProvider provider(QDBusConnection::sessionBus());
        QSignalSpy changed(&provider, &MovedWindowsProvider::changed);
        QTRY_COMPARE(kadunce.asked, 1);
        kadunce.moves(QStringLiteral("t2"), {QStringLiteral("Claude"), QStringLiteral("Mail")});
        QTRY_COMPARE(kadunce.asked, 2);
        QTest::qWait(50);
        QVERIFY(provider.activities().isEmpty());
        provider.layoutOpened(QStringLiteral("Work"));
        QCOMPARE(row(provider).value(QStringLiteral("layout")).toString(), QStringLiteral("Work"));
        QCOMPARE(changed.count(), 1);

        MovedWindowsProvider unnamed(QDBusConnection::sessionBus());
        kadunce.moves(QStringLiteral("t3"), {QStringLiteral("Claude"), QStringLiteral("Mail")});
        QTRY_COMPARE(unnamed.activities().size(), 1);
        QCOMPARE(row(unnamed).value(QStringLiteral("layout")).toString(), QString());
    }

    // The next layout's windows take the place of the last one's, and carry
    // that layout's name and not the last one's.
    void aSecondLayoutTakesItsPlace() {
        MovedWindowsProvider provider(QDBusConnection::sessionBus());
        provider.layoutOpened(QStringLiteral("Work"));
        kadunce.moves(QStringLiteral("t4"), {QStringLiteral("Claude"), QStringLiteral("Mail")});
        QTRY_COMPARE(provider.activities().size(), 1);
        const int generation = row(provider).value(QStringLiteral("generation")).toInt();
        kadunce.moves({}, {});
        QTRY_VERIFY(provider.activities().isEmpty());
        provider.layoutOpened(QStringLiteral("Music"));
        kadunce.moves(QStringLiteral("t5"), {QStringLiteral("Spotify")});
        QTRY_COMPARE(row(provider).value(QStringLiteral("layout")).toString(), QStringLiteral("Music"));
        QVERIFY(row(provider).value(QStringLiteral("generation")).toInt() > generation);
    }

    // A desktop that starts again within the minute still says it, and with
    // Kadunce gone, Put back takes it down.
    void startsLateAndEndsWithKadunce() {
        kadunce.moves(QStringLiteral("t6"), {QStringLiteral("Claude")});
        MovedWindowsProvider provider(QDBusConnection::sessionBus());
        QTRY_COMPARE(provider.activities().size(), 1);
        auto bus = QDBusConnection::sessionBus();
        bus.unregisterObject(Kadunce::path());
        provider.invoke(QStringLiteral("moved:t6"), row(provider).value(QStringLiteral("generation")).toInt(), QStringLiteral("back"));
        QTRY_VERIFY(provider.activities().isEmpty());
        QVERIFY(bus.registerObject(Kadunce::path(), &kadunce, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
    }
};

QTEST_GUILESS_MAIN(MovedWindowsProviderTest)
#include "MovedWindowsProviderTest.moc"
