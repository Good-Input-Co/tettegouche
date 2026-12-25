/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The file chooser portal on a private bus, called as xdg-desktop-portal
// calls it from a connection of its own: a request read as Search reads it,
// its answer held until Files answers, the type that was on and the choices
// sent back, Save files answered with the folder chosen, and a request the
// portal withdraws. Nothing of the person's is read or written.

#include "FileChooserPortal.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class FileChooserPortalTest : public QObject
{
    Q_OBJECT

    QDBusMessage call(const QString &method, const QString &handle, const QVariantMap &options)
    {
        QDBusMessage message = QDBusMessage::createMethodCall(QString::fromLatin1(FileChooserPortal::ServiceName),
            QString::fromLatin1(FileChooserPortal::ObjectPath),
            QStringLiteral("org.freedesktop.impl.portal.FileChooser"), method);
        message.setArguments({QVariant::fromValue(QDBusObjectPath(handle)), QStringLiteral("org.example.Viewer"),
                              QString(), QStringLiteral("Open File"), options});
        return message;
    }

    static PickFilter filter(const QString &name, QList<PickRule> rules)
    {
        return {name, rules};
    }

private Q_SLOTS:
    void initTestCase()
    {
        // The portal's own types, for the options sent here.
        qDBusRegisterMetaType<PickRule>();
        qDBusRegisterMetaType<QList<PickRule>>();
        qDBusRegisterMetaType<PickFilter>();
        qDBusRegisterMetaType<QList<PickFilter>>();
        qDBusRegisterMetaType<PickChoiceOption>();
        qDBusRegisterMetaType<QList<PickChoiceOption>>();
        qDBusRegisterMetaType<PickChoice>();
        qDBusRegisterMetaType<QList<PickChoice>>();
        qDBusRegisterMetaType<PickChosen>();
        qDBusRegisterMetaType<QList<PickChosen>>();
    }

    void readsTheRequestInSearchsWords()
    {
        const QList<PickFilter> filters{filter(QStringLiteral("Images"), {{1, QStringLiteral("image/png")}, {0, QStringLiteral("*.JPG")}}),
                                        filter(QStringLiteral("All files"), {{0, QStringLiteral("*")}})};
        QVariantMap options{{QStringLiteral("filters"), QVariant::fromValue(filters)}};
        QVariantMap request = FileChooserPortal::readRequest(QStringLiteral("/h/1"), QStringLiteral("open"), QString(), options);
        QCOMPARE(request.value(QStringLiteral("heading")).toString(), QStringLiteral("Open a picture"));
        QCOMPARE(request.value(QStringLiteral("filter")).toInt(), 0);
        const QVariantList listed = request.value(QStringLiteral("filters")).toList();
        QCOMPARE(listed.size(), 2);
        QCOMPARE(listed.at(0).toMap().value(QStringLiteral("mimeTypes")).toStringList(), QStringList{QStringLiteral("image/png")});
        QCOMPARE(listed.at(0).toMap().value(QStringLiteral("patterns")).toStringList(), QStringList{QStringLiteral("*.JPG")});

        // Starting on All files, it is a file.
        options.insert(QStringLiteral("current_filter"), QVariant::fromValue(filters.at(1)));
        request = FileChooserPortal::readRequest(QStringLiteral("/h/1"), QStringLiteral("open"), QString(), options);
        QCOMPARE(request.value(QStringLiteral("filter")).toInt(), 1);
        QCOMPARE(request.value(QStringLiteral("heading")).toString(), QStringLiteral("Open a file"));

        options.insert(QStringLiteral("multiple"), true);
        QCOMPARE(FileChooserPortal::readRequest(QStringLiteral("/h"), QStringLiteral("open"), QString(), options)
                     .value(QStringLiteral("heading")).toString(), QStringLiteral("Open files"));
        options.insert(QStringLiteral("directory"), true);
        QCOMPARE(FileChooserPortal::readRequest(QStringLiteral("/h"), QStringLiteral("open"), QString(), options)
                     .value(QStringLiteral("heading")).toString(), QStringLiteral("Choose a folder"));

        // Saving: the name and folder of the file being saved again, and the
        // application's word for the button without its mark.
        QTemporaryDir home;
        QVERIFY(home.isValid());
        const QVariantMap save{{QStringLiteral("current_file"), QVariant(QByteArray(QFile::encodeName(home.filePath(QStringLiteral("Lake view.jpg"))) + '\0'))},
                               {QStringLiteral("accept_label"), QStringLiteral("_Export")},
                               {QStringLiteral("filters"), QVariant::fromValue(QList<PickFilter>{filters.at(0)})}};
        request = FileChooserPortal::readRequest(QStringLiteral("/h/2"), QStringLiteral("save"), QString(), save);
        QCOMPARE(request.value(QStringLiteral("heading")).toString(), QStringLiteral("Save a picture"));
        QCOMPARE(request.value(QStringLiteral("name")).toString(), QStringLiteral("Lake view.jpg"));
        QCOMPARE(request.value(QStringLiteral("folder")).toString(), QDir(home.path()).absolutePath());
        QCOMPARE(request.value(QStringLiteral("accept")).toString(), QStringLiteral("Export"));
        // A slash in the name an application offers never reaches the field.
        QCOMPARE(FileChooserPortal::readRequest(QStringLiteral("/h/2"), QStringLiteral("save"), QString(),
                     {{QStringLiteral("current_name"), QStringLiteral("Either/Or.txt")}})
                     .value(QStringLiteral("name")).toString(), QStringLiteral("Either-Or.txt"));
        // A folder without a whole path is left out; whether one is there is
        // asked later, where a drive that never answers holds nothing up.
        const QVariantMap gone{{QStringLiteral("current_folder"), QByteArray("nowhere/at/all")}};
        QVERIFY(FileChooserPortal::readRequest(QStringLiteral("/h/3"), QStringLiteral("save"), QString(), gone)
                    .value(QStringLiteral("folder")).toString().isEmpty());
    }

    void knowsEachFormatsEndings()
    {
        const auto endings = [](const QList<PickRule> &rules) {
            const QVariantMap options{{QStringLiteral("filters"), QVariant::fromValue(QList<PickFilter>{filter(QStringLiteral("One"), rules)})}};
            const QVariantMap one = FileChooserPortal::readRequest(QStringLiteral("/h"), QStringLiteral("save"), QString(), options)
                                        .value(QStringLiteral("filters")).toList().at(0).toMap();
            return QStringList{one.value(QStringLiteral("endings")).toStringList().join(QLatin1Char(' ')), one.value(QStringLiteral("ending")).toString()};
        };
        using S = QStringList;
        QCOMPARE(endings({{0, QStringLiteral("*.png")}}), (S{QStringLiteral("png"), QStringLiteral("png")}));
        // As browsers write one, in either case, and with the usual ending
        // of the kind rather than the first named.
        QCOMPARE(endings({{0, QStringLiteral("*.[jJ][pP][eE]")}, {0, QStringLiteral("*.[jJ][pP][gG]")}}), (S{QStringLiteral("jpe jpg"), QStringLiteral("jpg")}));
        QCOMPARE(endings({{0, QStringLiteral("*.[hH][tT][mM]")}, {0, QStringLiteral("*.[hH][tT][mM][lL]")}}), (S{QStringLiteral("htm html"), QStringLiteral("html")}));
        QCOMPARE(endings({{0, QStringLiteral("*.tar.gz")}}), (S{QStringLiteral("tar.gz"), QStringLiteral("tar.gz")}));
        QCOMPARE(endings({{1, QStringLiteral("image/png")}}), (S{QStringLiteral("png"), QStringLiteral("png")}));
        QCOMPARE(endings({{0, QStringLiteral("*.shuffledrawing")}}), (S{QStringLiteral("shuffledrawing"), QStringLiteral("shuffledrawing")}));
        // Several kinds at once give a new name none of their endings, and
        // a type that takes any name has none.
        QCOMPARE(endings({{0, QStringLiteral("*.png")}, {0, QStringLiteral("*.svg")}}), (S{QStringLiteral("png svg"), QString()}));
        for (const auto &any : {QStringLiteral("*"), QStringLiteral("*.*"), QStringLiteral("README*"), QStringLiteral("*.[ab]")})
            QCOMPARE(endings({{0, any}}), (S{QString(), QString()}));
        QCOMPARE(endings({{1, QStringLiteral("image/*")}}), (S{QString(), QString()}));
    }

    void answersWhenFilesAnswers()
    {
        QVariantMap asked;
        QString withdrawn;
        FileChooserPortal portal([&asked](const QVariantMap &request) { asked = request; },
                                 [&withdrawn](const QString &handle) { withdrawn = handle; });
        QVERIFY(portal.publish(QDBusConnection::sessionBus()));
        QDBusConnection caller = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("caller"));
        QVERIFY(caller.isConnected());

        const QList<PickFilter> filters{filter(QStringLiteral("Images"), {{0, QStringLiteral("*.jpg")}}),
                                        filter(QStringLiteral("Text"), {{1, QStringLiteral("text/plain")}})};
        const QList<PickChoice> choices{{QStringLiteral("encoding"), QStringLiteral("Encoding"),
                                         {{QStringLiteral("utf8"), QStringLiteral("UTF-8")}}, QStringLiteral("utf8")}};
        QDBusPendingCall pending = caller.asyncCall(call(QStringLiteral("OpenFile"), QStringLiteral("/request/one"),
            {{QStringLiteral("filters"), QVariant::fromValue(filters)}, {QStringLiteral("choices"), QVariant::fromValue(choices)}}), 60000);
        QTRY_COMPARE(asked.value(QStringLiteral("handle")).toString(), QStringLiteral("/request/one"));
        QCOMPARE(asked.value(QStringLiteral("kind")).toString(), QStringLiteral("open"));
        QVERIFY(portal.pending(QStringLiteral("/request/one")));
        // Nothing comes back until Files answers.
        QTest::qWait(100);
        QVERIFY(!pending.isFinished());

        portal.answer(QStringLiteral("/request/one"), FileChooserPortal::Chosen, {QStringLiteral("/tmp/a b.txt")}, 1);
        pending.waitForFinished();
        QVERIFY(!pending.isError());
        const QDBusMessage reply = pending.reply();
        QCOMPARE(reply.arguments().size(), 2);
        QCOMPARE(reply.arguments().at(0).toUInt(), 0u);
        const QVariantMap results = qdbus_cast<QVariantMap>(reply.arguments().at(1));
        QCOMPARE(results.value(QStringLiteral("uris")).toStringList(), QStringList{QStringLiteral("file:///tmp/a%20b.txt")});
        const PickFilter on = qdbus_cast<PickFilter>(results.value(QStringLiteral("current_filter")));
        QCOMPARE(on.name, QStringLiteral("Text"));
        const QList<PickChosen> chosen = qdbus_cast<QList<PickChosen>>(results.value(QStringLiteral("choices")));
        QCOMPARE(chosen.size(), 1);
        QCOMPARE(chosen.at(0).option, QStringLiteral("utf8"));
        QVERIFY(!portal.pending(QStringLiteral("/request/one")));

        // Save files: the folder chosen, with each file's name.
        QDBusPendingCall several = caller.asyncCall(call(QStringLiteral("SaveFiles"), QStringLiteral("/request/two"),
            {{QStringLiteral("files"), QVariant::fromValue(QList<QByteArray>{QByteArray("one.png\0", 8), QByteArray("two.png")})}}), 60000);
        QTRY_COMPARE(asked.value(QStringLiteral("handle")).toString(), QStringLiteral("/request/two"));
        QCOMPARE(asked.value(QStringLiteral("kind")).toString(), QStringLiteral("saveFiles"));
        QVERIFY(asked.value(QStringLiteral("directory")).toBool());
        portal.answer(QStringLiteral("/request/two"), FileChooserPortal::Chosen, {QStringLiteral("/tmp/out")});
        several.waitForFinished();
        QCOMPARE(qdbus_cast<QVariantMap>(several.reply().arguments().at(1)).value(QStringLiteral("uris")).toStringList(),
                 (QStringList{QStringLiteral("file:///tmp/out/one.png"), QStringLiteral("file:///tmp/out/two.png")}));

        // Cancelled: no paths.
        QDBusPendingCall cancelled = caller.asyncCall(call(QStringLiteral("SaveFile"), QStringLiteral("/request/three"), {}), 60000);
        QTRY_VERIFY(portal.pending(QStringLiteral("/request/three")));
        portal.answer(QStringLiteral("/request/three"), FileChooserPortal::Cancelled);
        cancelled.waitForFinished();
        QCOMPARE(cancelled.reply().arguments().at(0).toUInt(), 1u);
        QVERIFY(!qdbus_cast<QVariantMap>(cancelled.reply().arguments().at(1)).contains(QStringLiteral("uris")));

        // Withdrawn by the portal through the request's own object.
        QDBusPendingCall withdrawnCall = caller.asyncCall(call(QStringLiteral("OpenFile"), QStringLiteral("/request/four"), {}), 60000);
        QTRY_VERIFY(portal.pending(QStringLiteral("/request/four")));
        const QDBusMessage close = QDBusMessage::createMethodCall(QString::fromLatin1(FileChooserPortal::ServiceName),
            QStringLiteral("/request/four"), QStringLiteral("org.freedesktop.impl.portal.Request"), QStringLiteral("Close"));
        QVERIFY(caller.call(close, QDBus::BlockWithGui, 5000).type() != QDBusMessage::ErrorMessage);
        QCOMPARE(withdrawn, QStringLiteral("/request/four"));
        withdrawnCall.waitForFinished();
        QCOMPARE(withdrawnCall.reply().arguments().at(0).toUInt(), 1u);
        QVERIFY(!portal.pending(QStringLiteral("/request/four")));
        QDBusConnection::disconnectFromBus(QStringLiteral("caller"));
    }
};

QTEST_GUILESS_MAIN(FileChooserPortalTest)
#include "FileChooserPortalTest.moc"
