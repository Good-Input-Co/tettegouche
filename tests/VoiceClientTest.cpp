#include "QuickActions.h"
#include "VoiceClient.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// A stand-in for shuffle-voice: it writes down every order it is given, and
// says what the test asks it to.
static const char StandIn[] = R"sh(#!/bin/sh
orders="$1/orders"
echo began >> "$orders"
echo ready
while read -r word; do
  case "$word" in "name "*|"before "*) echo "$word" >> "$1/names"; continue;; esac
  echo "$word" >> "$orders"
  case "$word" in
  start|listen) if [ -e "$1/no-mic" ]; then echo "problem mic"; elif [ -e "$1/no-model" ]; then echo "problem model"; else
           [ -e "$1/deaf" ] || { echo "level 0.50"; echo "words Remind me"; }
           [ $word = listen ] && [ -e "$1/ends" ] && { echo ended; echo "final $(cat "$1/says")"; }; fi;;
  stop) [ -e "$1/dies" ] && exit 1; [ -e "$1/near" ] && cat "$1/near"; [ -e "$1/stuck" ] || echo "final $(cat "$1/says")";;
  esac
done
echo left >> "$orders"
)sh";

class VoiceClientTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_folder;
    void put(const QString &name, const QByteArray &text = {})
    {
        QFile file(m_folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    QStringList orders() const
    {
        QFile file(m_folder.filePath(QStringLiteral("orders")));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)
                                              : QStringList();
    }
    void given(VoiceClient &voice, int unusedMs = 0, int lateMs = 0, int deafMs = 0)
    {
        voice.setProgram(m_folder.filePath(QStringLiteral("voice")), {m_folder.path()}, unusedMs, lateMs, deafMs);
        voice.setNames([] {
            return QList<VoiceNames::Name>{{QStringLiteral("Krita"), QStringLiteral("krita.desktop")}, {QStringLiteral("Notes"), QStringLiteral("notes.desktop")},
                                           {QStringLiteral("Music"), {}}, {QStringLiteral("Firefox"), QStringLiteral("firefox.desktop")},
                                           {QStringLiteral("Visual Studio Code"), QStringLiteral("code.desktop")}, {QStringLiteral("Output"), QStringLiteral("output.desktop"), true}, {QStringLiteral("Wi-Fi"), QStringLiteral("kcm_wifi")}};
        });
        QVERIFY(voice.available());
    }
private Q_SLOTS:
    void init()
    {
        for (const char *name : {"orders", "no-mic", "no-model", "dies", "stuck", "deaf", "ends", "near", "names"}) QFile::remove(m_folder.filePath(QLatin1String(name)));
        put(QStringLiteral("voice"), StandIn);
        put(QStringLiteral("tokens.txt"), "");
        QVERIFY(QFile::setPermissions(m_folder.filePath(QStringLiteral("voice")), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        put(QStringLiteral("says"), "Remind me to call Megan at 3.\n");
    }
    void withoutThePackage()
    {
        VoiceClient voice;
        voice.setProgram(QStringLiteral("/nowhere"), {QStringLiteral("/nowhere")});
        QVERIFY(!voice.available());
        voice.begin();
        QVERIFY(!voice.listening());
    }
    void readyIsNotListening()
    {
        VoiceClient voice;
        given(voice);
        voice.prepare();
        QTRY_COMPARE(orders(), QStringList{QStringLiteral("began")});
        QTest::qWait(100);
        QCOMPARE(orders().size(), 1);
        QVERIFY(!voice.listening());
    }
    void heldAndLetGo()
    {
        VoiceClient voice;
        given(voice);
        QSignalSpy said(&voice, &VoiceClient::said);
        voice.begin();
        QVERIFY(voice.listening());
        QTRY_VERIFY(voice.hearing());
        QTRY_COMPARE(voice.words(), QStringLiteral("Remind me"));
        QCOMPARE(voice.level(), 0.5);
        QVERIFY(said.isEmpty());
        voice.end();
        QVERIFY(!voice.listening());
        QVERIFY(voice.finishing());
        QCOMPARE(voice.level(), 0.0);
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(said.at(0).at(0).toString(), QStringLiteral("Remind me to call Megan at 3."));
        QVERIFY(!voice.finishing());
        QVERIFY(voice.words().isEmpty());
        QCOMPARE(orders(), (QStringList{QStringLiteral("began"), QStringLiteral("start"), QStringLiteral("stop")}));
    }
    void endsByItself()
    {
        VoiceClient voice;
        given(voice, 0, 0, 200);
        QSignalSpy said(&voice, &VoiceClient::said);
        QSignalSpy problem(&voice, &VoiceClient::problem);
        QSignalSpy state(&voice, &VoiceClient::stateChanged);
        bool finishing = false;
        connect(&voice, &VoiceClient::stateChanged, &voice, [&] { finishing = finishing || voice.finishing(); });
        put(QStringLiteral("ends"));
        voice.begin(true);
        QTRY_COMPARE(said.size(), 1);
        QVERIFY(finishing);
        QVERIFY(!voice.finishing() && !voice.listening());
        QCOMPARE(orders(), (QStringList{QStringLiteral("began"), QStringLiteral("listen")}));
        // Once it hears, it has the time it needs; hearing nothing at all, as
        // from a program that doesn't know the word, it is sent off.
        QFile::remove(m_folder.filePath(QStringLiteral("ends")));
        voice.begin(true);
        QTRY_VERIFY(voice.hearing());
        QTest::qWait(300);
        QVERIFY(voice.listening());
        voice.end();
        QTRY_COMPARE(said.size(), 2);
        QVERIFY(problem.isEmpty());
        put(QStringLiteral("deaf"));
        voice.begin(true);
        QTRY_COMPARE(problem.size(), 1);
        QVERIFY(!voice.listening());
    }
    void droppedIsForgotten()
    {
        VoiceClient voice;
        given(voice);
        QSignalSpy said(&voice, &VoiceClient::said);
        voice.begin();
        QTRY_COMPARE(voice.words(), QStringLiteral("Remind me"));
        voice.drop();
        QVERIFY(voice.words().isEmpty());
        QTRY_COMPARE(orders().value(orders().size() - 1), QStringLiteral("drop"));
        // Dropped after letting go, before the last words came.
        voice.begin();
        QTRY_VERIFY(voice.hearing());
        voice.end();
        voice.drop();
        QTest::qWait(200);
        QVERIFY(said.isEmpty());
        QVERIFY(voice.words().isEmpty());
        // And it can be asked again at once.
        voice.begin();
        QTRY_VERIFY(voice.hearing());
        voice.end();
        QTRY_COMPARE(said.size(), 1);
    }
    void saysWhatIsWrong()
    {
        VoiceClient voice;
        given(voice, 0, 200);
        QSignalSpy problem(&voice, &VoiceClient::problem);
        put(QStringLiteral("no-mic"));
        voice.begin();
        QTRY_COMPARE(problem.size(), 1);
        QCOMPARE(problem.at(0).at(0).toString(), QStringLiteral("mic"));
        QVERIFY(!voice.listening());
        QFile::remove(m_folder.filePath(QStringLiteral("no-mic")));
        for (const char *way : {"dies", "stuck"}) {
            put(QLatin1String(way));
            voice.begin();
            QTRY_VERIFY(voice.hearing());
            voice.end();
            problem.clear();
            QTRY_COMPARE(problem.size(), 1);
            QCOMPARE(problem.at(0).at(0).toString(), QStringLiteral("voice"));
            QVERIFY(!voice.finishing());
            QFile::remove(m_folder.filePath(QLatin1String(way)));
        }
    }
    // Search says it stopped, so the program that has the microphone goes.
    void sendsOffAProgramWithAProblem()
    {
        for (const char *way : {"no-model", "no-mic"}) {
            VoiceClient voice;
            given(voice);
            put(QLatin1String(way));
            QSignalSpy problem(&voice, &VoiceClient::problem);
            voice.begin();
            QTRY_COMPARE(problem.size(), 1);
            QTRY_COMPARE(orders().value(orders().size() - 1), QStringLiteral("left"));
            QFile::remove(m_folder.filePath(QLatin1String(way)));
            voice.begin();
            QTRY_VERIFY(voice.hearing());
            QCOMPARE(problem.size(), 1);
            voice.drop();
        }
    }
    void leavesWhenUnusedOrGone()
    {
        {
            VoiceClient voice;
            given(voice, 100);
            voice.prepare();
            QTRY_COMPARE(orders().value(orders().size() - 1), QStringLiteral("left"));
            voice.begin();
            QTRY_VERIFY(voice.hearing());
        }
        QTRY_COMPARE(orders().value(orders().size() - 1), QStringLiteral("left"));
    }
    void typed_data()
    {
        QTest::addColumn<QString>("said");
        QTest::addColumn<QString>("typed");
        QTest::newRow("full stop") << "Remind me to call Megan at 3." << "Remind me to call Megan at 3";
        QTest::newRow("half day") << "Remind me to run at 7 a.m." << "Remind me to run at 7 a.m.";
        QTest::newRow("question") << "Why is it slow?" << "Why is it slow?";
        QTest::newRow("open") << "Open Krita." << "Krita";
        QTest::newRow("a comma after open") << "Open, output." << "output";
        QTest::newRow("a stop after open") << "Open. Krita." << "Krita";
        QTest::newRow("please") << "Open Krita, please." << "Krita";
        QTest::newRow("find") << "Find ferry times." << "ferry times";
        QTest::newRow("open alone") << "Open." << "Open";
        QTest::newRow("a name that starts so") << "OpenShot" << "OpenShot";
        QTest::newRow("nothing") << "" << "";
    }
    void typed()
    {
        QFETCH(QString, said);
        QFETCH(QString, typed);
        QCOMPARE(VoiceClient::asTyped(said), typed);
    }
    void opensOnlyWhenAsked()
    {
        QVERIFY(VoiceClient::asksToOpen(QStringLiteral("Open Krita.")));
        QVERIFY(VoiceClient::asksToOpen(QStringLiteral("Please open Krita.")));
        QVERIFY(VoiceClient::asksToOpen(QStringLiteral("launch Krita")));
        QVERIFY(VoiceClient::asksToOpen(QStringLiteral("Open, Krita.")));
        QVERIFY(!VoiceClient::asksToOpen(QStringLiteral("Open-source software.")));
        QVERIFY(!VoiceClient::asksToOpen(QStringLiteral("Krita.")));
        QVERIFY(!VoiceClient::asksToOpen(QStringLiteral("Find Krita.")));
        QVERIFY(!VoiceClient::asksToOpen(QStringLiteral("OpenShot")));
        QVERIFY(!VoiceClient::asksToOpen(QStringLiteral("Open.")));
    }
    void meaning_data()
    {
        QTest::addColumn<QString>("said");
        QTest::addColumn<QString>("near");
        QTest::addColumn<QString>("typed");
        QTest::addColumn<bool>("opens");
        QTest::addColumn<QString>("id");
        const QString krita = QStringLiteral("krita.desktop"), none;
        QTest::newRow("nothing near") << "Open creator." << "" << "creator" << true << none;
        QTest::newRow("near") << "Open creator." << "near 0.9 14.2\tOpen\tKrita" << "Krita" << true << krita;
        QTest::newRow("near, not asked to open") << "Creator." << "near 0.9 14.2\t\tKrita" << "Krita" << false << krita;
        QTest::newRow("find is not open") << "Find creator." << "near 0.9 14.2\tFind\tKrita" << "Krita" << false << krita;
        QTest::newRow("open misheard") << "Or concreter." << "near 1.4 17.3\tOpen\tKrita" << "Krita" << true << krita;
        QTest::newRow("one word is not two") << "Creator." << "near 1.4 17.3\tOpen\tKrita" << "Krita" << false << krita;
        QTest::newRow("run into one") << "Open-alpit." << "near 1.2 9\tOpen\tKrita" << "Krita" << true << krita;
        QTest::newRow("run into one, less near") << "Open-aldert." << "near 9 9\tOpen\tKrita" << "Open-aldert" << false << krita;
        QTest::newRow("a comma between") << "Open, output." << "near 0.2 12\tOpen\tOutput" << "output" << true << none;
        QTest::newRow("a comma between, less near") << "Open, create." << "near 9 9\tOpen\tKrita" << "create" << false << krita;
        QTest::newRow("as good as heard") << "Open-alpert." << "near -0.6 6\tOpen\tKrita" << "Krita" << true << krita;
        QTest::newRow("as good as heard, not asked") << "Creator." << "near -0.6 6\t\tKrita" << "Creator" << false << krita;
        QTest::newRow("as good as heard, two alike") << "Open creator." << "near -0.6 3\tOpen\tKrita" << "creator" << false << krita;
        QTest::newRow("one word for two") << "Opencade." << "near 1.4 17\tOpen\tKrita" << "Krita" << true << krita;
        QTest::newRow("one word that is one") << "Opener." << "near 1.4 17\t\tKrita" << "Krita" << false << krita;
        QTest::newRow("called that") << "Open notes." << "near 0.1 30\tOpen\tKrita" << "notes" << true << none;
        QTest::newRow("in pieces") << "Open Fire, fox." << "" << "Firefox" << true << none;
        QTest::newRow("in pieces, alone") << "Fire fox." << "near 0.2 20\t\tFirefox" << "Firefox" << false << none;
        QTest::newRow("with a hyphen") << "Launch fire-fox." << "" << "Firefox" << true << none;
        QTest::newRow("two words in pieces") << "Open visual, studio, code." << "" << "Visual Studio Code" << true << none;
        QTest::newRow("two words as one") << "Open Visualstudio." << "near 9 9\tOpen\tVisual Studio Code" << "Visual Studio" << true << none;
        QTest::newRow("a hyphen left out") << "Wi Fi." << "" << "Wi-Fi" << false << none;
        QTest::newRow("more than the name") << "Open Fire, foxes." << "" << "Fire, foxes" << true << none;
        QTest::newRow("part of a word") << "Open fire." << "" << "fire" << true << none;
        QTest::newRow("two as near") << "Open creator." << "near 0.9 3\tOpen\tKrita" << "creator" << false << krita;
        QTest::newRow("two as near, alone") << "Feeder." << "near 10 0.4\t\tKrita" << "Feeder" << false << krita;
        QTest::newRow("two as near, more words") << "Feeder of the birds." << "near 10 0.4\t\tKrita" << "Feeder of the birds" << false << none;
        QTest::newRow("a name's beginning") << "Open kri." << "near 9 9\tOpen\tKrita" << "kri" << true << none;
        QTest::newRow("less near") << "Open create." << "near 9 9\tOpen\tKrita" << "create" << false << krita;
        QTest::newRow("less near, alone") << "Reader." << "near 6 9\t\tKrita" << "Reader" << false << krita;
        QTest::newRow("less near, and nearly ahead") << "Feeder." << "near 13.8 5.6\t\tKrita" << "Feeder" << false << krita;
        QTest::newRow("far") << "Open the door." << "near 22 9\tOpen\tKrita" << "the door" << true << none;
        QTest::newRow("a sentence") << "Notes from the last big meeting." << "near 9 9\t\tNotes" << "Notes from the last big meeting" << false << none;
        QTest::newRow("a folder") << "Newsic." << "near 1 12\t\tMusic" << "Music" << false << none;
        QTest::newRow("a first word") << "Open output." << "near 0.2 9\tOpen\tOutput" << "output" << true << none;
        QTest::newRow("a first word, nearly") << "Open upwards." << "near 3.8 9\tOpen\tOutput" << "Output" << true << QStringLiteral("output.desktop");
        QTest::newRow("a first word, less nearly") << "Open Outlook." << "near 6.5 9\tOpen\tOutput" << "Outlook" << false << QStringLiteral("output.desktop");
        QTest::newRow("not a name given") << "Open creator." << "near 0.9 14.2\tOpen\tKonsole" << "creator" << true << none;
        QTest::newRow("not a line") << "Open creator." << "near Krita" << "creator" << true << none;
    }
    void meaning()
    {
        QFETCH(QString, said);
        QFETCH(QString, near);
        put(QStringLiteral("says"), said.toUtf8() + '\n');
        if (!near.isEmpty()) put(QStringLiteral("near"), near.toUtf8() + '\n');
        VoiceClient voice;
        given(voice);
        QSignalSpy heard(&voice, &VoiceClient::said);
        voice.begin();
        QTRY_VERIFY(voice.hearing());
        voice.end();
        QTRY_COMPARE(heard.size(), 1);
        const QVariantMap meant = voice.meaning(heard.at(0).at(0).toString());
        QTEST(meant.value(QStringLiteral("typed")).toString(), "typed");
        QTEST(meant.value(QStringLiteral("opens")).toBool(), "opens");
        QTEST(meant.value(QStringLiteral("id")).toString(), "id");
        // Whatever opens was asked for, and what was asked for is known to be.
        QCOMPARE(meant.value(QStringLiteral("asked")).toBool(), meant.value(QStringLiteral("opens")).toBool()
                 || VoiceClient::asksToOpen(said) || said == QStringLiteral("Open-aldert."));
        // What was heard once says nothing of what is heard next.
        QFile::remove(m_folder.filePath(QStringLiteral("near")));
        voice.begin();
        QTRY_VERIFY(voice.hearing());
        voice.end();
        QTRY_COMPARE(heard.size(), 2);
        QVERIFY(voice.meaning(QStringLiteral("creator")).value(QStringLiteral("id")).toString().isEmpty());
    }
    void givesTheNames()
    {
        VoiceClient voice;
        given(voice);
        voice.prepare();
        const auto names = [this] {
            QFile file(m_folder.filePath(QStringLiteral("names")));
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
        };
        QTRY_VERIFY(names().endsWith(QStringLiteral("name Krita\nname Notes\nname Music\nname Firefox\nname Visual Studio Code\nname Output\nname Wi-Fi\n")));
        QVERIFY(names().startsWith(QStringLiteral("before Open\n")));
    }
    void namesPeopleSay()
    {
        VoiceNames::List list;
        list.addApplication(QStringLiteral("GNU Image Manipulation Program"), QStringLiteral("org.gimp.GIMP.desktop"));
        list.addApplication(QStringLiteral("Google Chrome"), QStringLiteral("google-chrome.desktop"));
        list.addApplication(QStringLiteral("Chrome"), QStringLiteral("other.desktop"));
        list.addApplication(QStringLiteral("Files"), QStringLiteral("one.desktop"));
        list.addApplication(QStringLiteral("Files"), QStringLiteral("two.desktop"));
        list.addApplication(QStringLiteral("Sound"), QStringLiteral("sound.desktop"));
        list.addApplication(QStringLiteral("Dolphin"), QStringLiteral("org.kde.dolphin.desktop"));
        list.addApplication(QStringLiteral("Output Browser"), QStringLiteral("output.desktop"));
        list.addApplication(QStringLiteral("System Monitor"), QStringLiteral("monitor.desktop"));
        list.addApplication(QStringLiteral("System Sounds"), QStringLiteral("sounds.desktop"));
        list.addApplication(QStringLiteral("A\nname drop"), QStringLiteral("odd.desktop"));
        list.nextKind();
        list.add(QStringLiteral("Sound"), QStringLiteral("kcm_pulseaudio"));
        list.add(QStringLiteral("Mouse"), QStringLiteral("kcm_mouse"));
        QStringList all;
        for (const auto &name : list.names()) all.append(name.text + QLatin1Char('=') + name.id);
        QCOMPARE(all, (QStringList{QStringLiteral("GNU Image Manipulation Program=org.gimp.GIMP.desktop"), QStringLiteral("Google Chrome=google-chrome.desktop"),
                                   QStringLiteral("Chrome=other.desktop"), QStringLiteral("Files="), QStringLiteral("Sound=sound.desktop"),
                                   QStringLiteral("Dolphin=org.kde.dolphin.desktop"), QStringLiteral("Output Browser=output.desktop"),
                                   QStringLiteral("System Monitor=monitor.desktop"), QStringLiteral("System Sounds=sounds.desktop"),
                                   QStringLiteral("A name drop=odd.desktop"), QStringLiteral("GIMP=org.gimp.GIMP.desktop"),
                                   QStringLiteral("Output=output.desktop"), QStringLiteral("System="), QStringLiteral("Mouse=kcm_mouse")}));
    }
    void atThreeIsThree()
    {
        const QDateTime now(QDate(2026, 12, 28), QTime(10, 0));
        const auto action = QuickActions::parse(VoiceClient::asTyped(QStringLiteral("Remind me to call Megan at 3.")), now);
        QCOMPARE(action.when, QDateTime(QDate(2026, 12, 28), QTime(15, 0)));
    }
};

QTEST_GUILESS_MAIN(VoiceClientTest)
#include "VoiceClientTest.moc"
