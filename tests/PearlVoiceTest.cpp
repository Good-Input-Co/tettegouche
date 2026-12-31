/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "PearlVoice.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// A stand-in for shuffle-voice: heard at once, and it says what the test has
// put down, once told to stop or by itself.
static const char StandIn[] = R"sh(#!/bin/sh
while read -r word; do
  case "$word" in
  listen) if [ -e "$1/no-mic" ]; then echo "problem mic"; else echo "level 0.50"; [ -e "$1/silent" ] || echo "words Open"
          [ -e "$1/waits" ] || { echo ended; [ -e "$1/near" ] && cat "$1/near"; echo "final $(cat "$1/says")"; }; fi;;
  stop) echo "final $(cat "$1/says")";;
  esac
done
)sh";

class PearlVoiceTest : public QObject
{
    Q_OBJECT
    static QTemporaryDir &folder()
    {
        static QTemporaryDir kept;
        return kept;
    }
    static void put(const QString &name, const QByteArray &text = {})
    {
        QFile file(folder().filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }

    bool m_open = false;
    int m_comes = 1;
    bool m_answers = true;
    QStringList m_did;
    std::unique_ptr<PearlVoice> m_pearl;
    std::function<void(bool)> m_later;

    void hears(const QByteArray &said, const QByteArray &near = {})
    {
        put(QStringLiteral("says"), said);
        if (!near.isEmpty()) put(QStringLiteral("near"), near);
        QVERIFY(m_pearl->tap());
    }

public:
    // Before anything reads which applications there are.
    static void initMain()
    {
        qputenv("XDG_DATA_HOME", folder().filePath(QStringLiteral("data")).toUtf8());
        qputenv("XDG_CACHE_HOME", folder().filePath(QStringLiteral("cache")).toUtf8());
        QDir().mkpath(folder().filePath(QStringLiteral("data/applications")));
        const auto app = [](const QString &file, const QByteArray &name, const QByteArray &more = {}) {
            put(QStringLiteral("data/applications/") + file,
                "[Desktop Entry]\nType=Application\nName=" + name + "\nIcon=" + name.toLower() + "\nExec=true\n" + more);
        };
        app(QStringLiteral("test.easel.desktop"), "Easel");
        app(QStringLiteral("test.hidden.desktop"), "Hidden", "NoDisplay=true\n");
    }

private Q_SLOTS:
    void init()
    {
        for (const char *name : {"no-mic", "waits", "near", "silent"}) QFile::remove(folder().filePath(QLatin1String(name)));
        put(QStringLiteral("voice"), StandIn);
        put(QStringLiteral("tokens.txt"), "");
        QVERIFY(QFile::setPermissions(folder().filePath(QStringLiteral("voice")),
                                      QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        m_open = false;
        m_comes = 1;
        m_answers = true;
        m_did.clear();
        m_pearl = std::make_unique<PearlVoice>(PearlVoice::Ways{
            .isOpen = [this](const QString &, const std::function<void(bool)> &answered) {
                if (m_answers) answered(m_open);
                else m_later = answered;
            },
            .bring = [this](const QString &id, const std::function<void(int)> &answered) {
                m_did << QStringLiteral("bring ") + id;
                answered(m_comes);
            },
            .start = [this](const QString &id) { m_did << QStringLiteral("start ") + id; },
            .search = [this](const QVariantMap &meant) {
                m_did << QStringLiteral("search ") + meant.value(QStringLiteral("typed")).toString()
                        + (meant.value(QStringLiteral("opens")).toBool() ? QStringLiteral(" opens") : QString());
            }});
        m_pearl->client()->setProgram(folder().filePath(QStringLiteral("voice")), {folder().path()});
        m_pearl->client()->setNames([] {
            return QList<VoiceNames::Name>{{QStringLiteral("Easel"), QStringLiteral("test.easel.desktop")},
                                           {QStringLiteral("Hidden"), QStringLiteral("test.hidden.desktop")},
                                           {QStringLiteral("Music"), {}}, {QStringLiteral("Wi-Fi"), QStringLiteral("kcm_nowhere")}};
        });
        QVERIFY(m_pearl->offered());
    }

    // Turned on before its package is here, it shows once the last of it is.
    void comesWithItsPackage()
    {
        QTemporaryDir root;
        const QString program = root.filePath(QStringLiteral("lib/voice/voice")), model = root.filePath(QStringLiteral("share/voice/english"));
        m_pearl->client()->setProgram(program, {model});
        QVERIFY(!m_pearl->offered());
        QSignalSpy offered(m_pearl.get(), &PearlVoice::offeredChanged);
        m_pearl->want(true);
        QVERIFY(QDir().mkpath(root.filePath(QStringLiteral("lib/voice"))));
        QTest::qWait(100);
        QVERIFY(QFile::copy(folder().filePath(QStringLiteral("voice")), program));
        QTest::qWait(100);
        QVERIFY(!m_pearl->offered());
        QVERIFY(QDir().mkpath(model));
        QTest::qWait(100);
        QVERIFY(!m_pearl->offered());
        QFile last(model + QStringLiteral("/tokens.txt"));
        QVERIFY(last.open(QIODevice::WriteOnly));
        last.close();
        QTRY_VERIFY(m_pearl->offered());
        QCOMPARE(offered.count(), 1);
    }
    // "Open Easel" starts it, and Search never comes up.
    void opens()
    {
        hears("Open Easel.\n");
        QTRY_COMPARE(m_did, QStringList{QStringLiteral("start test.easel.desktop")});
        QCOMPARE(m_pearl->outcome(), QStringLiteral("opening"));
        QCOMPARE(m_pearl->name(), QStringLiteral("Easel"));
        QCOMPARE(m_pearl->icon(), QStringLiteral("easel"));
        // Tapped while it is on its way, nothing more starts.
        QVERIFY(!m_pearl->tap());
        QTRY_COMPARE(m_pearl->outcome(), QString());
        QCOMPARE(m_did.size(), 1);
    }
    // Heard as something near it, too.
    void opensWhatItSoundsLike()
    {
        hears("Open easily.\n", "near 1.00 20.00\tOpen\tEasel\n");
        QTRY_COMPARE(m_did, QStringList{QStringLiteral("start test.easel.desktop")});
    }
    // Open already, that is said, and then it comes forward.
    void bringsForward()
    {
        m_open = true;
        hears("Open Easel.\n");
        QTRY_COMPARE(m_pearl->outcome(), QStringLiteral("open"));
        QVERIFY(m_did.isEmpty());
        QTRY_COMPARE(m_did, QStringList{QStringLiteral("bring test.easel.desktop")});
        QCOMPARE(m_pearl->outcome(), QString());
        // It would not come.
        m_comes = -1;
        hears("Open Easel.\n");
        QTRY_COMPARE(m_pearl->outcome(), QStringLiteral("stayed"));
        // Closed just before.
        m_did.clear();
        m_comes = 0;
        hears("Open Easel.\n");
        QTRY_COMPARE(m_did.size(), 2);
        QCOMPARE(m_did.constLast(), QStringLiteral("start test.easel.desktop"));
    }
    // Everything else is Search's: a name alone, words, a settings page, a
    // name two share, one kept out of Apps, and one not here.
    void restGoesToSearch_data()
    {
        QTest::addColumn<QByteArray>("said");
        QTest::addColumn<QString>("search");
        QTest::newRow("name") << QByteArray("Easel.\n") << QStringLiteral("search Easel");
        QTest::newRow("words") << QByteArray("Remind me to call Megan at 3.\n") << QStringLiteral("search Remind me to call Megan at 3");
        QTest::newRow("page") << QByteArray("Open Wi-Fi.\n") << QStringLiteral("search Wi-Fi opens");
        QTest::newRow("shared") << QByteArray("Open music.\n") << QStringLiteral("search music opens");
        QTest::newRow("hidden") << QByteArray("Open hidden.\n") << QStringLiteral("search hidden opens");
        QTest::newRow("unknown") << QByteArray("Open sesame.\n") << QStringLiteral("search sesame opens");
    }
    void restGoesToSearch()
    {
        QFETCH(QByteArray, said);
        QFETCH(QString, search);
        hears(said);
        QTRY_COMPARE(m_did, QStringList{search});
        QCOMPARE(m_pearl->outcome(), QString());
    }
    void saysWhatWentWrong()
    {
        hears("\n");
        QTRY_COMPARE(m_pearl->outcome(), QStringLiteral("nothing"));
        put(QStringLiteral("no-mic"));
        // Tapped again, it listens again, whatever it still said.
        QVERIFY(m_pearl->tap());
        QTRY_COMPARE(m_pearl->outcome(), QStringLiteral("mic"));
        QVERIFY(m_did.isEmpty());
        m_pearl->forget();
        QCOMPARE(m_pearl->outcome(), QString());
    }
    // A second tap ends it, with nothing said yet for good.
    void tapEndsIt()
    {
        put(QStringLiteral("waits"));
        hears("Open Easel.\n");
        QTRY_COMPARE(m_pearl->client()->words(), QStringLiteral("Open"));
        QVERIFY(!m_pearl->tap());
        QTRY_COMPARE(m_did.size(), 1);
        QTRY_COMPARE(m_pearl->outcome(), QString());
        put(QStringLiteral("silent"));
        m_did.clear();
        QVERIFY(m_pearl->tap());
        QTRY_VERIFY(m_pearl->client()->hearing());
        QVERIFY(!m_pearl->tap());
        QVERIFY(!m_pearl->client()->listening());
        QCOMPARE(m_pearl->outcome(), QString());
        QTest::qWait(100);
        QVERIFY(m_did.isEmpty());
    }
    // Forgotten, what was on its way does not open, however late the answer.
    void forgets()
    {
        m_answers = false;
        hears("Open Easel.\n");
        QTRY_VERIFY(m_later);
        m_pearl->forget();
        m_later(false);
        QVERIFY(m_did.isEmpty());
        m_answers = true;
        m_open = true;
        hears("Open Easel.\n");
        QTRY_COMPARE(m_pearl->outcome(), QStringLiteral("open"));
        m_pearl->forget();
        QTest::qWait(1400);
        QVERIFY(m_did.isEmpty());
        put(QStringLiteral("waits"));
        QVERIFY(m_pearl->tap());
        m_pearl->forget();
        QVERIFY(!m_pearl->client()->listening());
        QTest::qWait(100);
        QVERIFY(m_did.isEmpty());
    }
};

QTEST_GUILESS_MAIN(PearlVoiceTest)
#include "PearlVoiceTest.moc"
