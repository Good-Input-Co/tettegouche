/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// What Search's first screen offers as used lately, over applications and
// files of its own in a temporary home. Run plainly, a stand-in record is
// handed to the model. Run with --record, inside tests/verify-recent-use.sh,
// it reads KDE's own activity service, started there on a private bus.

#include "RecentUse.h"
#include "UseRecord.h"

#include <KSycoca>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QTest>

namespace
{
void write(const QString &path, const QByteArray &text)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

QString home(const QString &name)
{
    return QDir::homePath() + QLatin1Char('/') + name;
}

QStringList names(const RecentUse &recent)
{
    QStringList shown;
    for (int row = 0; row < recent.rowCount(); ++row) {
        shown.append(recent.data(recent.index(row), RecentUse::NameRole).toString());
    }
    return shown;
}

QString role(const RecentUse &recent, int row, RecentUse::Role which)
{
    return recent.data(recent.index(row), which).toString();
}

void writeApplications()
{
    const QString applications = qEnvironmentVariable("XDG_DATA_HOME") + QStringLiteral("/applications/");
    write(applications + QStringLiteral("alpha.desktop"),
          "[Desktop Entry]\nType=Application\nName=Alpha\nIcon=alpha-icon\nExec=true\n");
    write(applications + QStringLiteral("beta.desktop"),
          "[Desktop Entry]\nType=Application\nName=Beta\nExec=true\n");
    write(applications + QStringLiteral("quiet.desktop"),
          "[Desktop Entry]\nType=Application\nName=Quiet\nExec=true\nNoDisplay=true\n");
    write(applications + QStringLiteral("io.github.carlsonjm.Tettegouche.desktop"),
          "[Desktop Entry]\nType=Application\nName=Tettegouche\nExec=true\n");
    write(applications + QStringLiteral("reader.desktop"),
          "[Desktop Entry]\nType=Application\nName=Reader\nExec=true %f\nMimeType=text/plain;\n");
    KSycoca::self()->ensureCacheValid();
}
}

class RecentUseTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        writeApplications();
        write(home(QStringLiteral("Documents/notes.txt")), "notes");
        write(home(QStringLiteral("Pictures/photo.png")), QByteArray("\x89PNG\r\n\x1a\n", 8));
        write(home(QStringLiteral("Documents/.secret.txt")), "secret");
        QDir().mkpath(home(QStringLiteral("Projects")));
    }

    // The applications, then the files, each newest first. Left out: a folder, a
    // file that is gone or hidden, anything not on this machine, an
    // application that is hidden from menus, unknown or Tettegouche itself,
    // and a second use of the same thing.
    void offersWhatWasUsedLately()
    {
        RecentUse recent;
        recent.setReader([] {
            return QList<RecentUse::Used>{
                {QUrl::fromLocalFile(home(QStringLiteral("Documents/notes.txt"))).toString(), 100},
                {QStringLiteral("applications:alpha.desktop"), 200},
                {home(QStringLiteral("Projects")), 150},
                {home(QStringLiteral("Documents/gone.txt")), 190},
                {QStringLiteral("applications:quiet.desktop"), 180},
                {QStringLiteral("applications:missing.desktop"), 170},
                {QStringLiteral("applications:io.github.carlsonjm.Tettegouche.desktop"), 160},
                {home(QStringLiteral("Pictures/photo.png")), 140},
                {QStringLiteral("applications:beta.desktop"), 130},
                {QStringLiteral("https://example.org/page"), 120},
                {home(QStringLiteral("Documents/.secret.txt")), 110},
                {home(QStringLiteral("Documents/notes.txt")), 90},
                {QStringLiteral("applications:alpha.desktop"), 50},
            };
        });
        recent.setThumbnails([](const QString &path, const QString &mimeType, qint64) {
            return mimeType.startsWith(QStringLiteral("image/")) ? QStringLiteral("thumb:") + path : QString();
        });
        QSignalSpy counted(&recent, &RecentUse::countChanged);
        recent.refresh();
        QCOMPARE(names(recent), (QStringList{QStringLiteral("Alpha"), QStringLiteral("Beta"),
                                             QStringLiteral("photo.png"), QStringLiteral("notes.txt")}));
        QCOMPARE(counted.count(), 1);
        QCOMPARE(recent.applicationCount(), 2);
        QCOMPARE(role(recent, 0, RecentUse::KindRole), QStringLiteral("application"));
        QCOMPARE(role(recent, 0, RecentUse::IconRole), QStringLiteral("alpha-icon"));
        QVERIFY(role(recent, 0, RecentUse::WhereRole).isEmpty());
        QCOMPARE(role(recent, 2, RecentUse::KindRole), QStringLiteral("file"));
        QCOMPARE(role(recent, 2, RecentUse::ThumbnailRole),
                 QStringLiteral("thumb:") + home(QStringLiteral("Pictures/photo.png")));
        // A file says the folder it is in, and when it was used.
        QCOMPARE(role(recent, 2, RecentUse::WhereRole), QStringLiteral("Pictures"));
        QCOMPARE(recent.data(recent.index(2), RecentUse::WhenRole).toDateTime(), QDateTime::fromSecsSinceEpoch(140));
        QCOMPARE(role(recent, 3, RecentUse::IconRole), QStringLiteral("text-plain"));
        QVERIFY(role(recent, 3, RecentUse::ThumbnailRole).isEmpty());
        // What a row opens: an application its own, a file its usual one.
        QCOMPARE(recent.applicationFor(0), QStringLiteral("alpha.desktop"));
        QCOMPARE(recent.applicationFor(3), QStringLiteral("reader.desktop"));
        QVERIFY(recent.applicationFor(9).isEmpty());
    }

    // What is pinned, open or hidden from Apps is left out once known, from
    // the record already read; while the screen is shared nothing is offered.
    void leavesOutWhatIsAtHand()
    {
        RecentUse recent;
        recent.setReader([] {
            return QList<RecentUse::Used>{
                {QStringLiteral("applications:alpha.desktop"), 30},
                {QStringLiteral("applications:beta.desktop"), 20},
                {home(QStringLiteral("Documents/notes.txt")), 10},
            };
        });
        QStringList atHand;
        recent.setExcluded([&atHand](const QString &applicationId, const QString &name) {
            return atHand.contains(applicationId) || atHand.contains(name);
        });
        recent.refresh();
        QCOMPARE(recent.count(), 3);
        atHand = {QStringLiteral("beta.desktop")};
        recent.refilter();
        QCOMPARE(names(recent), (QStringList{QStringLiteral("Alpha"), QStringLiteral("notes.txt")}));
        atHand = {QStringLiteral("Alpha")};
        recent.refilter();
        QCOMPARE(names(recent), (QStringList{QStringLiteral("Beta"), QStringLiteral("notes.txt")}));
        recent.setWithheld(true);
        QCOMPARE(recent.count(), 0);
        recent.setWithheld(false);
        QCOMPARE(recent.count(), 2);
    }

    // More than the first screen ever shows is never kept: eight files.
    void keepsAFew()
    {
        for (int i = 0; i < 24; ++i) {
            write(home(QStringLiteral("Documents/file-%1.txt").arg(i)), "x");
        }
        RecentUse recent;
        recent.setReader([] {
            QList<RecentUse::Used> record;
            for (int i = 0; i < 24; ++i) {
                record.append({home(QStringLiteral("Documents/file-%1.txt").arg(i)), uint(100 + i)});
            }
            record.append({QStringLiteral("applications:alpha.desktop"), 10});
            return record;
        });
        recent.refresh();
        QCOMPARE(recent.count(), RecentUse::FilesKept + 1);
        QCOMPARE(recent.applicationCount(), 1);
        QCOMPARE(names(recent).at(1), QStringLiteral("file-23.txt"));
    }

    // A section a setting leaves out is never filled.
    void offersOnlyWhatIsOn()
    {
        RecentUse recent;
        recent.setReader([] {
            return QList<RecentUse::Used>{
                {QStringLiteral("applications:alpha.desktop"), 30},
                {home(QStringLiteral("Documents/notes.txt")), 20},
            };
        });
        recent.setOffered(false, true);
        recent.refresh();
        QCOMPARE(names(recent), QStringList{QStringLiteral("notes.txt")});
        QCOMPARE(recent.applicationCount(), 0);
        recent.setOffered(true, false);
        QCOMPARE(names(recent), QStringList{QStringLiteral("Alpha")});
        QCOMPARE(recent.applicationCount(), 1);
    }

    // Which places are distant is told from the system's list and a path's
    // name, through links, with nothing asked of the place itself.
    void knowsADistantPlaceByName()
    {
        const QString link = home(QStringLiteral("Shared"));
        QVERIFY(QFile::link(QStringLiteral("/mnt/office drive/shared"), link));
        const DistantPlaces places(
            "22 1 0:20 / / rw,relatime shared:1 - btrfs /dev/sda2 rw\n"
            "30 22 0:40 / /mnt/office\\040drive rw shared:2 master:1 - nfs4 host:/x rw\n"
            "31 22 0:41 / /run/user/1000/gvfs rw - fuse.gvfsd-fuse gvfsd-fuse rw\n"
            "32 22 0:42 / /mnt/disk rw shared:3 - autofs systemd-1 rw\n"
            "33 32 8:17 / /mnt/disk rw shared:4 - ext4 /dev/sdb1 rw\n"
            "34 22 0:43 / /mnt/asleep rw shared:5 - autofs systemd-1 rw\n");
        QCOMPARE(places.placeOf(QStringLiteral("/mnt/office drive/a/b.txt")), QStringLiteral("/mnt/office drive"));
        QCOMPARE(places.placeOf(link + QStringLiteral("/b.txt")), QStringLiteral("/mnt/office drive"));
        QCOMPARE(places.placeOf(QStringLiteral("/run/user/1000/gvfs/smb/b.txt")), QStringLiteral("/run/user/1000/gvfs"));
        QCOMPARE(places.placeOf(QStringLiteral("/mnt/asleep/b.txt")), QStringLiteral("/mnt/asleep"));
        // A link beside the way there, and one that goes up before it goes on.
        QVERIFY(QFile::link(QStringLiteral("Shared/plan.txt"), home(QStringLiteral("plan"))));
        QCOMPARE(places.placeOf(home(QStringLiteral("plan"))), QStringLiteral("/mnt/office drive"));
        QVERIFY(QDir().mkpath(home(QStringLiteral("deep/er"))));
        QVERIFY(QFile::link(home(QStringLiteral("deep/er")), home(QStringLiteral("down"))));
        QCOMPARE(places.placeOf(home(QStringLiteral("down/../../Shared/b.txt"))), QStringLiteral("/mnt/office drive"));
        QVERIFY(places.placeOf(home(QStringLiteral("down/../Shared/b.txt"))).isEmpty());
        QVERIFY(places.placeOf(QStringLiteral("/mnt/disk/b.txt")).isEmpty());
        QVERIFY(places.placeOf(QStringLiteral("/mnt/office drives/b.txt")).isEmpty());
        QVERIFY(places.placeOf(home(QStringLiteral("Documents/notes.txt"))).isEmpty());
    }

    // A file on a drive that has stopped answering holds nothing up: what else
    // was used is offered at once, and the file once its drive answers. The
    // drive is asked one thing at a time, and nothing more while it is silent.
    void waitsForNoDrive()
    {
        const QString drive = home(QStringLiteral("Office"));
        const QString other = home(QStringLiteral("Store"));
        RecentUse recent;
        recent.setPlaces([drive, other] {
            return DistantPlaces("30 22 0:40 / " + QFile::encodeName(drive) + " rw - nfs4 host:/x rw\n"
                                 + "31 22 0:41 / " + QFile::encodeName(other) + " rw - cifs //host/y rw\n");
        });
        QStringList asked;
        QList<RecentUse::Answered> answers;
        recent.setAsker([&](RecentUse *, const QString &path, const RecentUse::Answered &answered) {
            asked.append(path);
            answers.append(answered);
        });
        recent.setReader([drive, other] {
            return QList<RecentUse::Used>{
                {drive + QStringLiteral("/plan.txt"), 50},
                {drive + QStringLiteral("/gone.txt"), 40},
                {other + QStringLiteral("/list.txt"), 30},
                {home(QStringLiteral("Documents/notes.txt")), 20},
            };
        });
        recent.refresh();
        QCOMPARE(names(recent), QStringList{QStringLiteral("notes.txt")});
        QCOMPARE(asked, (QStringList{drive + QStringLiteral("/plan.txt"), other + QStringLiteral("/list.txt")}));
        answers.at(1)({true, 1000});
        QTRY_COMPARE(names(recent), (QStringList{QStringLiteral("list.txt"), QStringLiteral("notes.txt")}));
        // Opened again while the first drive is silent, it is asked no more;
        // the one that answered shows at once, and is asked again.
        recent.refresh();
        QCOMPARE(names(recent), (QStringList{QStringLiteral("list.txt"), QStringLiteral("notes.txt")}));
        QCOMPARE(asked.count(other + QStringLiteral("/list.txt")), 2);
        QCOMPARE(asked.count(drive + QStringLiteral("/plan.txt")), 1);
        QVERIFY(!asked.contains(drive + QStringLiteral("/gone.txt")));
        answers.at(0)({true, 1000});
        QCOMPARE(asked.last(), drive + QStringLiteral("/gone.txt"));
        answers.last()({false, 0});
        QTRY_COMPARE(names(recent), (QStringList{QStringLiteral("plan.txt"), QStringLiteral("list.txt"), QStringLiteral("notes.txt")}));
        // Gone since: it leaves once its drive says so.
        answers.at(2)({false, 0});
        QTRY_COMPARE(names(recent), (QStringList{QStringLiteral("plan.txt"), QStringLiteral("notes.txt")}));
        QCOMPARE(role(recent, 0, RecentUse::WhereRole), QStringLiteral("Office"));
        QCOMPARE(role(recent, 0, RecentUse::IconRole), QStringLiteral("text-plain"));
        // Opening it asks again first, and waits for nothing either; however
        // often it is pressed, its silent drive is asked once.
        const auto before = asked.size();
        QVERIFY(recent.open(0));
        QVERIFY(recent.open(0));
        QCOMPARE(asked.size(), before + 1);
        QCOMPARE(asked.last(), drive + QStringLiteral("/plan.txt"));
        // Answered as gone, it opens nothing and is asked no more.
        answers.last()({false, 0});
        QCOMPARE(asked.size(), before + 1);
    }

    // A drive put in place after Search last opened is known as one by the
    // time a window changes or a file is opened, not at the next opening.
    void learnsOfADriveBetweenOpenings()
    {
        const QString drive = home(QStringLiteral("Later"));
        write(drive + QStringLiteral("/plan.txt"), "plan");
        QByteArray list;
        RecentUse recent;
        recent.setPlaces([&list] { return DistantPlaces(list); });
        QStringList asked;
        recent.setAsker([&](RecentUse *, const QString &path, const RecentUse::Answered &) { asked.append(path); });
        recent.setReader([drive] { return QList<RecentUse::Used>{{drive + QStringLiteral("/plan.txt"), 10}}; });
        recent.refresh();
        QCOMPARE(names(recent), QStringList{QStringLiteral("plan.txt")});
        QVERIFY(asked.isEmpty());

        list = "30 22 0:40 / " + QFile::encodeName(drive) + " rw - nfs4 host:/x rw\n";
        QVERIFY(recent.open(0));
        QCOMPARE(asked, QStringList{drive + QStringLiteral("/plan.txt")});
        recent.refilter();
        QCOMPARE(recent.count(), 0);
        QCOMPARE(asked.size(), 1);
    }

    // Drives gone silent never take up all that KDE asks at once.
    void asksFewDrivesAtOnce()
    {
        RecentUse recent;
        recent.setPlaces([] {
            QByteArray list;
            for (int i = 0; i < 4; ++i) {
                list += "30 22 0:40 / /drive" + QByteArray::number(i) + " rw - nfs4 host:/x rw\n";
            }
            return DistantPlaces(list);
        });
        QList<RecentUse::Answered> answers;
        recent.setAsker([&](RecentUse *, const QString &, const RecentUse::Answered &answered) { answers.append(answered); });
        recent.setReader([] {
            QList<RecentUse::Used> record;
            for (int i = 0; i < 4; ++i) {
                record.append({QStringLiteral("/drive%1/notes").arg(i), uint(40 - i)});
            }
            return record;
        });
        recent.refresh();
        recent.refresh();
        QCOMPARE(answers.size(), 2);
        answers.at(1)({true, 1000});
        QCOMPARE(answers.size(), 3);
        QTRY_COMPARE(recent.count(), 1);
        // A name that doesn't tell its kind names no application.
        QVERIFY(recent.applicationFor(0).isEmpty());
    }

    // KDE itself is asked the same way of a place that does answer.
    void offersFromADriveThatAnswers()
    {
        const QString drive = home(QStringLiteral("Answers"));
        write(drive + QStringLiteral("/here.txt"), "here");
        QDir().mkpath(drive + QStringLiteral("/folder.txt"));
        RecentUse recent;
        recent.setPlaces([drive] { return DistantPlaces("30 22 0:40 / " + QFile::encodeName(drive) + " rw - nfs4 host:/x rw\n"); });
        recent.setReader([drive] {
            return QList<RecentUse::Used>{{drive + QStringLiteral("/folder.txt"), 30},
                                          {drive + QStringLiteral("/gone.txt"), 20},
                                          {drive + QStringLiteral("/here.txt"), 10}};
        });
        recent.refresh();
        QCOMPARE(recent.count(), 0);
        QTRY_COMPARE(names(recent), QStringList{QStringLiteral("here.txt")});
    }

    // A file gone since Search opened opens nothing.
    void opensNothingGone()
    {
        const QString path = home(QStringLiteral("Documents/brief.txt"));
        write(path, "brief");
        RecentUse recent;
        recent.setReader([path] { return QList<RecentUse::Used>{{path, 10}}; });
        recent.refresh();
        QCOMPARE(recent.count(), 1);
        QVERIFY(QFile::remove(path));
        QVERIFY(!recent.open(0));
        QVERIFY(!recent.open(-1));
        QVERIFY(!recent.open(1));
    }
};

// Against KDE's own activity service: what Files and other launchers told it
// is read back newest first, applications among the files, and an
// application started from here is told to it and comes first.
int readRecord()
{
    writeApplications();
    RecentUse recent;
    recent.refresh();
    const QStringList expected{QStringLiteral("Alpha"), QStringLiteral("last.txt"), QStringLiteral("first.txt")};
    if (names(recent) != expected) {
        fprintf(stderr, "read %s, expected %s\n", qPrintable(names(recent).join(u", ")), qPrintable(expected.join(u", ")));
        return 1;
    }
    // The service stamps a use by the second.
    QTest::qWait(1100);
    noteApplicationUsed(QStringLiteral("beta.desktop"));
    // It reaches the record in the service's next batch.
    for (int i = 0; i < 75 && names(recent).value(0) != QStringLiteral("Beta"); ++i) {
        QTest::qWait(200);
        recent.refresh();
    }
    if (names(recent).value(0) != QStringLiteral("Beta")) {
        fprintf(stderr, "after starting Beta, read %s\n", qPrintable(names(recent).join(u", ")));
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && qstrcmp(argv[1], "--record") == 0) {
        // Read as the launcher reads, once its event loop runs: the moment
        // Search opens.
        QCoreApplication application(argc, argv);
        int result = 1;
        QTimer::singleShot(0, &application, [&] {
            result = readRecord();
            application.quit();
        });
        application.exec();
        return result;
    }
    QTemporaryDir root;
    qputenv("HOME", root.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", (root.path() + QStringLiteral("/config")).toUtf8());
    qputenv("XDG_DATA_HOME", (root.path() + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_DATA_DIRS", (root.path() + QStringLiteral("/system")).toUtf8());
    qputenv("XDG_CACHE_HOME", (root.path() + QStringLiteral("/cache")).toUtf8());
    // The system's kinds of file, without its applications.
    QDir().mkpath(root.path() + QStringLiteral("/system"));
    QFile::link(QStringLiteral("/usr/share/mime"), root.path() + QStringLiteral("/system/mime"));
    QCoreApplication application(argc, argv);
    RecentUseTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "RecentUseTest.moc"
