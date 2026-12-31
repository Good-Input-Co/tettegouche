#include "FileBrowser.h"
#include "FileDetails.h"
#include "FileThumbnails.h"
#include <atomic>
#include <functional>
#include <thread>
#include <KApplicationTrader>
#include <KIO/DesktopExecParser>
#include <KService>
#include <KLocalizedString>
#include <QQmlComponent>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QImage>
#include <QStandardPaths>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTest>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QFile>
#include <QQuickView>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QTimer>
#include <QSignalSpy>

// kio-fuse and KDE Connect as Files meets them on the bus, serving folders of
// the test's own.
class FakeFuse : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KIOFuse.VFS")
public:
    QString folder;
    QStringList asked;
public Q_SLOTS:
    QString mountUrl(const QString &url) { asked.append(url); return folder; }
};
class FakeConnectDaemon : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kdeconnect.daemon")
public:
    QStringList reachable;
public Q_SLOTS:
    QStringList devices(bool, bool) { return reachable; }
Q_SIGNALS:
    void deviceVisibilityChanged(const QString &id, bool isVisible);
};
class FakeConnectDevice : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kdeconnect.device")
    Q_PROPERTY(QString name READ name)
public:
    QString name() const { return QStringLiteral("Pixel"); }
};
class FakeConnectFiles : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kdeconnect.device.sftp")
public:
    QString folder, error;
    bool up = false;
public Q_SLOTS:
    QString mountPoint() { return folder; }
    bool isMounted() { return up; }
    bool mountAndWait() { up = error.isEmpty(); if (up) Q_EMIT mounted(); return up; }
    QVariantMap getDirectories() {
        if (!up) return {};
        return {{folder + QStringLiteral("/storage/emulated/0/DCIM/Camera"), QStringLiteral("Camera pictures")},
                {folder + QStringLiteral("/storage/emulated/0"), QStringLiteral("Internal shared storage")}};
    }
    QString getMountError() { return error; }
Q_SIGNALS:
    void mounted();
    void unmounted();
};

class FileBrowserTest : public QObject {
    Q_OBJECT
    // Thumbnails KDE makes during these tests go to a throwaway cache.
    QTemporaryDir m_cache;
    static QVariantMap entryNamed(const FileBrowser &browser, const QString &name) {
        for (const auto &e : browser.entries()) if (e.toMap().value(QStringLiteral("name")) == name) return e.toMap();
        return {};
    }
    static QMap<QString, QString> detailRows(const FileBrowser &browser) {
        QMap<QString, QString> rows;
        for (const auto &r : browser.details().value(QStringLiteral("rows")).toList())
            rows.insert(r.toMap().value(QStringLiteral("label")).toString(), r.toMap().value(QStringLiteral("value")).toString());
        return rows;
    }
    static void useThumbnails(FileBrowser &browser) {
        browser.setThumbnailSource([](const QString &path, const QString &mimeType, qint64 modified) {
            return FileThumbnails::covers(mimeType) ? FileThumbnails::source(path, mimeType, modified) : QString();
        });
    }
    // Tiles are found in the visual tree, where a grid puts its delegates.
    static QQuickItem *findItem(QQuickItem *item, const QString &name) {
        if (!item) return nullptr;
        if (item->objectName() == name) return item;
        for (auto *child : item->childItems()) if (auto *found = findItem(child, name)) return found;
        return nullptr;
    }
    static void showPane(QQuickView &view, FileBrowser &browser) {
        view.engine()->addImageProvider(QStringLiteral("thumbnail"), new FileThumbnails);
        view.setInitialProperties({{QStringLiteral("browser"), QVariant::fromValue(&browser)}});
        view.setSource(QUrl::fromLocalFile(QStringLiteral(FILES_PANE_SOURCE)));
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(1400, 900);
        view.show();
    }
private Q_SLOTS:
    void initTestCase() {
        QVERIFY(m_cache.isValid());
        qputenv("XDG_CACHE_HOME", m_cache.path().toUtf8());
        // A replaced file goes to Trash: never the person's own. A script
        // that made a data folder for the test keeps it.
        if(!qgetenv("XDG_DATA_HOME").contains("tette"))qputenv("XDG_DATA_HOME", m_cache.filePath(QStringLiteral("data")).toUtf8());
    }
    // A refusal says what could not be done to which item, whose it is and
    // what was left as it was, with no path and no word of
    // anything having moved where nothing did.
    void refusalSaysWhoseAndWhatToDo() {
        using Act = FileBrowser::Act;
        const QString del = FileBrowser::refusal(Act::Trash, QStringLiteral("z13-backup"), 0, 0, 1000, false);
        QCOMPARE(del, QStringLiteral("Couldn’t delete “z13-backup”. It belongs to the administrator, not to your account. "
                                     "Nothing was changed."));
        QVERIFY(!del.contains(QLatin1Char('/')));
        const QString part = FileBrowser::refusal(Act::Delete, QStringLiteral("a"), 0, 0, 1000, true);
        QVERIFY(part.contains(QStringLiteral("may already be gone")));
        QVERIFY(!part.contains(QStringLiteral("Nothing was changed")));
        QVERIFY(FileBrowser::refusal(Act::Rename, QStringLiteral("a"), 1000, 0, 1000, false)
                    .startsWith(QStringLiteral("Couldn’t rename “a”. The folder it is in belongs to the administrator")));
        QVERIFY(FileBrowser::refusal(Act::Copy, QStringLiteral("a"), 1001, 1000, 1000, true)
                    .contains(QStringLiteral("It belongs to another account, not to your account. What was done before this stays where it went.")));
        QVERIFY(FileBrowser::refusal(Act::Copy, QStringLiteral("Shared"), 0, 0, 1000, false, true)
                    .startsWith(QStringLiteral("Couldn’t copy into “Shared”. It belongs to the administrator")));
        QVERIFY(FileBrowser::refusal(Act::Move, QStringLiteral("a"), 1000, 1000, 1000, false)
                    .contains(QStringLiteral("Your account isn’t allowed to change it. Nothing was copied or moved.")));
    }
    // Inside the home folder the path starts at Home; elsewhere at the root.
    void crumbsStartAtHome() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        FileBrowser browser;
        browser.navigate(QDir::homePath());
        QCOMPARE(browser.crumbs().size(),1);
        QCOMPARE(browser.crumbs().first().toMap().value(QStringLiteral("label")).toString(),QStringLiteral("Home"));
        QCOMPARE(browser.crumbs().first().toMap().value(QStringLiteral("path")).toString(),QDir::cleanPath(QDir::homePath()));
        browser.navigate(QStringLiteral("/usr/share"));
        QStringList labels;
        for(const auto &crumb:browser.crumbs()) labels<<crumb.toMap().value(QStringLiteral("label")).toString();
        QCOMPARE(labels,(QStringList{QStringLiteral("/"),QStringLiteral("usr"),QStringLiteral("share")}));
        QCOMPARE(browser.crumbs().last().toMap().value(QStringLiteral("path")).toString(),QStringLiteral("/usr/share"));
    }
    void renameMoveTrash() {
        if(!qgetenv("XDG_DATA_HOME").contains("tette-trash-test."))QSKIP("Requires isolated tette-trash-test.* data directory on the home filesystem");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("target")));
        const auto source=root.filePath(QStringLiteral("before.txt"));
        const auto renamed=root.filePath(QStringLiteral("after.txt"));
        { QFile f(source); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("safe content"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(source); browser.renameSelected(QStringLiteral("after.txt"));
        QTRY_VERIFY(!browser.working()); QVERIFY(QFile::exists(renamed)); QVERIFY(!QFile::exists(source));
        browser.refresh(); QTRY_VERIFY(!browser.busy()); browser.setSelectedPath(renamed);
        browser.renameSelected(QStringLiteral("target")); QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(renamed)); QVERIFY(QFileInfo(root.filePath(QStringLiteral("target"))).isDir());
        // The refused rename can leave a re-listing running, and a paste or
        // cut while listing is ignored, so both wait for the folder first.
        QTRY_VERIFY(!browser.busy());
        browser.cutSelected(); QVERIFY(browser.canPaste());
        QTRY_VERIFY(!browser.busy());
        browser.pasteInto(root.filePath(QStringLiteral("target"))); QTRY_VERIFY(!browser.working());
        const auto moved=root.filePath(QStringLiteral("target/after.txt"));
        QVERIFY(QFile::exists(moved)); QVERIFY(!QFile::exists(renamed)); QVERIFY(!browser.canPaste());
        browser.navigate(root.filePath(QStringLiteral("target"))); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(moved); browser.trashSelected(); QTRY_VERIFY(!browser.working());
        QVERIFY2(!QFile::exists(moved),qPrintable(browser.operationStatus())); QVERIFY(browser.canRestoreTrash());
        // Recovery survives a new backend instance.
        FileBrowser recovery; recovery.navigate(dir.path()); QTRY_VERIFY(!recovery.busy());
        { QFile replacement(moved); QVERIFY(replacement.open(QIODevice::WriteOnly)); replacement.write("replacement"); }
        recovery.restoreTrash(); QTRY_VERIFY(!recovery.working());
        QVERIFY(recovery.canRestoreTrash());
        { QFile replacement(moved); QVERIFY(replacement.open(QIODevice::ReadOnly)); QCOMPARE(replacement.readAll(),QByteArray("replacement")); }
        QVERIFY(QFile::remove(moved)); // only the disposable collision fixture
        QVERIFY(recovery.canRestoreTrash()); recovery.restoreTrash(); QTRY_VERIFY(!recovery.working());
        QVERIFY(QFile::exists(moved)); QVERIFY(!recovery.canRestoreTrash());
        QFile f(moved); QVERIFY(f.open(QIODevice::ReadOnly)); QCOMPARE(f.readAll(),QByteArray("safe content"));
    }
    // An item restored from Trash's own view is no longer offered by
    // "Restore last trashed item".
    void restoreInTrashForgetsRecord() {
        if(!qgetenv("XDG_DATA_HOME").contains("tette-trash-test."))QSKIP("Requires isolated tette-trash-test.* data directory on the home filesystem");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QSettings().remove(QStringLiteral("Files/restoreTrash"));
        const auto file=QDir(dir.path()).filePath(QStringLiteral("Budget.csv"));
        { QFile f(file); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("1,2"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(file); browser.trashSelected(); QTRY_VERIFY(!browser.working());
        QVERIFY(browser.canRestoreTrash());
        browser.navigate(PlaceBook::trashLocation()); QTRY_VERIFY(!browser.busy());
        QTRY_VERIFY(!entryNamed(browser,QStringLiteral("Budget.csv")).isEmpty());
        browser.setSelectedPath(entryNamed(browser,QStringLiteral("Budget.csv")).value(QStringLiteral("path")).toString()); browser.restoreSelected(); QTRY_VERIFY(!browser.working());
        QTRY_VERIFY(QFile::exists(file));
        QVERIFY(!browser.canRestoreTrash());
    }
    // A line about what was just done does not follow the person elsewhere.
    void statusStaysWhereItWasSaid() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("inner")));
        const auto file=root.filePath(QStringLiteral("a.txt"));
        { QFile f(file); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("a"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(file); browser.copySelected();
        QVERIFY(!browser.operationStatus().isEmpty());
        browser.navigate(root.filePath(QStringLiteral("inner"))); QTRY_VERIFY(!browser.busy());
        QCOMPARE(browser.operationStatus(),QString());
        browser.setSelectedPath(QString()); browser.back(); QTRY_VERIFY(!browser.busy());
        QCOMPARE(browser.operationStatus(),QString());
    }
    void staleTrashRecordStepsAside() {
        if(!qgetenv("XDG_DATA_HOME").contains("tette-trash-test."))QSKIP("Requires isolated tette-trash-test.* data directory on the home filesystem");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QSettings().remove(QStringLiteral("Files/restoreTrash"));
        QDir root(dir.path());
        const auto kept=root.filePath(QStringLiteral("kept.txt")), gone=root.filePath(QStringLiteral("gone.txt"));
        { QFile f(kept); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("kept"); }
        { QFile f(gone); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("gone"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(kept); browser.trashSelected(); QTRY_VERIFY(!browser.working());
        browser.refresh(); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(gone); browser.trashSelected(); QTRY_VERIFY(!browser.working());
        QCOMPARE(QSettings().value(QStringLiteral("Files/restoreTrash")).toStringList().size(),2);
        // The newest record's item leaves Trash elsewhere.
        const QString trash=qEnvironmentVariable("XDG_DATA_HOME")+QStringLiteral("/Trash");
        QVERIFY(QFile::remove(trash+QStringLiteral("/files/gone.txt")));
        QVERIFY(QFile::remove(trash+QStringLiteral("/info/gone.txt.trashinfo")));
        browser.restoreTrash();
        QTRY_COMPARE(browser.operationStatus(),QStringLiteral("That item is no longer in Trash."));
        QVERIFY(!browser.working());
        QVERIFY(browser.error().isEmpty());
        QVERIFY(browser.canRestoreTrash());
        // The record behind it is no longer blocked.
        browser.restoreTrash(); QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(kept)); QVERIFY(!browser.canRestoreTrash());
    }
    // Trash emptied elsewhere, another item trashed elsewhere with the same
    // name takes the same place in Trash; Restore leaves it there.
    void restoreKnowsItsOwnItem() {
        if(!qgetenv("XDG_DATA_HOME").contains("tette-trash-test."))QSKIP("Requires isolated tette-trash-test.* data directory on the home filesystem");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QSettings().remove(QStringLiteral("Files/restoreTrash"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("mine"))); QVERIFY(root.mkdir(QStringLiteral("theirs")));
        const auto mine=root.filePath(QStringLiteral("mine/same.txt")), theirs=root.filePath(QStringLiteral("theirs/same.txt"));
        { QFile f(mine); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("mine"); }
        FileBrowser browser; browser.navigate(root.filePath(QStringLiteral("mine"))); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(mine); browser.trashSelected(); QTRY_VERIFY(!browser.working());
        QVERIFY(!QFile::exists(mine)); QVERIFY(browser.canRestoreTrash());
        // Emptied elsewhere.
        auto *empty=KIO::emptyTrash(); empty->setUiDelegate(nullptr); QVERIFY(empty->exec());
        // Another item, trashed elsewhere under the same name.
        { QFile f(theirs); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("theirs"); }
        auto *other=KIO::trash({QUrl::fromLocalFile(theirs)},KIO::HideProgressInfo); other->setUiDelegate(nullptr); QVERIFY(other->exec());
        QVERIFY(!QFile::exists(theirs));
        browser.restoreTrash();
        QTRY_COMPARE(browser.operationStatus(),QStringLiteral("That item is no longer in Trash."));
        QVERIFY(!browser.working());
        QVERIFY(!QFile::exists(theirs)); QVERIFY(!QFile::exists(mine));
        QVERIFY(!browser.canRestoreTrash());
        auto *tidy=KIO::emptyTrash(); tidy->setUiDelegate(nullptr); QVERIFY(tidy->exec());
    }
    void operationsRunSideBySide() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("target")));
        const auto big=root.filePath(QStringLiteral("big.bin")), note=root.filePath(QStringLiteral("note.txt"));
        { QFile f(big); QVERIFY(f.open(QIODevice::WriteOnly)); QVERIFY(f.resize(64*1024*1024)); }
        { QFile f(note); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("note"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.dropFiles({big},root.filePath(QStringLiteral("target")),QStringLiteral("copy"));
        QCOMPARE(browser.operations().size(),1);
        const auto copy=browser.operations().first().toMap();
        QVERIFY(copy.value(QStringLiteral("copying")).toBool());
        QVERIFY(copy.value(QStringLiteral("canCancel")).toBool());
        browser.suspendOperation(copy.value(QStringLiteral("id")).toString());
        QVERIFY(browser.operations().first().toMap().value(QStringLiteral("suspended")).toBool());
        // With the copy paused, a rename still runs and finishes.
        browser.setSelectedPath(note); browser.renameSelected(QStringLiteral("renamed.txt"));
        QCOMPARE(browser.operations().size(),2);
        QTRY_COMPARE(browser.operations().size(),1);
        QVERIFY(QFile::exists(root.filePath(QStringLiteral("renamed.txt"))));
        QVERIFY(browser.working());
        browser.resumeOperation(copy.value(QStringLiteral("id")).toString());
        QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),10000);
        QCOMPARE(QFileInfo(root.filePath(QStringLiteral("target/big.bin"))).size(),qint64(64*1024*1024));
        // A stale identity acts on nothing.
        browser.cancelOperation(QStringLiteral("stale")); browser.suspendOperation(QStringLiteral("stale"));
        QVERIFY(browser.operations().isEmpty());
    }
    void tileSizeStaysInRangeAndIsKept() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        {
            FileBrowser browser; QCOMPARE(browser.tileSize(),1);
            QSignalSpy changed(&browser,&FileBrowser::tileSizeChanged);
            browser.setTileSize(9); QCOMPARE(browser.tileSize(),3); QCOMPARE(changed.count(),1);
            browser.setTileSize(3); QCOMPARE(changed.count(),1);
        }
        FileBrowser again; QCOMPARE(again.tileSize(),3);
        again.setTileSize(-4); QCOMPARE(again.tileSize(),0);
    }
    void dropCopy() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("target")));
        const QString source=root.filePath(QStringLiteral("source.txt")), target=root.filePath(QStringLiteral("target"));
        { QFile f(source); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("original"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QGuiApplication::clipboard()->setText(QStringLiteral("keep clipboard"));
        browser.dropFiles({target},target,QStringLiteral("copy")); QVERIFY(!browser.working());
        browser.dropFiles({root.filePath(QStringLiteral("missing"))},target,QStringLiteral("copy")); QVERIFY(!browser.working());
        browser.dropFiles({source,source},target,QStringLiteral("copy")); QTRY_VERIFY(!browser.working());
        QFile copied(QDir(target).filePath(QStringLiteral("source.txt"))); QVERIFY(copied.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(),QByteArray("original")); copied.close();
        QVERIFY(QFile::exists(source));
        QCOMPARE(QGuiApplication::clipboard()->text(),QStringLiteral("keep clipboard"));
        QTRY_VERIFY(!browser.busy());
        { QFile f(source); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("changed"); }
        // The name is taken: Files asks, and stopping leaves the original.
        browser.dropFiles({source},target,QStringLiteral("copy"));
        QTRY_VERIFY(!browser.question().isEmpty());
        browser.answer(QStringLiteral("stop"),false);
        QTRY_VERIFY(!browser.working());
        QVERIFY(copied.open(QIODevice::ReadOnly)); QCOMPARE(copied.readAll(),QByteArray("original"));
    }
    void carryOutAndDropIn() {
        QTemporaryDir dir, elsewhere; QVERIFY(dir.isValid()); QVERIFY(elsewhere.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("inner")));
        const QString here=root.filePath(QStringLiteral("here.txt")), inner=root.filePath(QStringLiteral("inner"));
        const QString outside=QDir(elsewhere.path()).filePath(QStringLiteral("outside.txt"));
        for (const auto &p:{here,outside}) { QFile f(p); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("original"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        // Carried out: the listed files' addresses, once each; nothing if one has gone.
        std::unique_ptr<QMimeData> carried(browser.carriedFiles({here,inner,here}));
        QVERIFY(carried);
        QCOMPARE(carried->urls(),QList<QUrl>({QUrl::fromLocalFile(here),QUrl::fromLocalFile(inner)}));
        QVERIFY(!browser.carriedFiles({outside}));
        QVERIFY(!browser.carriedFiles({}));
        // Dropped in: nothing moves, and nothing lands where it already is.
        browser.copyIncoming({QUrl::fromLocalFile(here)},dir.path()); QVERIFY(!browser.working());
        browser.copyIncoming({QUrl::fromLocalFile(inner)},inner); QVERIFY(!browser.working());
        browser.copyIncoming({QUrl(QStringLiteral("ftp://example.org/a.txt"))},dir.path()); QVERIFY(!browser.working());
        browser.copyIncoming({QUrl::fromLocalFile(outside)},elsewhere.path()); QVERIFY(!browser.working());
        browser.copyIncoming({QUrl::fromLocalFile(outside)},dir.path()); QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(root.filePath(QStringLiteral("outside.txt")))); QVERIFY(QFile::exists(outside));
        QTRY_VERIFY(!browser.busy());
        browser.copyIncoming({QUrl::fromLocalFile(outside),QUrl::fromLocalFile(here)},inner); QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(QDir(inner).filePath(QStringLiteral("outside.txt"))));
        QVERIFY(QFile::exists(QDir(inner).filePath(QStringLiteral("here.txt"))));
        QVERIFY(QFile::exists(here)); QVERIFY(QFile::exists(outside));
        // A name already taken asks, as a paste does.
        QTRY_VERIFY(!browser.busy());
        { QFile f(outside); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("changed"); }
        browser.copyIncoming({QUrl::fromLocalFile(outside)},dir.path());
        QTRY_VERIFY(!browser.question().isEmpty());
        browser.answer(QStringLiteral("stop"),false);
        QTRY_VERIFY(!browser.working());
        QFile kept(root.filePath(QStringLiteral("outside.txt"))); QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(),QByteArray("original"));
    }
    void copyingAndFolders() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("TetteTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Files"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("source")));
        const QString source=root.filePath(QStringLiteral("source"));
        QVERIFY(QDir(source).mkdir(QStringLiteral("nested")));
        { QFile nested(QDir(source).filePath(QStringLiteral("nested/child.txt"))); QVERIFY(nested.open(QIODevice::WriteOnly)); nested.write("child"); }
        for (const auto &name:{QStringLiteral("one.txt"),QStringLiteral("two space.txt")}) {
            QFile file(QDir(source).filePath(name)); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("original");
        }
        FileBrowser browser; browser.navigate(source); QTRY_VERIFY(!browser.busy());
        const QString listed=QDir(source).filePath(QStringLiteral("one.txt"));
        browser.selectPaths({listed,listed,QStringLiteral("/not-in-the-listing")});
        QCOMPARE(browser.selectedPaths(),QStringList{listed});
        QCOMPARE(browser.focusedPath(),listed);
        browser.selectPaths({});
        QVERIFY(browser.selectedPaths().isEmpty());
        browser.setSelecting(true);
        browser.toggleSelected(QDir(source).filePath(QStringLiteral("one.txt")));
        browser.toggleSelected(QDir(source).filePath(QStringLiteral("two space.txt")));
        browser.toggleSelected(QDir(source).filePath(QStringLiteral("nested")));
        QCOMPARE(browser.selectedPaths().size(),3);
        browser.setSelectedPath(QDir(source).filePath(QStringLiteral("nested")));
        browser.selectRange(QDir(source).filePath(QStringLiteral("two space.txt")));
        QCOMPARE(browser.selectedPaths().size(),3);
        browser.toggleSelected(QDir(source).filePath(QStringLiteral("one.txt")));
        QCOMPARE(browser.selectedPaths().size(),2);
        browser.selectRange(QDir(source).filePath(QStringLiteral("two space.txt")),true);
        QCOMPARE(browser.selectedPaths().size(),3);
        browser.copySelected(); QVERIFY(browser.canPaste());
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.newFolder(QStringLiteral("destination")); QTRY_VERIFY(!browser.working());
        const QString dest=root.filePath(QStringLiteral("destination"));
        QVERIFY(QDir(dest).exists());
        QCOMPARE(browser.path(),dir.path());
        QCOMPARE(browser.selectedPath(),dest);
        QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(QString()); QVERIFY(browser.canPaste()); // clipboard independent
        browser.pasteInto(dest); QVERIFY(browser.working());
        QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),5000);
        QCOMPARE(browser.operationStatus(),QStringLiteral("Done"));
        QCOMPARE(browser.path(),dir.path()); // targeted paste never enters destination
        browser.navigate(dest); QTRY_VERIFY(!browser.busy());
        QVERIFY(QFile::exists(QDir(dest).filePath(QStringLiteral("nested/child.txt"))));
        QFile copied(QDir(dest).filePath(QStringLiteral("one.txt")));
        QVERIFY(copied.open(QIODevice::ReadOnly)); QCOMPARE(copied.readAll(),QByteArray("original")); copied.close();
        QFile changed(QDir(source).filePath(QStringLiteral("one.txt")));
        QVERIFY(changed.open(QIODevice::WriteOnly|QIODevice::Truncate)); changed.write("replacement"); changed.close();
        QTRY_VERIFY(!browser.busy());
        browser.paste();
        QTRY_VERIFY(!browser.question().isEmpty());
        browser.answer(QStringLiteral("stop"),false);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),5000);
        QVERIFY(browser.operationStatus().startsWith(QStringLiteral("Stopped")));
        QVERIFY(copied.open(QIODevice::ReadOnly)); QCOMPARE(copied.readAll(),QByteArray("original"));
        browser.newFolder(QStringLiteral("../escape")); QVERIFY(!browser.working());
        QVERIFY(!QDir(root.filePath(QStringLiteral("escape"))).exists());
        browser.newFolder(QStringLiteral("new folder")); QTRY_VERIFY(!browser.working());
        QVERIFY(QDir(QDir(dest).filePath(QStringLiteral("new folder"))).exists());
        browser.navigate(dest); QTRY_VERIFY(!browser.busy());
        browser.newFolder(QStringLiteral("new folder")); QTRY_VERIFY(!browser.working());
        QVERIFY(browser.operationStatus().startsWith(QStringLiteral("Stopped:")));
        QGuiApplication::clipboard()->clear();
    }
    // On a drive the path starts at the drive, by its name, not at / › run.
    void crumbsStartAtTheDrive() {
        const QList<QPair<QString, QString>> drives{{QStringLiteral("/run/media/user/16GB USB2.0"), QStringLiteral("16GB USB2.0")}};
        const auto crumbs = FileBrowser::folderCrumbs(QStringLiteral("/run/media/user/16GB USB2.0/Transfer"), drives);
        QCOMPARE(crumbs.size(), 2);
        QCOMPARE(crumbs[0].toMap().value(QStringLiteral("label")).toString(), QStringLiteral("16GB USB2.0"));
        QCOMPARE(crumbs[0].toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/run/media/user/16GB USB2.0"));
        QCOMPARE(crumbs[1].toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/run/media/user/16GB USB2.0/Transfer"));
        const auto root = FileBrowser::folderCrumbs(QStringLiteral("/usr/share"), drives);
        QCOMPARE(root[0].toMap().value(QStringLiteral("label")).toString(), QStringLiteral("/"));
        QCOMPARE(root.size(), 3);
    }
    void mountMetadata() {
        const auto places = FileBrowser::localPlaces(QByteArrayLiteral(
            "1 0 8:1 / / rw - ext4 /dev/root rw\n"
            "2 1 8:2 / /run/media/user/External\\040Drive rw - ext4 /dev/test rw\n"
            "3 1 0:1 / /mnt/offline rw - fuse.remote remote rw\n"
            "3 1 0:1 / /mnt/offline rw - fuse.remote remote rw\n"
            // Btrfs: home's subvolume, a separate one listed, and a folder
            // of home bound into a Steam library, which is not.
            "4 1 0:40 /@home /home rw - btrfs /dev/nvme0n1p8 rw\n"
            "5 1 0:40 /@data /mnt/data rw - btrfs /dev/nvme0n1p8 rw\n"
            "6 1 0:40 /@home/user/.local/share/Steam/compatdata /mnt/2TB/SteamLibrary/steamapps/compatdata rw - btrfs /dev/nvme0n1p8 rw\n"));
        QCOMPARE(places.size(), 8); // Recent, four standard folders, three mount points
        QCOMPARE(places[0].toMap().value(QStringLiteral("path")).toString(), FileBrowser::recentLocation());
        QCOMPARE(places[5].toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/run/media/user/External Drive"));
        QCOMPARE(places[6].toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/mnt/offline"));
        QCOMPARE(places[7].toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/mnt/data"));
    }
    // A drive unmounted or ejected leaves the list at once, and a tab
    // inside it goes Home, saying why.
    void mountGoesAway() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        FileBrowser browser;
        const QByteArray root("1 0 8:1 / / rw - ext4 /dev/root rw\n");
        const QByteArray ssd("2 1 8:17 / /run/media/user/good-server rw - btrfs /dev/sdb1 rw\n");
        browser.mountsChanged(root+ssd);
        QVERIFY(FileBrowser::mediaPaths(browser.m_mounts).contains(QStringLiteral("/run/media/user/good-server")));
        browser.go(QStringLiteral("/run/media/user/good-server"));
        browser.mountsChanged(root);
        QCOMPARE(browser.path(), QDir::homePath());
        QVERIFY(!FileBrowser::mediaPaths(browser.m_mounts).contains(QStringLiteral("/run/media/user/good-server")));
        for (const auto &place : browser.places())
            QVERIFY(place.toMap().value(QStringLiteral("path")).toString() != QStringLiteral("/run/media/user/good-server"));
        QVERIFY(browser.operationStatus().contains(QStringLiteral("good-server")));
        // Choosing for an application, it is told so it can be asked about,
        // once, and never when another folder is shown.
        QSignalSpy lost(&browser,&FileBrowser::pickFolderLost);
        browser.setPicking(true);
        browser.mountsChanged(root+ssd);
        browser.mountsChanged(root);
        QCOMPARE(lost.count(),0);
        browser.mountsChanged(root+ssd);
        browser.go(QStringLiteral("/run/media/user/good-server"));
        browser.mountsChanged(root);
        QCOMPARE(browser.path(), QDir::homePath());
        QCOMPARE(lost.count(),1);
        QCOMPARE(lost.at(0).at(0).toString(),QStringLiteral("good-server"));
    }
    // Choosing for an application's Open or Save: only what it accepts is
    // listed, folders always, and a file opened goes to it, not to an
    // application of its own.
    void pickingForAnApplication() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        // The files listed sit in a folder of their own, apart from the
        // settings Files writes beside them.
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("pictures")));
        const QString base=QFileInfo(dir.filePath(QStringLiteral("pictures"))).canonicalFilePath();
        QDir root(base);
        QVERIFY(root.mkpath(QStringLiteral("trip")));
        for (const auto &file:{QStringLiteral("lake.JPG"),QStringLiteral("shore.png"),QStringLiteral("notes.txt")}) {
            QFile f(root.filePath(file)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("x");
        }
        const auto names=[](const FileBrowser &b){ QStringList result; for(const auto &e:b.entries())result.append(e.toMap().value(QStringLiteral("name")).toString()); result.sort(); return result; };
        FileBrowser browser; browser.navigate(base); QTRY_VERIFY(!browser.busy());
        QCOMPARE(names(browser),(QStringList{QStringLiteral("lake.JPG"),QStringLiteral("notes.txt"),QStringLiteral("shore.png"),QStringLiteral("trip")}));
        QSignalSpy picking(&browser,&FileBrowser::pickingChanged);
        browser.setPicking(true);
        QCOMPARE(picking.count(),1);
        browser.setAccepted({QStringLiteral("*.jpg")},{});
        QCOMPARE(names(browser),(QStringList{QStringLiteral("lake.JPG"),QStringLiteral("trip")}));
        browser.setAccepted({},{QStringLiteral("image/png")});
        QCOMPARE(names(browser),(QStringList{QStringLiteral("shore.png"),QStringLiteral("trip")}));
        browser.setAccepted({},{QStringLiteral("image/*")});
        QCOMPARE(names(browser),(QStringList{QStringLiteral("lake.JPG"),QStringLiteral("shore.png"),QStringLiteral("trip")}));
        // Every file, as Windows writes it, takes in a name with no dot.
        { QFile f(root.filePath(QStringLiteral("Makefile"))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("x"); }
        browser.setAccepted({QStringLiteral("*.*")},{});
        QTRY_VERIFY(names(browser).contains(QStringLiteral("Makefile")));
        QVERIFY(QFile::remove(root.filePath(QStringLiteral("Makefile"))));
        QTRY_VERIFY(!names(browser).contains(QStringLiteral("Makefile")));
        browser.setAccepted({},{QStringLiteral("image/*")});
        QSignalSpy picked(&browser,&FileBrowser::pickRequested);
        QSignalSpy opened(&browser,&FileBrowser::openRequested);
        browser.setSelectedPath(root.filePath(QStringLiteral("shore.png")));
        browser.openSelected();
        QCOMPARE(picked.count(),1);
        QCOMPARE(picked.at(0).at(0).toStringList(),QStringList{root.filePath(QStringLiteral("shore.png"))});
        QCOMPARE(opened.count(),0);
        QVERIFY(!browser.opening());
        // A folder still opens as itself.
        browser.setSelectedPath(root.filePath(QStringLiteral("trip")));
        browser.openSelected();
        QTRY_COMPARE(browser.path(),root.filePath(QStringLiteral("trip")));
        QCOMPARE(picked.count(),1);
        browser.back(); QTRY_VERIFY(!browser.busy());
        // Several being chosen for one application never reach the next.
        browser.setSelecting(true);
        browser.toggleSelected(root.filePath(QStringLiteral("shore.png")));
        browser.setPicking(false);
        QVERIFY(!browser.selecting());
        QVERIFY(browser.selectedPaths().isEmpty());
        // Asked for a folder, only folders.
        browser.setPicking(true,true);
        QCOMPARE(names(browser),QStringList{QStringLiteral("trip")});
        browser.setPicking(false);
        QCOMPARE(names(browser),(QStringList{QStringLiteral("lake.JPG"),QStringLiteral("notes.txt"),QStringLiteral("shore.png"),QStringLiteral("trip")}));
    }
    // KDE's own folder search, on a disposable tree: names only, matched as
    // typed, hidden files only when shown, and nothing made or pasted there.
    void searchInsideFolders() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        const QString base=QFileInfo(dir.path()).canonicalFilePath();
        QDir root(base);
        for (const auto &folder:{QStringLiteral("work/2025"),QStringLiteral("plans"),QStringLiteral(".hidden"),QStringLiteral("odd & name+#%41")})
            QVERIFY(root.mkpath(folder));
        const QString odd=QStringLiteral("odd & name+#%41/a&b=c+d #%41 plan.txt");
        for (const auto &file:{QStringLiteral("plan.txt"),QStringLiteral("other.txt"),QStringLiteral("work/2025/Plan (1).md"),
                               QStringLiteral("work/notes.txt"),QStringLiteral(".hidden/plan-secret.txt"),odd}) {
            QFile f(root.filePath(file)); QVERIFY2(f.open(QIODevice::WriteOnly),qPrintable(file)); f.write("x");
        }
        const auto paths=[](const FileBrowser &b){ QStringList result; for(const auto &e:b.entries())result.append(e.toMap().value(QStringLiteral("path")).toString()); result.sort(); return result; };
        const auto sorted=[](QStringList list){ list.sort(); return list; };
        FileBrowser browser; browser.navigate(base); QTRY_VERIFY(!browser.busy());
        QSignalSpy cleared(&browser,&FileBrowser::filterCleared);
        // The filter narrows this folder only; the deeper search is offered.
        browser.setFilter(QStringLiteral("plan"));
        QCOMPARE(paths(browser),sorted({root.filePath(QStringLiteral("plan.txt")),root.filePath(QStringLiteral("plans"))}));
        QVERIFY(browser.searchOffered());
        // A folder chosen before, and now hidden by what is typed, is not opened.
        browser.setSelectedPath(root.filePath(QStringLiteral("plans")));
        browser.setFilter(QStringLiteral("nothing here")); QVERIFY(browser.entries().isEmpty());
        browser.openSelected(); QCOMPARE(browser.path(),base); QVERIFY(browser.error().isEmpty());
        browser.setSelectedPath({}); browser.setFilter(QStringLiteral("plan"));
        browser.searchInside(QStringLiteral("plan"));
        QCOMPARE(browser.placeKind(),QStringLiteral("search"));
        QCOMPARE(browser.searchText(),QStringLiteral("plan"));
        QCOMPARE(browser.folder(),base);
        QVERIFY(!browser.inFolder()); QVERIFY(!browser.searchOffered());
        QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QVERIFY2(browser.error().isEmpty(),qPrintable(browser.error()));
        QCOMPARE(paths(browser),sorted({root.filePath(QStringLiteral("plan.txt")),root.filePath(QStringLiteral("plans")),
            root.filePath(QStringLiteral("work/2025/Plan (1).md")),root.filePath(odd)}));
        for (const auto &e:browser.entries()) {
            const auto entry=e.toMap();
            if (entry.value(QStringLiteral("name")).toString()==QStringLiteral("Plan (1).md"))
                QCOMPARE(entry.value(QStringLiteral("detail")).toString(),root.filePath(QStringLiteral("work/2025")));
        }
        QCOMPARE(browser.crumbs().last().toMap().value(QStringLiteral("label")).toString(),QStringLiteral("“plan”"));
        QCOMPARE(browser.crumbs()[browser.crumbs().size()-2].toMap().value(QStringLiteral("path")).toString(),base);
        QCOMPARE(browser.tabs()[browser.currentTab()].toMap().value(QStringLiteral("label")).toString(),QStringLiteral("“plan”"));
        // A search's tab comes back on its folder, not run again.
        { FileBrowser again; QCOMPARE(again.path(),base); }
        // Nothing is made or pasted into a search.
        const auto clipboardFile=root.filePath(QStringLiteral("other.txt"));
        auto *mime=new QMimeData; mime->setUrls({QUrl::fromLocalFile(clipboardFile)}); QGuiApplication::clipboard()->setMimeData(mime);
        browser.paste(); browser.newFolder(QStringLiteral("made")); browser.pasteInto(browser.path());
        QVERIFY(!browser.working()); QVERIFY(!root.exists(QStringLiteral("made")));
        QGuiApplication::clipboard()->clear();
        // What is typed is looked for as written, symbols and all.
        browser.setFilter(QStringLiteral("(1)")); QVERIFY(browser.searchOffered());
        browser.searchInside(QStringLiteral("(1)")); QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QCOMPARE(paths(browser),QStringList{root.filePath(QStringLiteral("work/2025/Plan (1).md"))});
        browser.setFilter(QStringLiteral("a&b=c+d #%41"));
        browser.searchInside(QStringLiteral("a&b=c+d #%41")); QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QCOMPARE(paths(browser),QStringList{root.filePath(odd)});
        // A search from a search replaces it: Back returns to the folder.
        browser.back(); QTRY_VERIFY(!browser.busy());
        QCOMPARE(browser.path(),base); QVERIFY(browser.inFolder());
        browser.forward(); QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QCOMPARE(browser.searchText(),QStringLiteral("a&b=c+d #%41"));
        // Hidden files join when shown.
        browser.setFilter(QStringLiteral("plan")); browser.searchInside(QStringLiteral("plan"));
        QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        browser.setHidden(true); QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QVERIFY(paths(browser).contains(root.filePath(QStringLiteral(".hidden/plan-secret.txt"))));
        browser.setHidden(false); QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QVERIFY(!paths(browser).contains(root.filePath(QStringLiteral(".hidden/plan-secret.txt"))));
        // A renamed result keeps its folder, and the results follow it.
        const auto found=root.filePath(QStringLiteral("work/2025/Plan (1).md"));
        browser.setSelectedPath(found); browser.renameSelected(QStringLiteral("Plan final.md"));
        QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(root.filePath(QStringLiteral("work/2025/Plan final.md"))));
        QTRY_VERIFY_WITH_TIMEOUT(paths(browser).contains(root.filePath(QStringLiteral("work/2025/Plan final.md"))),10000);
        QVERIFY(!paths(browser).contains(found));
        QCOMPARE(browser.placeKind(),QStringLiteral("search"));
        // A folder found opens as itself, the text set aside.
        QCOMPARE(cleared.count(),0);
        browser.setSelectedPath(root.filePath(QStringLiteral("plans"))); browser.openSelected();
        QCOMPARE(cleared.count(),1); QVERIFY(browser.filter().isEmpty());
        QCOMPARE(browser.path(),root.filePath(QStringLiteral("plans"))); QTRY_VERIFY(!browser.busy());
        browser.back(); QCOMPARE(browser.placeKind(),QStringLiteral("search"));
        QTRY_VERIFY_WITH_TIMEOUT(!browser.searching(),10000);
        QVERIFY(paths(browser).contains(root.filePath(QStringLiteral("plan.txt"))));
    }
    // Recent from KDE's own activity service. tests/verify-recent.sh runs this
    // on a private bus with a throwaway home, after recording which files were
    // used; the paths come newest first.
    // What Files opens is told to KDE's activity service, so it comes back
    // first in Recent. Run only by tests/verify-recent.sh, on a sealed bus.
    void filesOpenedAreRecent() {
        if(qEnvironmentVariable("TETTE_RECENT_SEALED")!=QStringLiteral("1"))
            QSKIP("Run by tests/verify-recent.sh against a sealed activity service");
        QTemporaryDir settings; QVERIFY(settings.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settings.path());
        // A folder: the sealed home has no application claiming a file, and
        // a folder Files opens itself, through the same telling.
        const QString opened=QDir::home().filePath(QStringLiteral("opened-in-files"));
        QVERIFY(QDir::home().mkpath(QStringLiteral("opened-in-files")));
        FileBrowser browser;
        browser.navigate(QDir::homePath()); browser.refresh(); QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        // The service stamps uses by the second; this one comes after the
        // others the sealed run has already made.
        QTest::qWait(2500);
        browser.setSelectedPath(opened); browser.openSelected();
        QCOMPARE(browser.path(),opened);
        browser.navigate(FileBrowser::recentLocation());
        QElapsedTimer waited; waited.start();
        QString first;
        while(waited.elapsed()<45000) {
            QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
            if(!browser.entries().isEmpty()) first=browser.entries().first().toMap().value(QStringLiteral("path")).toString();
            if(first==opened) break;
            QTest::qWait(1500); browser.refresh();
        }
        QCOMPARE(first,opened);
    }

    void recentPlace() {
        const auto expected=qEnvironmentVariable("TETTE_RECENT_FILES").split(QLatin1Char('\n'),Qt::SkipEmptyParts);
        if(expected.size()<3)QSKIP("Run by tests/verify-recent.sh against a sealed activity service");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        const auto listed=[](const FileBrowser &b){ QStringList result; for(const auto &e:b.entries())result.append(e.toMap().value(QStringLiteral("path")).toString()); return result; };
        FileBrowser browser;
        browser.navigate(FileBrowser::recentLocation());
        QCOMPARE(browser.placeKind(),QStringLiteral("recent"));
        QVERIFY(!browser.inFolder()); QVERIFY(browser.folder().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),10000);
        QVERIFY2(browser.error().isEmpty(),qPrintable(browser.error()));
        // Newest first, a folder among the files, a deleted file left out and
        // the file after it kept: KDE's first answer can skip that one.
        QTRY_VERIFY2_WITH_TIMEOUT(listed(browser)==expected,qPrintable(listed(browser).join(QStringLiteral(" | "))),5000);
        for(int i=0;i<expected.size();++i) {
            const auto entry=browser.entries()[i].toMap();
            QCOMPARE(entry.value(QStringLiteral("name")).toString(),QFileInfo(expected[i]).fileName());
            const auto parent=QFileInfo(expected[i]).path();
            QCOMPARE(entry.value(QStringLiteral("detail")).toString(),parent==QDir::homePath() ? QStringLiteral("Home") : parent.mid(QDir::homePath().size()+1));
        }
        QCOMPARE(browser.crumbs().size(),1);
        QCOMPARE(browser.tabs()[browser.currentTab()].toMap().value(QStringLiteral("label")).toString(),QStringLiteral("Recent"));
        { FileBrowser again; QCOMPARE(again.path(),FileBrowser::recentLocation()); }
        // The order is the order of use, whatever the sort.
        browser.setSortMode(1); QCOMPARE(listed(browser),expected); browser.setSortMode(0);
        // Typing narrows Recent; there is no folder to search inside.
        browser.setFilter(QFileInfo(expected[0]).fileName().left(3));
        QCOMPARE(listed(browser),QStringList{expected[0]});
        QVERIFY(!browser.searchOffered());
        browser.searchInside(browser.filter()); QCOMPARE(browser.placeKind(),QStringLiteral("recent"));
        browser.setFilter(QString());
        // Nothing is made or pasted into Recent.
        auto *mime=new QMimeData; mime->setUrls({QUrl::fromLocalFile(expected[0])}); QGuiApplication::clipboard()->setMimeData(mime);
        browser.paste(); browser.newFolder(QStringLiteral("made")); QVERIFY(!browser.working());
        QGuiApplication::clipboard()->clear();
        // A file opens as itself.
        QSignalSpy requests(&browser,&FileBrowser::openRequested);
        browser.setSelectedPath(expected[0]); browser.openSelected();
        QCOMPARE(requests.count(),1); QCOMPARE(requests[0][0].toUrl(),QUrl::fromLocalFile(expected[0]));
        browser.finishOpen(QString());
        // A folder opens in place, the text set aside; Back returns to Recent.
        QString folder;
        for(const auto &e:browser.entries()) if(e.toMap().value(QStringLiteral("directory")).toBool()) folder=e.toMap().value(QStringLiteral("path")).toString();
        QVERIFY(!folder.isEmpty());
        QSignalSpy cleared(&browser,&FileBrowser::filterCleared);
        browser.setFilter(QFileInfo(folder).fileName());
        browser.setSelectedPath(folder); browser.openSelected();
        QCOMPARE(cleared.count(),1); QCOMPARE(browser.path(),folder);
        QTRY_VERIFY(!browser.busy());
        browser.back(); QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),10000);
        // Opening the folder was a use too. The service stamps uses by the
        // second, so the folder leads unless it shares a second with the file.
        auto folderFirst=expected; folderFirst.removeAll(folder); folderFirst.prepend(folder);
        QTRY_VERIFY2_WITH_TIMEOUT(listed(browser)==expected || listed(browser)==folderFirst,
            qPrintable(listed(browser).join(QStringLiteral(" | "))),5000);
        const auto shown=listed(browser);
        // A renamed file stays in its own folder and leaves Recent, which KDE
        // keeps by path.
        const auto oldest=shown.last();
        const auto renamed=QDir(QFileInfo(oldest).path()).filePath(QStringLiteral("renamed.txt"));
        browser.setSelectedPath(oldest); browser.renameSelected(QStringLiteral("renamed.txt"));
        QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(renamed));
        QTRY_VERIFY_WITH_TIMEOUT(!listed(browser).contains(oldest),10000);
        QCOMPARE(listed(browser),shown.mid(0,shown.size()-1));
    }
    // Photos, videos, PDFs and documents show KDE's thumbnail; other files and
    // folders keep their icons.
    void thumbnails() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path());
        QVERIFY(QFile::copy(QStringLiteral(FIXTURES_DIR "/photo.jpg"),root.filePath(QStringLiteral("photo.jpg"))));
        const QString odd=QStringLiteral("a ? b %41 #.png");
        QImage wide(300,200,QImage::Format_RGB32); wide.fill(Qt::darkCyan); QVERIFY(wide.save(root.filePath(odd),"PNG"));
        { QFile f(root.filePath(QStringLiteral("notes.txt"))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("text"); }
        QVERIFY(QFile::copy(QStringLiteral(FIXTURES_DIR "/tone.ogg"),root.filePath(QStringLiteral("tone.ogg"))));
        QVERIFY(QFile::copy(QStringLiteral(FIXTURES_DIR "/clip.mp4"),root.filePath(QStringLiteral("clip.mp4"))));
        // A name that says nothing has its contents read for its type.
        QVERIFY(wide.save(root.filePath(QStringLiteral("scan")),"PNG"));
        QVERIFY(root.mkdir(QStringLiteral("folder")));
        FileBrowser browser; useThumbnails(browser);
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QVERIFY(entryNamed(browser,QStringLiteral("photo.jpg")).value(QStringLiteral("thumbnail")).toString().startsWith(QStringLiteral("image://thumbnail/")));
        QVERIFY(!entryNamed(browser,odd).value(QStringLiteral("thumbnail")).toString().isEmpty());
        QVERIFY(!entryNamed(browser,QStringLiteral("clip.mp4")).value(QStringLiteral("thumbnail")).toString().isEmpty());
        QVERIFY(!entryNamed(browser,QStringLiteral("scan")).value(QStringLiteral("thumbnail")).toString().isEmpty());
        QVERIFY(entryNamed(browser,QStringLiteral("notes.txt")).value(QStringLiteral("thumbnail")).toString().isEmpty());
        // Ogg sound shares its container with video, and still keeps its icon.
        QVERIFY(entryNamed(browser,QStringLiteral("tone.ogg")).value(QStringLiteral("thumbnail")).toString().isEmpty());
        QVERIFY(entryNamed(browser,QStringLiteral("folder")).value(QStringLiteral("thumbnail")).toString().isEmpty());
        QQuickView view; showPane(view,browser);
        QCOMPARE(view.status(),QQuickView::Ready);
        // The size a thumbnail is drawn from, once it is ready. The tile is
        // found again each time: KDE lists the folder again after files are
        // written to it, and the grid then makes new tiles.
        const auto shown=[&view](const QString &name) {
            const auto *image=findItem(view.rootObject(),QStringLiteral("file-thumbnail-")+name);
            return image && image->property("status").toInt()==1
                ? QSizeF(image->property("implicitWidth").toReal(),image->property("implicitHeight").toReal()) : QSizeF();
        };
        for (const auto &name : {QStringLiteral("photo.jpg"),QStringLiteral("clip.mp4"),odd}) {
            QTRY_VERIFY2_WITH_TIMEOUT(shown(name).width()>0,qPrintable(name),10000);
        }
        // The wide picture keeps its shape.
        QSizeF size; QTRY_VERIFY((size=shown(odd)).width()>0);
        const auto shape=size.width()*2-size.height()*3;
        QVERIFY2(std::abs(shape)<=3,qPrintable(QString::number(shape)));
        QTRY_COMPARE(FileThumbnails::running(),0);
    }
    // Scrolled by the wheel, a long folder stays where it is as files arrive,
    // change and go, at rest and while it is still being scrolled.
    void wheelKeepsItsPlace() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("long")));
        const QString folder=root.filePath(QStringLiteral("long"));
        const auto write=[&folder](const QString &name,const QByteArray &text) {
            QFile f(folder+QLatin1Char('/')+name); return f.open(QIODevice::WriteOnly) && f.write(text)==text.size();
        };
        for (int i=0;i<160;++i) QVERIFY(write(QStringLiteral("file-%1.txt").arg(i,3,10,QLatin1Char('0')),"text"));
        FileBrowser browser; QQuickView view; showPane(view,browser);
        QCOMPARE(view.status(),QQuickView::Ready);
        browser.navigate(folder); QTRY_COMPARE(browser.entries().size(),160);
        QQuickItem *tile=nullptr; QTRY_VERIFY((tile=findItem(view.rootObject(),QStringLiteral("file-entry-file-000.txt"))));
        auto *grid=tile->parentItem(); while (grid && !grid->property("cellWidth").isValid()) grid=grid->parentItem();
        QVERIFY(grid);
        // Whatever settles after the folder is written is over.
        QTest::qWait(1200);
        const auto place=[grid]{ return grid->property("contentY").toReal(); };
        const auto wheel=[&view,grid]{ QTest::wheelEvent(&view,grid->mapToScene(QPointF(grid->width()/2,grid->height()/2)),QPoint(0,-120)); };
        const auto rest=[&place]{ qreal last=-1; for (int i=0;i<40 && last!=place();++i) { last=place(); QTest::qWait(60); } return place(); };
        for (int i=0;i<5;++i) wheel();
        QTRY_VERIFY(place()>0);
        const auto kept=rest();
        QSignalSpy relisted(&browser,&FileBrowser::changed);
        // One arrives, one changes and one goes, all below what is shown.
        QVERIFY(write(QStringLiteral("zz-new.txt"),"new")); QTRY_COMPARE(browser.entries().size(),161);
        QTest::qWait(100); QCOMPARE(place(),kept);
        relisted.clear(); QVERIFY(write(QStringLiteral("zz-new.txt"),"changed")); QTRY_VERIFY(relisted.count()>0);
        QTest::qWait(100); QCOMPARE(place(),kept);
        QVERIFY(QFile::remove(folder+QStringLiteral("/zz-new.txt"))); QTRY_COMPARE(browser.entries().size(),160);
        QTest::qWait(100); QCOMPARE(place(),kept);
        // Listed again the moment the list stops, as a download does over and
        // over, it does not go back to where it stopped before.
        relisted.clear();
        for (int i=0;i<4;++i) {
            const auto before=place();
            wheel(); QTRY_VERIFY(place()>before);
            const auto stopped=rest();
            browser.setFilter(i%2 ? QString() : QStringLiteral("file-"));
            QTest::qWait(60); QCOMPARE(place(),stopped);
        }
        QVERIFY(relisted.count()>=4);
        // Another folder still opens at its top.
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.navigate(folder); QTRY_COMPARE(browser.entries().size(),160);
        QTest::qWait(100); QCOMPARE(place(),0.0);
    }
    // At most four thumbnails are made at once, and leaving the folder cancels
    // the rest.
    void thumbnailBudget() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("elsewhere")));
        QImage noise(2400,1800,QImage::Format_RGB32);
        for (int y=0;y<noise.height();++y) { auto *line=reinterpret_cast<QRgb *>(noise.scanLine(y)); for (int x=0;x<noise.width();++x) line[x]=qRgb((x*7+y*13)%256,(x*y)%256,(x+y*3)%256); }
        constexpr int Pictures=24;
        for (int i=0;i<Pictures;++i) QVERIFY(noise.save(root.filePath(QStringLiteral("picture-%1.png").arg(i,2,10,QLatin1Char('0'))),"PNG",0));
        FileBrowser browser; useThumbnails(browser); browser.setTileSize(0);
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QQuickView view; showPane(view,browser);
        QTRY_VERIFY_WITH_TIMEOUT(FileThumbnails::running()>0,10000);
        browser.navigate(root.filePath(QStringLiteral("elsewhere")));
        QTRY_COMPARE_WITH_TIMEOUT(FileThumbnails::running(),0,5000);
        QVERIFY2(FileThumbnails::mostRunning()<=4,qPrintable(QString::number(FileThumbnails::mostRunning())));
        // What was cancelled never reached KDE's cache.
        QTest::qWait(500);
        const auto cached=QDir(m_cache.path()+QStringLiteral("/thumbnails/normal")).entryList(QDir::Files).size();
        QVERIFY2(cached<Pictures,qPrintable(QString::number(cached)));
    }
    // Properties: a folder's total size counted in the background, and a
    // photo's, song's and video's own details from KDE's readers.
    void properties() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkpath(QStringLiteral("box/sub/deeper")));
        const auto write=[&root](const QString &name,int bytes){ QFile f(root.filePath(name)); return f.open(QIODevice::WriteOnly) && f.write(QByteArray(bytes,'x'))==bytes; };
        QVERIFY(write(QStringLiteral("box/a.bin"),1000)); QVERIFY(write(QStringLiteral("box/sub/b.bin"),2000)); QVERIFY(write(QStringLiteral("box/sub/deeper/c.bin"),3000));
        for (const auto &name:{QStringLiteral("photo.jpg"),QStringLiteral("tone.ogg"),QStringLiteral("clip.mp4")})
            QVERIFY(QFile::copy(QStringLiteral(FIXTURES_DIR "/")+name,root.filePath(name)));
        FileBrowser browser; browser.setDetailReader(readMediaDetails);
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        browser.describe(root.filePath(QStringLiteral("box")));
        QCOMPARE(browser.details().value(QStringLiteral("name")).toString(),QStringLiteral("box"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Kind")),QStringLiteral("Folder"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Where")),dir.path());
        QVERIFY(detailRows(browser).contains(QStringLiteral("Modified")));
        QTRY_COMPARE(detailRows(browser).value(QStringLiteral("Size")),QLocale().formattedDataSize(6000));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Contains")),QStringLiteral("3 files and 2 folders"));
        browser.describe(root.filePath(QStringLiteral("photo.jpg")));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Kind")),QMimeDatabase().mimeTypeForName(QStringLiteral("image/jpeg")).comment());
        QCOMPARE(detailRows(browser).value(QStringLiteral("Size")),QLocale().formattedDataSize(791));
        QTRY_COMPARE(detailRows(browser).value(QStringLiteral("Camera")),QStringLiteral("Google Pixel 8"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Dimensions")),QStringLiteral("64 × 48"));
        QVERIFY(!detailRows(browser).value(QStringLiteral("Taken")).isEmpty());
        browser.describe(root.filePath(QStringLiteral("tone.ogg")));
        QTRY_COMPARE(detailRows(browser).value(QStringLiteral("Title")),QStringLiteral("Test Tone"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Artist")),QStringLiteral("Shuffle"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Album")),QStringLiteral("Fixtures"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Length")),QStringLiteral("0:03"));
        QVERIFY(!detailRows(browser).contains(QStringLiteral("Camera")));
        browser.describe(root.filePath(QStringLiteral("clip.mp4")));
        QTRY_COMPARE(detailRows(browser).value(QStringLiteral("Dimensions")),QStringLiteral("320 × 240"));
        QCOMPARE(detailRows(browser).value(QStringLiteral("Length")),QStringLiteral("0:02"));
        // Details still on their way are dropped once the sheet closes.
        browser.describe(root.filePath(QStringLiteral("box"))); browser.stopDescribing();
        QVERIFY(browser.details().isEmpty());
        browser.describe(root.filePath(QStringLiteral("photo.jpg"))); browser.stopDescribing();
        QTest::qWait(500);
        QVERIFY(browser.details().isEmpty());
        // Only what is listed is described.
        browser.describe(QStringLiteral("/not-in-the-listing"));
        QVERIFY(browser.details().isEmpty());
    }
    // A name already taken asks, and nothing is replaced without "replace":
    // keep both, replace, skip the rest, stop, and merge a folder.
    void nameTaken() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("src/Photos"))); QVERIFY(root.mkpath(QStringLiteral("dst/Photos")));
        const auto write=[&root](const QString &name,const QByteArray &text){ QFile f(root.filePath(name)); return f.open(QIODevice::WriteOnly|QIODevice::Truncate) && f.write(text)==text.size(); };
        const auto read=[&root](const QString &name){ QFile f(root.filePath(name)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); };
        for (const auto *n:{"a","b","c"}) QVERIFY(write(QStringLiteral("src/%1.txt").arg(QLatin1String(n)),QByteArray("new ")+n));
        QVERIFY(write(QStringLiteral("dst/a.txt"),"old a")); QVERIFY(write(QStringLiteral("dst/b.txt"),"old b"));
        QVERIFY(write(QStringLiteral("src/Photos/x.txt"),"x")); QVERIFY(write(QStringLiteral("dst/Photos/y.txt"),"y"));
        const QString src=root.filePath(QStringLiteral("src")), dst=root.filePath(QStringLiteral("dst"));
        FileBrowser browser;
        const auto copyInto=[&](const QStringList &names) {
            browser.navigate(src); QTRY_VERIFY(!browser.busy());
            QStringList paths; for(const auto &n:names) paths.append(QDir(src).filePath(n));
            browser.selectPaths(paths); QCOMPARE(browser.selectedPaths().size(),names.size());
            browser.copySelected();
            browser.navigate(dst); QTRY_VERIFY(!browser.busy());
            browser.paste();
        };
        // Three arrive, two names are taken: keep both, then replace.
        copyInto({QStringLiteral("a.txt"),QStringLiteral("b.txt"),QStringLiteral("c.txt")});
        QTRY_COMPARE(browser.question().value(QStringLiteral("name")).toString(),QStringLiteral("a.txt"));
        QVERIFY(browser.question().value(QStringLiteral("several")).toBool());
        QVERIFY(browser.question().value(QStringLiteral("canReplace")).toBool());
        QVERIFY(browser.question().value(QStringLiteral("canKeepBoth")).toBool());
        QCOMPARE(browser.question().value(QStringLiteral("folder")).toString(),QStringLiteral("dst"));
        QVERIFY(!browser.question().value(QStringLiteral("existing")).toString().isEmpty());
        QVERIFY(browser.working());
        browser.answer(QStringLiteral("keep"),false);
        QTRY_COMPARE(browser.question().value(QStringLiteral("name")).toString(),QStringLiteral("b.txt"));
        browser.answer(QStringLiteral("replace"),false);
        QTRY_VERIFY(!browser.working());
        QCOMPARE(browser.operationStatus(),QStringLiteral("Done"));
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a"));
        const auto kept=QDir(dst).entryList({QStringLiteral("a (*).txt")},QDir::Files);
        QCOMPARE(kept.size(),1); QCOMPARE(read(QStringLiteral("dst/")+kept.first()),QByteArray("new a"));
        QCOMPARE(read(QStringLiteral("dst/b.txt")),QByteArray("new b"));
        QCOMPARE(read(QStringLiteral("dst/c.txt")),QByteArray("new c"));
        // Skip for the rest: one answer, nothing changes.
        QVERIFY(write(QStringLiteral("src/a.txt"),"newer a")); QVERIFY(write(QStringLiteral("src/b.txt"),"newer b"));
        copyInto({QStringLiteral("a.txt"),QStringLiteral("b.txt")});
        QTRY_VERIFY(!browser.question().isEmpty());
        browser.answer(QStringLiteral("skip"),true);
        QTRY_VERIFY(!browser.working());
        QVERIFY(browser.question().isEmpty());
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a"));
        QCOMPARE(read(QStringLiteral("dst/b.txt")),QByteArray("new b"));
        QCOMPARE(QDir(dst).entryList({QStringLiteral("a (*).txt")},QDir::Files).size(),1);
        // Stop: the copy ends and nothing is replaced.
        copyInto({QStringLiteral("a.txt")});
        QTRY_VERIFY(!browser.question().isEmpty());
        QVERIFY(!browser.question().value(QStringLiteral("several")).toBool());
        browser.answer(QStringLiteral("stop"),false);
        QTRY_VERIFY(!browser.working());
        QVERIFY2(browser.operationStatus().startsWith(QStringLiteral("Stopped.")),qPrintable(browser.operationStatus()));
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a"));
        // A folder is merged, never replaced.
        copyInto({QStringLiteral("Photos")});
        QTRY_VERIFY(browser.question().value(QStringLiteral("isFolder")).toBool());
        browser.answer(QStringLiteral("replace"),false);
        QTRY_VERIFY(!browser.working());
        QCOMPARE(read(QStringLiteral("dst/Photos/x.txt")),QByteArray("x"));
        QCOMPARE(read(QStringLiteral("dst/Photos/y.txt")),QByteArray("y"));
        QGuiApplication::clipboard()->clear();
    }
    // Open With lists the applications for the file's kind, the default first,
    // and opens without changing anything else; a file no application claims
    // asks for one.
    void openWith() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path());
        { QFile f(root.filePath(QStringLiteral("notes.txt"))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("text"); }
        { QFile f(root.filePath(QStringLiteral("blob.tetteunknown"))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(QByteArray("\x00\x01\x02\xff\xfe",5)); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        const QString notes=root.filePath(QStringLiteral("notes.txt"));
        const auto choices=browser.openWithChoices(notes);
        const auto suggested=choices.value(QStringLiteral("suggested")).toList();
        if(suggested.isEmpty())QSKIP("No application here opens text");
        QCOMPARE(choices.value(QStringLiteral("name")).toString(),QStringLiteral("notes.txt"));
        QVERIFY(!choices.value(QStringLiteral("kind")).toString().isEmpty());
        QVERIFY(suggested.first().toMap().value(QStringLiteral("isDefault")).toBool());
        QVERIFY(browser.allApplications().size()>=suggested.size());
        QVERIFY(browser.openWithChoices(root.path()).isEmpty());
        const auto before=KApplicationTrader::preferredService(QStringLiteral("text/plain"))->storageId();
        const auto pick=suggested.last().toMap().value(QStringLiteral("id")).toString();
        QSignalSpy launches(&browser,&FileBrowser::openWithRequested);
        browser.openWith(notes,pick,false);
        QCOMPARE(launches.count(),1);
        QCOMPARE(launches[0][0].toUrl(),QUrl::fromLocalFile(notes)); QCOMPARE(launches[0][1].toString(),pick);
        QVERIFY(browser.opening()); browser.finishOpen(QString());
        QCOMPARE(KApplicationTrader::preferredService(QStringLiteral("text/plain"))->storageId(),before);
        // A file nothing claims asks instead of failing.
        if(KApplicationTrader::preferredService(QStringLiteral("application/octet-stream")))QSKIP("Something here claims unknown files");
        QSignalSpy needed(&browser,&FileBrowser::applicationChoiceNeeded);
        QSignalSpy opens(&browser,&FileBrowser::openRequested);
        browser.setSelectedPath(root.filePath(QStringLiteral("blob.tetteunknown"))); browser.openSelected();
        QCOMPARE(needed.count(),1); QCOMPARE(opens.count(),0); QVERIFY(!browser.opening());
        QCOMPARE(browser.openWithChoices(root.filePath(QStringLiteral("blob.tetteunknown"))).value(QStringLiteral("hasDefault")).toBool(),false);
    }
    // A program asks before it first runs and runs from then on; a script
    // opens in its application, runnable or not.
    void runProgram() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QDir root(dir.path());
        const QString program=root.filePath(QStringLiteral("Example.AppImage"));
        const QString compiled=QStandardPaths::findExecutable(QStringLiteral("true"));
        if(compiled.isEmpty())QSKIP("No compiled program here to copy");
        QVERIFY(QFile::copy(compiled,program));
        QFile(program).setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ReadGroup|QFileDevice::ReadOther);
        const QString script=root.filePath(QStringLiteral("run.sh"));
        { QFile f(script); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("#!/bin/sh\necho hi\n"); }
        QFile(script).setPermissions(QFile(script).permissions()|QFileDevice::ExeOwner);
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QSignalSpy asked(&browser,&FileBrowser::runQuestionNeeded);
        QSignalSpy runs(&browser,&FileBrowser::runRequested);
        QSignalSpy opens(&browser,&FileBrowser::openRequested);
        browser.setSelectedPath(program); browser.openSelected();
        QCOMPARE(asked.count(),1); QCOMPARE(asked[0][0].toString(),program);
        QCOMPARE(runs.count(),0); QCOMPARE(opens.count(),0); QVERIFY(!browser.opening());
        QVERIFY(!QFileInfo(program).isExecutable());
        browser.runProgram(program);
        QVERIFY(QFileInfo(program).isExecutable());
        QCOMPARE(runs.count(),1); QCOMPARE(runs[0][0].toString(),program);
        QVERIFY(browser.opening()); browser.finishOpen(QString());
        // Runnable now, it runs without asking again.
        browser.refresh(); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(program); browser.openSelected();
        QCOMPARE(asked.count(),1); QCOMPARE(runs.count(),2); browser.finishOpen(QString());
        // A script is never run from Files.
        browser.setSelectedPath(script); browser.openSelected();
        QCOMPARE(asked.count(),1); QCOMPARE(runs.count(),2);
    }
    // The checks below write to Trash, Ark's settings or the default
    // applications; tests/verify-files-sealed.sh runs them in a throwaway home.
    void openWithAlways() {
        if(!qEnvironmentVariableIsSet("TETTE_SEALED"))QSKIP("Run by tests/verify-files-sealed.sh with a throwaway home");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        const QString notes=QDir(dir.path()).filePath(QStringLiteral("notes.txt"));
        { QFile f(notes); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("text"); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        const auto suggested=browser.openWithChoices(notes).value(QStringLiteral("suggested")).toList();
        if(suggested.size()<2)QSKIP("Fewer than two applications open text here");
        const auto pick=suggested.last().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(KApplicationTrader::preferredService(QStringLiteral("text/plain"))->storageId()!=pick);
        browser.openWith(notes,pick,true); browser.finishOpen(QString());
        QTRY_COMPARE(KApplicationTrader::preferredService(QStringLiteral("text/plain"))->storageId(),pick);
        QTRY_VERIFY(browser.openWithChoices(notes).value(QStringLiteral("suggested")).toList().first().toMap().value(QStringLiteral("id"))==pick);
    }
    // The drives beside the places, on Solid's stand-in hardware: a built-in
    // drive, a USB stick, one hidden in Dolphin and one the system ignores.
    void drives() {
        if(qEnvironmentVariableIsEmpty("SOLID_FAKEHW"))QSKIP("Run by tests/verify-files-sealed.sh on Solid's stand-in hardware");
        const QString mount=qEnvironmentVariable("TETTE_FAKE_STICK"), stick=QStringLiteral("/org/kde/solid/fakehw/volume_stick");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        {
            QFile places(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+QStringLiteral("/user-places.xbel"));
            QVERIFY(places.open(QIODevice::WriteOnly));
            places.write("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE xbel>\n<xbel><separator><info><metadata owner=\"http://www.kde.org\">"
                         "<UDI>/org/kde/solid/fakehw/volume_hidden</UDI><IsHidden>true</IsHidden></metadata></info></separator></xbel>\n");
        }
        const auto place=[](const FileBrowser &browser,const QString &label) {
            for(const auto &p:browser.places()) if(p.toMap().value(QStringLiteral("label"))==label)return p.toMap();
            return QVariantMap{};
        };
        const auto drives=[](const FileBrowser &browser) {
            QStringList labels;
            for(const auto &p:browser.places()) if(p.toMap().contains(QStringLiteral("drive")))labels.append(p.toMap().value(QStringLiteral("label")).toString());
            return labels;
        };
        const auto hardware=[](const QString &method) {
            auto call=QDBusMessage::createMethodCall(QDBusConnection::sessionBus().baseService(),QStringLiteral("/org/kde/solid/fakehw"),QString(),method);
            call.setArguments({QStringLiteral("/org/kde/solid/fakehw/volume_stick")});
            QVERIFY(QDBusConnection::sessionBus().call(call).type()!=QDBusMessage::ErrorMessage);
        };
        FileDevices devices; FileBrowser browser; browser.setDevices(&devices);
        browser.navigate(QDir::homePath()); browser.open(); QTRY_VERIFY(!browser.busy());
        // The system's own root is Home and the places, not a drive; the
        // stick follows the places, under their rule.
        QCOMPARE(drives(browser),QStringList({QStringLiteral("STICK")}));
        QVERIFY(place(browser,QStringLiteral("ROOTFS")).isEmpty());
        // The one Dolphin hides waits hidden in the list of every row, and
        // shows in Files alone once the person shows it; hidden again, it goes.
        const auto every=[](const FileBrowser &browser,const QString &label) {
            for(const auto &p:browser.everyRow()) if(p.toMap().value(QStringLiteral("label"))==label)return p.toMap();
            return QVariantMap{};
        };
        QVERIFY(every(browser,QStringLiteral("HIDDEN")).value(QStringLiteral("hidden")).toBool());
        QVERIFY(every(browser,QStringLiteral("HIDDEN")).value(QStringLiteral("canHide")).toBool());
        const auto hiddenKey=every(browser,QStringLiteral("HIDDEN")).value(QStringLiteral("key")).toString();
        browser.setRowHidden(hiddenKey,false);
        QTRY_VERIFY(drives(browser).contains(QStringLiteral("HIDDEN")));
        QCOMPARE(drives(browser).size(),2);
        // The drives fold to their line and open again.
        QVERIFY(browser.drivesGrouped());
        browser.setGroupFolded(QStringLiteral("drives"),true);
        QCOMPARE(drives(browser),QStringList());
        browser.setGroupFolded(QStringLiteral("drives"),false);
        browser.setRowHidden(hiddenKey,true);
        QTRY_COMPARE(drives(browser),QStringList({QStringLiteral("STICK")}));
        QCOMPARE(place(browser,QStringLiteral("STICK")).value(QStringLiteral("section")).toString(),QStringLiteral("drives"));
        QVERIFY(!place(browser,QStringLiteral("STICK")).value(QStringLiteral("mounted")).toBool());
        QVERIFY(!place(browser,QStringLiteral("STICK")).value(QStringLiteral("canEject")).toBool());
        // A tap on a drive not mounted mounts it and shows it.
        browser.openDrive(stick);
        QTRY_COMPARE(browser.path(),mount);
        QVERIFY(place(browser,QStringLiteral("STICK")).value(QStringLiteral("canEject")).toBool());
        QTRY_VERIFY(!browser.busy());
        // Eject waits for a copy into the drive, says so on the row, then goes.
        const QString arriving=dir.filePath(QStringLiteral("arriving.txt"));
        { QFile f(arriving); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("original"); }
        browser.copyIncoming({QUrl::fromLocalFile(arriving)},mount);
        QVERIFY(browser.working());
        const auto copy=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
        browser.suspendOperation(copy);
        browser.ejectDrive(stick);
        QCOMPARE(place(browser,QStringLiteral("STICK")).value(QStringLiteral("note")).toString(),QStringLiteral("Ejects when done"));
        QVERIFY(place(browser,QStringLiteral("STICK")).value(QStringLiteral("busy")).toBool());
        browser.openDrive(stick); browser.ejectDrive(stick); // both wait too
        QTest::qWait(200);
        QVERIFY(place(browser,QStringLiteral("STICK")).value(QStringLiteral("mounted")).toBool());
        browser.resumeOperation(copy);
        QTRY_VERIFY(!browser.working());
        QVERIFY(QFile::exists(QDir(mount).filePath(QStringLiteral("arriving.txt"))));
        // Ejected, the tab that showed it goes Home.
        QTRY_VERIFY(!place(browser,QStringLiteral("STICK")).value(QStringLiteral("mounted")).toBool());
        QTRY_COMPARE(browser.path(),QDir::homePath());
        QTRY_COMPARE(browser.operationStatus(),QStringLiteral("“STICK” can be unplugged."));
        QCOMPARE(place(browser,QStringLiteral("STICK")).value(QStringLiteral("note")).toString(),QString());
        // Opened again in two tabs, then pulled out: both go Home, and it leaves the list.
        browser.openDrive(stick); QTRY_COMPARE(browser.path(),mount);
        browser.addTab(); browser.navigate(QDir::homePath()); browser.searchInside(QStringLiteral("x"));
        QCOMPARE(browser.currentTab(),1);
        browser.selectTab(0); QCOMPARE(browser.path(),mount);
        browser.searchInside(QStringLiteral("arriving"));
        hardware(QStringLiteral("unplug"));
        QTRY_COMPARE(drives(browser),QStringList());
        QTRY_COMPARE(browser.path(),QDir::homePath());
        browser.selectTab(1); QVERIFY(browser.path().startsWith(QStringLiteral("filenamesearch:"))); // searching Home, not the drive
        // Plugged back in, it returns.
        hardware(QStringLiteral("plug"));
        QTRY_COMPARE(drives(browser),QStringList({QStringLiteral("STICK")}));
    }
    // Phones beside the drives: one by cable, on Solid's stand-in hardware and
    // a stand-in kio-fuse, and one through a stand-in KDE Connect.
    void phones() {
        if(qEnvironmentVariableIsEmpty("SOLID_FAKEHW"))QSKIP("Run by tests/verify-files-sealed.sh on Solid's stand-in hardware");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        // KDE Connect's mount is also a network share on the stand-in hardware.
        const QString cabled=dir.filePath(QStringLiteral("cabled")), wireless=qEnvironmentVariable("TETTE_FAKE_PHONE_MOUNT"),
            storage=wireless+QStringLiteral("/storage/emulated/0"), tools=dir.filePath(QStringLiteral("bin")), phone=QStringLiteral("/org/kde/solid/fakehw/phone");
        for(const auto &p:{cabled,storage,tools})QVERIFY(QDir().mkpath(p));
        const auto place=[](const FileBrowser &browser,const QString &label) {
            for(const auto &p:browser.places()) if(p.toMap().value(QStringLiteral("label"))==label)return p.toMap();
            return QVariantMap{};
        };
        const auto listed=[&place](const FileBrowser &browser,const QString &label) { return !place(browser,label).isEmpty(); };
        auto fakes=QDBusConnection::connectToBus(QDBusConnection::SessionBus,QStringLiteral("fakes"));
        FakeFuse fuse; fuse.folder=cabled;
        QVERIFY(fakes.registerObject(QStringLiteral("/org/kde/KIOFuse"),&fuse,QDBusConnection::ExportAllSlots));
        QVERIFY(fakes.registerService(QStringLiteral("org.kde.KIOFuse")));
        FileDevices devices; FileBrowser browser; browser.setDevices(&devices);
        browser.navigate(QDir::homePath()); browser.open(); QTRY_VERIFY(!browser.busy());

        // By cable: with the plugged-in drives, opened through kio-fuse, never ejected.
        QTRY_VERIFY(listed(browser,QStringLiteral("PHONE")));
        QVERIFY(listed(browser,QStringLiteral("SHARE"))); // a mount alone is a share like any other
        QVERIFY(!place(browser,QStringLiteral("PHONE")).value(QStringLiteral("mounted")).toBool());
        QCOMPARE(browser.phoneForAddress(QUrl(QStringLiteral("mtp:udi=")+phone+QStringLiteral("/"))),phone);
        QVERIFY(browser.phoneForAddress(QUrl(QStringLiteral("mtp:udi=/org/kde/solid/fakehw/other"))).isEmpty());
        browser.openDrive(phone);
        QTRY_COMPARE(browser.path(),cabled);
        QCOMPARE(fuse.asked,QStringList({QStringLiteral("mtp:udi=")+phone}));
        QVERIFY(place(browser,QStringLiteral("PHONE")).value(QStringLiteral("mounted")).toBool());
        QVERIFY(!place(browser,QStringLiteral("PHONE")).value(QStringLiteral("canEject")).toBool());
        // Unplugged, the tab showing it goes Home and it leaves the list.
        auto unplug=QDBusMessage::createMethodCall(QDBusConnection::sessionBus().baseService(),QStringLiteral("/org/kde/solid/fakehw"),QString(),QStringLiteral("unplug"));
        unplug.setArguments({phone});
        QVERIFY(QDBusConnection::sessionBus().call(unplug).type()!=QDBusMessage::ErrorMessage);
        QTRY_COMPARE(browser.path(),QDir::homePath());
        QTRY_VERIFY(!listed(browser,QStringLiteral("PHONE")));

        // Through KDE Connect: listed once its daemon runs and the phone shares its files.
        FakeConnectDaemon daemon; daemon.reachable={QStringLiteral("abc")};
        FakeConnectDevice connected; FakeConnectFiles files; files.folder=wireless;
        QVERIFY(fakes.registerObject(QStringLiteral("/modules/kdeconnect"),&daemon,QDBusConnection::ExportAllSlots|QDBusConnection::ExportAllSignals));
        QVERIFY(fakes.registerObject(QStringLiteral("/modules/kdeconnect/devices/abc"),&connected,QDBusConnection::ExportAllProperties));
        QVERIFY(fakes.registerObject(QStringLiteral("/modules/kdeconnect/devices/abc/sftp"),&files,QDBusConnection::ExportAllSlots|QDBusConnection::ExportAllSignals));
        QVERIFY(fakes.registerService(QStringLiteral("org.kde.kdeconnect")));
        QTRY_VERIFY(listed(browser,QStringLiteral("Pixel")));
        // Listed once: the network share KDE Connect mounts it on leaves the drives.
        QTRY_VERIFY(!listed(browser,QStringLiteral("SHARE")));
        const QString id=QStringLiteral("kdeconnect:abc");
        // Without sshfs on this computer, Files says what it needs.
        const auto path=qgetenv("PATH");
        qputenv("PATH",tools.toLocal8Bit());
        browser.openDrive(id);
        QTRY_COMPARE(browser.error(),QStringLiteral("Files needs sshfs to open “Pixel” over Wi-Fi."));
        { QFile sshfs(QDir(tools).filePath(QStringLiteral("sshfs"))); QVERIFY(sshfs.open(QIODevice::WriteOnly)); sshfs.setPermissions(QFile::ReadOwner|QFile::ExeOwner); }
        // A phone that has not let KDE Connect reach its files says so.
        files.error=QStringLiteral("Permissions missing: filesystem access");
        browser.openDrive(id);
        QTRY_COMPARE(browser.error(),QStringLiteral("Allow KDE Connect on “Pixel” to reach its files, then open it again."));
        QCOMPARE(browser.path(),QDir::homePath());
        // Allowed, it opens at the storage it shares, not the mount above it,
        // which the phone does not let be read.
        files.error.clear();
        browser.openDrive(id);
        QTRY_COMPARE(browser.path(),storage);
        QVERIFY(browser.error().isEmpty());
        QTRY_VERIFY(place(browser,QStringLiteral("Pixel")).value(QStringLiteral("mounted")).toBool());
        QVERIFY(!place(browser,QStringLiteral("Pixel")).value(QStringLiteral("canEject")).toBool());
        qputenv("PATH",path);
        // Taken out of reach, KDE Connect unmounts it: the tab goes Home.
        files.up=false; Q_EMIT files.unmounted();
        QTRY_COMPARE(browser.path(),QDir::homePath());
        daemon.reachable.clear(); Q_EMIT daemon.deviceVisibilityChanged(QStringLiteral("abc"),false);
        QTRY_VERIFY(!listed(browser,QStringLiteral("Pixel")));
    }
    // Files answers for folders of every kind: KDE hands it any address, a
    // local one as a path, not a download of the folder.
    void fileManagerEntry() {
        const KService service(QStringLiteral(FILES_DESKTOP));
        QVERIFY(service.isValid());
        QVERIFY(service.hasMimeType(QStringLiteral("inode/directory")));
        QCOMPARE(service.exec(),QStringLiteral("tettegouche --folder %u"));
        const auto protocols=KIO::DesktopExecParser::supportedProtocols(service);
        for(const auto &address:{QStringLiteral("trash:/"),QStringLiteral("mtp:/"),QStringLiteral("smb://nas/share"),QStringLiteral("recentlyused:/")})
            QVERIFY2(KIO::DesktopExecParser::isProtocolInSupportedList(QUrl(address),protocols),qPrintable(address));
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QFile source(QStringLiteral(FILES_DESKTOP)); QVERIFY(source.open(QIODevice::ReadOnly));
        const QString copy=dir.filePath(QStringLiteral("files.desktop"));
        { QFile f(copy); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(source.readAll().replace("Exec=tettegouche","Exec=true")); }
        const KService standIn(copy);
        const auto arguments=[&standIn](const QUrl &url) { KIO::DesktopExecParser parser(standIn,{url}); return parser.resultingArguments().mid(1); };
        QCOMPARE(arguments(QUrl::fromLocalFile(dir.path())),QStringList({QStringLiteral("--folder"),dir.path()}));
        QCOMPARE(arguments(QUrl(QStringLiteral("trash:/"))),QStringList({QStringLiteral("--folder"),QStringLiteral("trash:/")}));
    }
    void emptyTrash() {
        if(!qgetenv("XDG_DATA_HOME").contains("tette-trash-test."))QSKIP("Requires isolated tette-trash-test.* data directory on the home filesystem");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path());
        for(const auto &n:{QStringLiteral("one.txt"),QStringLiteral("two.txt")}) { QFile f(root.filePath(n)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(QByteArray(2048,'x')); }
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QSignalSpy counted(&browser,&FileBrowser::trashChanged);
        browser.checkTrash(); QTRY_VERIFY(counted.count()>=2);
        const int before=browser.trashItems();
        browser.selectPaths({root.filePath(QStringLiteral("one.txt")),root.filePath(QStringLiteral("two.txt"))});
        browser.trashSelected(); QTRY_VERIFY(!browser.working());
        QVERIFY(browser.canRestoreTrash());
        counted.clear(); browser.checkTrash(); QTRY_VERIFY(counted.count()>=2);
        QCOMPARE(browser.trashItems(),before+2);
        QVERIFY(!browser.trashSize().isEmpty());
        browser.emptyTrash(); QTRY_VERIFY(!browser.working());
        QCOMPARE(browser.operationStatus(),QStringLiteral("Done"));
        QCOMPARE(browser.trashItems(),0);
        QVERIFY(!browser.canRestoreTrash());
        counted.clear(); browser.checkTrash(); QTRY_VERIFY(counted.count()>=2);
        QCOMPARE(browser.trashItems(),0);
        QVERIFY(QDir(qEnvironmentVariable("XDG_DATA_HOME")+QStringLiteral("/Trash/files")).isEmpty());
    }
    void compressAndExtract() {
        if(!qEnvironmentVariableIsSet("TETTE_SEALED"))QSKIP("Run by tests/verify-files-sealed.sh with a throwaway home");
        if(QStandardPaths::findExecutable(QStringLiteral("ark")).isEmpty())QSKIP("Ark is not installed here");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("Photos")));
        const auto write=[&root](const QString &name,const QByteArray &text){ QFile f(root.filePath(name)); return f.open(QIODevice::WriteOnly) && f.write(text)==text.size(); };
        QVERIFY(write(QStringLiteral("notes.txt"),"one")); QVERIFY(write(QStringLiteral("plan.txt"),"two")); QVERIFY(write(QStringLiteral("Photos/a.txt"),"three"));
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        // One item becomes its own zip.
        browser.selectPaths({root.filePath(QStringLiteral("notes.txt"))});
        QVERIFY(browser.canCompress()); QVERIFY(!browser.canExtract());
        browser.compressSelected();
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(root.filePath(QStringLiteral("notes.zip"))),30000);
        // When Ark ends, the line says what it made, which is chosen.
        QTRY_COMPARE_WITH_TIMEOUT(browser.operationStatus(),QStringLiteral("Made “notes.zip”"),30000);
        QCOMPARE(browser.selectedPath(),root.filePath(QStringLiteral("notes.zip")));
        // Several become Archive.zip beside them.
        browser.selectPaths({root.filePath(QStringLiteral("notes.txt")),root.filePath(QStringLiteral("plan.txt")),root.filePath(QStringLiteral("Photos"))});
        browser.compressSelected();
        const QString archive=root.filePath(QStringLiteral("Archive.zip"));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(archive),30000);
        // Extracting several entries gives them a folder of their own.
        QTRY_VERIFY_WITH_TIMEOUT(!entryNamed(browser,QStringLiteral("Archive.zip")).isEmpty(),10000);
        browser.selectPaths({archive});
        QVERIFY(browser.canExtract());
        browser.extractSelected();
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(root.filePath(QStringLiteral("Archive/Photos/a.txt"))),30000);
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(root.filePath(QStringLiteral("Archive/plan.txt"))),10000);
        QFile plan(root.filePath(QStringLiteral("Archive/plan.txt"))); QVERIFY(plan.open(QIODevice::ReadOnly)); QCOMPARE(plan.readAll(),QByteArray("two"));
    }
    // A copy of several that meets a file it cannot read skips it, carries
    // the rest, and ends saying what was left behind, to Files and to Ambient.
    void unreadableFileIsSkipped() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("TetteTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Files"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("source")));
        QVERIFY(root.mkdir(QStringLiteral("destination")));
        const QString source=root.filePath(QStringLiteral("source"));
        const QString dest=root.filePath(QStringLiteral("destination"));
        for (const auto &name:{QStringLiteral("a.txt"),QStringLiteral("b.txt"),QStringLiteral("c.txt")}) {
            QFile file(QDir(source).filePath(name)); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("data");
        }
        const QString unreadable=QDir(source).filePath(QStringLiteral("b.txt"));
        QVERIFY(QFile::setPermissions(unreadable, QFileDevice::Permissions{}));
        const auto restore = qScopeGuard([&] { QFile::setPermissions(unreadable, QFileDevice::ReadOwner | QFileDevice::WriteOwner); });
        FileBrowser browser; browser.navigate(source); QTRY_VERIFY(!browser.busy());
        browser.selectAll();
        QCOMPARE(browser.selectedPaths().size(),3);
        browser.copySelected();
        browser.navigate(dest); QTRY_VERIFY(!browser.busy());
        browser.paste();
        QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),5000);
        QVERIFY(QFile::exists(QDir(dest).filePath(QStringLiteral("a.txt"))));
        QVERIFY(QFile::exists(QDir(dest).filePath(QStringLiteral("c.txt"))));
        QVERIFY(!QFile::exists(QDir(dest).filePath(QStringLiteral("b.txt"))));
        QVERIFY2(browser.operationStatus().startsWith(QStringLiteral("Done, except one item: ")),
                 qPrintable(browser.operationStatus()));
        QVERIFY(browser.error().contains(QStringLiteral("b.txt")));
        bool told=false;
        for (const auto &row : browser.activitySnapshot())
            if (row.toMap().value(QStringLiteral("state")) == QStringLiteral("failed")) {
                told=true;
                QVERIFY(row.toMap().value(QStringLiteral("partial")).toBool());
            }
        QVERIFY(told);
    }

    // The file it cannot read may be the last one to go; it is still one of
    // several, so it is skipped and the copy ends done.
    void unreadableLastFileIsSkipped() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("TetteTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Files"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("source")));
        QVERIFY(root.mkdir(QStringLiteral("destination")));
        const QString source=root.filePath(QStringLiteral("source"));
        const QString dest=root.filePath(QStringLiteral("destination"));
        for (const auto &name:{QStringLiteral("a.txt"),QStringLiteral("z.txt")}) {
            QFile file(QDir(source).filePath(name)); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("data");
        }
        const QString unreadable=QDir(source).filePath(QStringLiteral("z.txt"));
        QVERIFY(QFile::setPermissions(unreadable, QFileDevice::Permissions{}));
        const auto restore = qScopeGuard([&] { QFile::setPermissions(unreadable, QFileDevice::ReadOwner | QFileDevice::WriteOwner); });
        FileBrowser browser; browser.navigate(source); QTRY_VERIFY(!browser.busy());
        browser.selectPaths({QDir(source).filePath(QStringLiteral("a.txt")),unreadable});
        browser.copySelected();
        browser.navigate(dest); QTRY_VERIFY(!browser.busy());
        browser.paste();
        QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),5000);
        QVERIFY(QFile::exists(QDir(dest).filePath(QStringLiteral("a.txt"))));
        QVERIFY(!QFile::exists(QDir(dest).filePath(QStringLiteral("z.txt"))));
        QVERIFY2(browser.operationStatus().startsWith(QStringLiteral("Done, except one item: ")),
                 qPrintable(browser.operationStatus()));
    }

    // A place that cannot be opened says why in plain words and is not
    // offered new folders or pastes; nor is a folder that cannot be written.
    void placesThatCannotBeOpened() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("TetteTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Files"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("locked")));
        QVERIFY(root.mkdir(QStringLiteral("read-only")));
        QVERIFY(root.mkdir(QStringLiteral("open")));
        const QString locked=dir.filePath(QStringLiteral("locked"));
        const QString readOnly=dir.filePath(QStringLiteral("read-only"));
        QVERIFY(QFile::setPermissions(locked, QFileDevice::Permissions{}));
        QVERIFY(QFile::setPermissions(readOnly, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const auto restore = qScopeGuard([&] {
            QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            QFile::setPermissions(readOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        });
        FileBrowser browser;
        browser.open();
        browser.navigate(dir.filePath(QStringLiteral("open")));
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY(!browser.listingFailed());
        QVERIFY(browser.canWrite());
        // A folder just gone to is never asked before it has answered.
        QList<bool> asked;
        const auto watching = connect(&browser, &FileBrowser::selectionChanged, this, [&] { asked.append(browser.canWrite()); });
        browser.navigate(dir.path());
        QVERIFY(!asked.isEmpty() && !asked.contains(true));
        disconnect(watching);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY(browser.canWrite());
        // Refreshed as files arrive, it still ends up with every one of them.
        for (const auto &name : {QStringLiteral("one.txt"), QStringLiteral("two.txt"), QStringLiteral("three.txt")}) {
            QFile made(dir.filePath(name));
            QVERIFY(made.open(QIODevice::WriteOnly));
            made.close();
            browser.refresh();
        }
        const auto arrived=[&browser] {
            const auto entries=browser.entries();
            return std::count_if(entries.cbegin(),entries.cend(),[](const QVariant &e) {
                return e.toMap().value(QStringLiteral("path")).toString().endsWith(QLatin1String(".txt")); });
        };
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy() && arrived()==3,5000);
        // A folder is known by its path though what is typed leaves it out.
        browser.setFilter(QStringLiteral("nothing like it"));
        QVERIFY(browser.folderHere(dir.filePath(QStringLiteral("open"))));
        QVERIFY(!browser.folderHere(dir.filePath(QStringLiteral("not here"))));
        browser.setFilter({});
        browser.navigate(locked);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY(browser.listingFailed());
        QVERIFY(!browser.canWrite());
        QCOMPARE(browser.error(), QStringLiteral("You don't have permission to open “locked”."));
        // Refreshed, it still says why, never that the folder is empty.
        browser.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QTest::qWait(100);
        QVERIFY(browser.listingFailed());
        // So does a second Files opened there beside it, on the tab it saved.
        FileBrowser beside;
        QCOMPARE(beside.path(), locked);
        beside.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(beside.listingFailed(),5000);
        QCOMPARE(beside.error(), browser.error());
        browser.navigate(readOnly);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY(!browser.listingFailed());
        QVERIFY(!browser.canWrite());
        browser.navigate(dir.filePath(QStringLiteral("gone")));
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY(browser.listingFailed());
        QCOMPARE(browser.error(), QStringLiteral("“gone” isn't there any more."));
        browser.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QTest::qWait(100);
        QVERIFY(browser.listingFailed());
        QVERIFY(!browser.canWrite());
    }


    // Run by tests/verify-words.sh with test catalogs that mark every phrase
    // "xx…xx": every word Files draws comes from the launcher's catalog, and
    // the panel widget's catalog answers by the name its QML asks for.
    void wordsComeFromTheCatalogs() {
        if(!qEnvironmentVariableIsSet("TETTE_WORDS_SEALED"))QSKIP("Run by tests/verify-words.sh with marking test catalogs");
        const auto marked=[](const QString &s){ return s.startsWith(QStringLiteral("xx")) && s.endsWith(QStringLiteral("xx")); };
        QVERIFY2(marked(i18n("Home")),qPrintable(i18n("Home")));
        const char *widget="plasma_applet_co.goodinput.tettegouche";
        QVERIFY2(marked(i18nd(widget,"Open in Files")),qPrintable(i18nd(widget,"Open in Files")));
        QQmlEngine engine; QQmlComponent asks(&engine);
        asks.setData(QByteArrayLiteral("import QtQml\nimport org.kde.ki18n\nKI18nContext {\n"
            "translationDomain: \"plasma_applet_co.goodinput.tettegouche\"\nproperty string said: i18n(\"Open in Files\")\n}"),QUrl());
        std::unique_ptr<QObject> context(asks.create());
        QVERIFY2(context,qPrintable(asks.errorString()));
        QVERIFY2(marked(context->property("said").toString()),qPrintable(context->property("said").toString()));

        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("Folder")));
        { QFile f(root.filePath(QStringLiteral("note.txt"))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("test"); }
        FileBrowser browser; QQuickView view; showPane(view,browser);
        QCOMPARE(view.status(),QQuickView::Ready);
        browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QTRY_VERIFY(findItem(view.rootObject(),QStringLiteral("files-scroll")));
        // What may show unmarked: what is on disk, by name or size, and drives.
        QStringList named=dir.path().split(QLatin1Char('/'),Qt::SkipEmptyParts);
        named<<QStringLiteral("Folder")<<QStringLiteral("note.txt")<<QLocale().formattedDataSize(4)<<dir.path();
        for(const auto &place:browser.places()) named<<place.toMap().value(QStringLiteral("label")).toString();
        // The folder's own path, as "Add this folder" spells it under itself.
        QStringList crumbs;
        for(const auto &crumb:browser.crumbs()) crumbs<<crumb.toMap().value(QStringLiteral("label")).toString();
        named<<crumbs.join(QStringLiteral(" › "));
        int checked=0; QStringList unmarked;
        for(auto *object:view.rootObject()->findChildren<QObject*>()) {
            for(const char *property:{"text","placeholderText","title","action"}) {
                const auto value=object->property(property);
                if(value.typeId()!=QMetaType::QString)continue;
                const auto text=value.toString();
                if(!text.contains(QRegularExpression(QStringLiteral("[A-Za-z]{2,}"))))continue;
                ++checked;
                if(!marked(text) && !named.contains(text))unmarked<<QStringLiteral("%1.%2: %3").arg(QString::fromLatin1(object->metaObject()->className()),QString::fromLatin1(property),text);
            }
        }
        unmarked.removeDuplicates();
        qInfo()<<checked<<"words checked";
        QVERIFY(checked>50);
        QVERIFY2(unmarked.isEmpty(),qPrintable(unmarked.join(QLatin1Char('\n'))));
    }
    // The places are KDE's own: what Files adds, renames, hides or moves is
    // written where Dolphin and the Open dialogs read it, and read back.
    void placesKeptWithKde() {
        // The run's one data folder, without what another test kept there. A
        // folder of its own would stay with the Trash worker KIO reuses later.
        const auto forget=[]{ QFile::remove(PlaceBook::file()); };
        forget();
        const auto restore=qScopeGuard(forget);
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("Work")));
        const QString work=dir.path()+QStringLiteral("/Work");
        const auto byPath=[](const QVariantList &places,const QString &path) {
            for(const auto &place:places) if(place.toMap().value(QStringLiteral("path")).toString()==path)return place.toMap();
            return QVariantMap{};
        };
        {
            PlaceBook book;
            // Before KDE has written its file, its standard places stand in.
            auto places=book.places();
            QVERIFY(!QFile::exists(PlaceBook::file()));
            QVERIFY(!byPath(places,QDir::homePath()).isEmpty());
            QVERIFY(!byPath(places,PlaceBook::trashLocation()).isEmpty());
            QVERIFY(book.add(work));
            QVERIFY(QFile::exists(PlaceBook::file()));
            QVERIFY(!book.add(work));
            QVERIFY(!book.add(dir.path()+QStringLiteral("/missing")));
            places=book.places();
            const auto added=places.last().toMap();
            QCOMPARE(added.value(QStringLiteral("path")).toString(),work);
            QCOMPARE(added.value(QStringLiteral("label")).toString(),QStringLiteral("Work"));
            QVERIFY(!added.value(QStringLiteral("system")).toBool());
            // The standard places were written before it, KDE's own.
            const auto home=byPath(places,QDir::homePath());
            QVERIFY(home.value(QStringLiteral("system")).toBool());
            book.rename(added.value(QStringLiteral("id")).toString(),QStringLiteral("Projects"));
            book.setHidden(home.value(QStringLiteral("id")).toString(),true);
            book.remove(home.value(QStringLiteral("id")).toString());
            QVERIFY(!byPath(book.places(),QDir::homePath()).isEmpty());
            places=book.places();
            book.move(byPath(places,work).value(QStringLiteral("id")).toString(),places.first().toMap().value(QStringLiteral("id")).toString());
            QCOMPARE(book.places().first().toMap().value(QStringLiteral("path")).toString(),work);
        }
        {
            // Read again, as Dolphin would read it.
            PlaceBook other;
            const auto places=other.places();
            QCOMPARE(places.first().toMap().value(QStringLiteral("label")).toString(),QStringLiteral("Projects"));
            QVERIFY(byPath(places,QDir::homePath()).value(QStringLiteral("hidden")).toBool());
            other.remove(byPath(places,work).value(QStringLiteral("id")).toString());
            QVERIFY(byPath(other.places(),work).isEmpty());
        }
        {
            // Files shows Recent, then the places that are not hidden; Home
            // shows though KDE's list hides it, and can't be hidden.
            QSettings::setDefaultFormat(QSettings::IniFormat);
            QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
            FileBrowser browser;
            browser.open();
            QVERIFY(!byPath(browser.places(),QDir::homePath()).isEmpty());
            QVERIFY(byPath(browser.everyPlace(),QDir::homePath()).value(QStringLiteral("hidden")).toBool());
            const auto homeRow=byPath(browser.everyRow(),QDir::homePath());
            QVERIFY(!homeRow.value(QStringLiteral("hidden")).toBool());
            QVERIFY(!homeRow.value(QStringLiteral("canHide")).toBool());
            browser.setRowHidden(homeRow.value(QStringLiteral("key")).toString(),true);
            QVERIFY(!byPath(browser.places(),QDir::homePath()).isEmpty());
            QCOMPARE(browser.places().first().toMap().value(QStringLiteral("path")).toString(),QStringLiteral("recentlyused:/"));
            // Recent hides and shows again like any place, in Files' own list.
            QVERIFY(byPath(browser.everyRow(),QStringLiteral("recentlyused:/")).value(QStringLiteral("canHide")).toBool());
            browser.setRowHidden(QStringLiteral("recentlyused:/"),true);
            QTRY_VERIFY(byPath(browser.places(),QStringLiteral("recentlyused:/")).isEmpty());
            QVERIFY(byPath(browser.everyRow(),QStringLiteral("recentlyused:/")).value(QStringLiteral("hidden")).toBool());
            QVERIFY(PlaceBook().rowsHidden().value(QStringLiteral("recentlyused:/")).toBool());
            browser.setRowHidden(QStringLiteral("recentlyused:/"),false);
            QTRY_COMPARE(browser.places().first().toMap().value(QStringLiteral("path")).toString(),QStringLiteral("recentlyused:/"));
            // The places fold to their line, Home staying, and stay folded.
            browser.setGroupFolded(QStringLiteral("places"),true);
            QCOMPARE(browser.places().first().toMap().value(QStringLiteral("path")).toString(),QDir::homePath());
            for(const auto &row:browser.places().mid(1))
                QCOMPARE(row.toMap().value(QStringLiteral("section")).toString(),QStringLiteral("drives"));
            QVERIFY(FileBrowser().foldedGroups().contains(QStringLiteral("places")));
            browser.setGroupFolded(QStringLiteral("places"),false);
            QVERIFY(!FileBrowser().foldedGroups().contains(QStringLiteral("places")));
            QVERIFY(!browser.isPlace(work));
            browser.addPlace(QUrl::fromLocalFile(work).toString());
            QTRY_VERIFY(browser.isPlace(work));
            QCOMPARE(byPath(browser.places(),work).value(QStringLiteral("section")).toString(),QStringLiteral("places"));
            // Dragged to a width, the places keep one from 120 to 240; 0 fits the names.
            browser.setPlacesWidth(90); QCOMPARE(browser.placesWidth(),120);
            browser.setPlacesWidth(300); QCOMPARE(browser.placesWidth(),240);
            browser.setPlacesWidth(0); QCOMPARE(browser.placesWidth(),0);
            // Open until the person folds them, and folded the next time too.
            QVERIFY(!browser.placesFolded());
            browser.setPlacesFolded(true);
            QVERIFY(FileBrowser().placesFolded());
            browser.setPlacesFolded(false);
        }
        {
            // The whole side bar in the person's order: Recent among the
            // places, kept by KDE's file and seen by another window.
            FileBrowser browser, other;
            browser.open(); other.open();
            const auto keys=[](const FileBrowser &files) {
                QStringList result;
                for(const auto &place:files.places())result.append(place.toMap().value(QStringLiteral("key")).toString());
                return result;
            };
            auto expected=keys(browser);
            QCOMPARE(expected.first(),QStringLiteral("recentlyused:/"));
            browser.arrangePlace(QStringLiteral("recentlyused:/"),PlaceBook::trashLocation());
            expected.removeFirst();
            expected.insert(expected.indexOf(PlaceBook::trashLocation()),QStringLiteral("recentlyused:/"));
            QCOMPARE(keys(browser),expected);
            QTRY_COMPARE(keys(other),expected);
            // A place moves in KDE's own list with it.
            browser.arrangePlace(work,expected.first());
            expected.removeOne(work); expected.prepend(work);
            QCOMPARE(keys(browser),expected);
            const auto kept=PlaceBook().places();
            const auto at=[&kept](const QString &path) {
                for(int i=0;i<kept.size();++i) if(kept[i].toMap().value(QStringLiteral("path")).toString()==path)return i;
                return -1;
            };
            QVERIFY(at(work)>=0 && at(work)<at(expected[1]));
            // To the end, and an unknown row or spot changes nothing.
            browser.arrangePlace(work,QString());
            QCOMPARE(keys(browser).last(),work);
            expected=keys(browser);
            browser.arrangePlace(QStringLiteral("drive:none"),work);
            browser.arrangePlace(work,QStringLiteral("drive:none"));
            QCOMPARE(keys(browser),expected);
            // Two windows changed at once, neither having heard of the other's:
            // both changes stay.
            QTRY_COMPARE(keys(other),expected);
            browser.arrangePlace(work,expected.first());
            other.arrangePlace(QStringLiteral("recentlyused:/"),QString());
            expected.removeOne(work); expected.prepend(work);
            expected.removeOne(QStringLiteral("recentlyused:/")); expected.append(QStringLiteral("recentlyused:/"));
            QTRY_COMPARE(keys(other),expected);
            QTRY_COMPARE(keys(browser),expected);
            QTest::qWait(500);
            QCOMPARE(keys(browser),expected);
            { FileBrowser later; later.open(); QCOMPARE(keys(later),expected); }
            // Renamed in one window as the other moves it: found by its folder.
            const auto idIn=[](const FileBrowser &files,const QString &path) {
                for(const auto &place:files.everyPlace())if(place.toMap().value(QStringLiteral("path")).toString()==path)return place.toMap().value(QStringLiteral("id")).toString();
                return QString();
            };
            const auto stale=idIn(other,work);
            browser.arrangePlace(work,QString());
            other.renamePlace(stale,QStringLiteral("Jobs"));
            expected.removeOne(work); expected.append(work);
            QTRY_COMPARE(keys(browser),expected);
            QTRY_COMPARE(byPath(browser.places(),work).value(QStringLiteral("label")).toString(),QStringLiteral("Jobs"));
            // Home shows though KDE's list hides it.
            QVERIFY(!byPath(browser.places(),QDir::homePath()).isEmpty());
            // A folder in the list deleted from disk keeps its row and spot.
            QVERIFY(QDir(work).removeRecursively());
            browser.refresh();
            QTest::qWait(200);
            QCOMPARE(keys(browser),expected);
            QVERIFY(QDir().mkpath(work));
        }
        {
            const QString recent=QStringLiteral("recentlyused:/"), a=QStringLiteral("/a"), b=QStringLiteral("/b"), c=QStringLiteral("/c"),
                stick=QStringLiteral("drive:stick"), disk=QStringLiteral("drive:disk"), mount=QStringLiteral("mount:/mnt/x");
            const auto order=&FileBrowser::arrangedKeys;
            // Never arranged: Recent, KDE's places, then the drives.
            QCOMPARE(order({},{a,b},{recent,disk,stick}),(QStringList{recent,a,b,disk,stick}));
            // A drive not plugged in keeps its spot for when it is.
            QCOMPARE(order({stick,a,recent,b},{a,b},{recent}),(QStringList{stick,a,recent,b}));
            // Moved in Dolphin, the places change among themselves alone.
            QCOMPARE(order({a,stick,b,recent},{b,a},{recent,stick}),(QStringList{b,stick,a,recent}));
            // A new place follows the last place, a new drive the last drive.
            QCOMPARE(order({a,stick,b,recent},{a,b,c},{recent,stick,mount}),(QStringList{a,stick,mount,b,c,recent}));
            // A place removed leaves the rest where they were.
            QCOMPARE(order({a,stick,b,recent},{b},{recent,stick}),(QStringList{stick,b,recent}));
            // One pointed at another folder keeps its spot, first or last.
            QCOMPARE(order({a,stick,b,recent},{c,b},{recent,stick}),(QStringList{c,stick,b,recent}));
            QCOMPARE(order({a,stick,b,recent},{a,c},{recent,stick}),(QStringList{a,stick,c,recent}));
            // One removed and another added is not that.
            QCOMPARE(order({a,stick,b,recent},{b,c},{recent,stick}),(QStringList{stick,b,c,recent}));
            // Two drives of one name are told apart by their own numbers;
            // two with no number at all share a spot and stay together.
            const QString other=QStringLiteral("drive:other");
            QCOMPARE(order({other,a,stick,recent},{a},{recent,stick,other}),(QStringList{other,a,stick,recent}));
            QCOMPARE(order({stick,a,recent},{a},{recent,stick,stick}),(QStringList{stick,a,recent}));
        }
    }
    // What letting go over a folder does: the keys as everywhere in KDE, else
    // KDE's own setting, and the drive by the mount table alone.
    void dropChoices() {
        const QByteArray mounts=
            "26 1 0:25 /@ / rw shared:1 - btrfs /dev/nvme0n1p2 rw\n"
            "27 26 0:26 /@home /home rw shared:2 - btrfs /dev/nvme0n1p2 rw\n"
            "28 26 0:30 / /tmp rw shared:3 - tmpfs tmpfs rw\n"
            "29 26 0:31 / /run rw - tmpfs tmpfs rw\n"
            "30 29 8:1 / /run/media/me/My\\040Stick rw - exfat /dev/sda1 rw\n";
        const auto drive=[&mounts](const char *p){ return FileBrowser::driveOf(mounts,QString::fromLatin1(p)); };
        QCOMPARE(drive("/home/test/Documents"),QByteArray("/dev/nvme0n1p2"));
        QCOMPARE(drive("/opt/x"),drive("/home/test")); // two subvolumes, one drive
        QCOMPARE(drive("/run/media/me/My Stick/Trip"),QByteArray("/dev/sda1"));
        QVERIFY(drive("/tmp/a")!=drive("/run/a")); // two of memory's own
        QCOMPARE(drive("/run/media/me/My Stickers"),drive("/run/x"));
        QTemporaryDir dir; QVERIFY(dir.isValid());
        FileBrowser browser;
        const QStringList here{dir.filePath(QStringLiteral("a"))};
        const auto there=dir.filePath(QStringLiteral("b"));
        const auto action=[&](const QString &to,Qt::KeyboardModifiers keys){ return browser.dropChoice(here,to,keys).value(QStringLiteral("action")).toString(); };
        const auto set=[](const char *value) {
            KConfig config(QStringLiteral("kdeglobals")); config.group(QStringLiteral("KDE")).writeEntry("DndBehavior",value); config.sync();
        };
        for(const char *setting:{"AlwaysAsk","MoveIfSameDevice"}) {
            set(setting);
            const bool asks=QByteArray(setting)=="AlwaysAsk";
            QCOMPARE(action(there,Qt::NoModifier),asks ? QStringLiteral("ask") : QStringLiteral("move"));
            QCOMPARE(action(QStringLiteral("/proc"),Qt::NoModifier),asks ? QStringLiteral("ask") : QStringLiteral("copy"));
            QCOMPARE(action(there,Qt::ControlModifier),QStringLiteral("copy"));
            QCOMPARE(action(there,Qt::ShiftModifier),QStringLiteral("move"));
            QCOMPARE(action(there,Qt::ControlModifier|Qt::ShiftModifier),QStringLiteral("link"));
            QCOMPARE(action(PlaceBook::trashLocation(),Qt::ControlModifier),QStringLiteral("trash"));
        }
        QVERIFY(browser.dropChoice(here,QStringLiteral("/proc"),{}).value(QStringLiteral("otherDrive")).toBool());
        QVERIFY(!browser.dropChoice(here,there,{}).value(QStringLiteral("otherDrive")).toBool());
        set("AlwaysAsk");
    }
    // Moved, copied, linked, renamed and made, each is taken back; and nothing
    // newer than what Files did is overwritten or deleted on the way.
    void movesAndUndo() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        FileUndo::shared()->clear();
        const QDir root(dir.path());
        const auto at=[&root](const char *p){ return root.filePath(QString::fromUtf8(p)); };
        const auto put=[&](const char *p,const QByteArray &text){ QDir().mkpath(QFileInfo(at(p)).path()); QFile f(at(p)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(text); };
        const auto read=[&](const char *p){ QFile f(at(p)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)"); };
        const auto move=QStringLiteral("move"), copy=QStringLiteral("copy"), link=QStringLiteral("link");
        put("a.txt","a"); put("b.txt","b"); put("Trip/day1/map.txt","map"); put("Trip/list.txt","list"); put("dst/keep.txt","keep");
        QVERIFY(QFile::link(QStringLiteral("list.txt"),at("Trip/short")));
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy() && browser.entries().size()>=4);
        // Done, and the listing shows what the folder holds.
        const auto settle=[&]{
            QTRY_VERIFY(!browser.working()); QTRY_VERIFY(!browser.busy());
            QTRY_COMPARE([&]{ QStringList names; for(const auto &e:browser.entries())names.append(e.toMap().value(QStringLiteral("name")).toString()); names.sort(); return names; }(),
                [&]{ auto names=root.entryList(QDir::AllEntries|QDir::NoDotAndDotDot); names.sort(); return names; }());
        };
        const auto undo=[&]{ QVERIFY(browser.canUndo()); browser.undo(); QVERIFY(!browser.canUndo()); settle(); };
        QVERIFY(!browser.canUndo());
        const QDir trash(QString::fromLocal8Bit(qgetenv("XDG_DATA_HOME"))+QStringLiteral("/Trash/files"));
        const auto heldInTrash=[&trash]{ return trash.entryList(QDir::AllEntries|QDir::NoDotAndDotDot).size(); };
        const auto before=heldInTrash();

        // Two files and a folder, moved and moved back.
        browser.dropFiles({at("a.txt"),at("b.txt"),at("Trip")},at("dst"),move); settle();
        QVERIFY(!QFile::exists(at("a.txt")) && !QFile::exists(at("Trip")));
        QCOMPARE(read("dst/Trip/day1/map.txt"),QByteArray("map"));
        QCOMPARE(browser.undoText(),QStringLiteral("Undo moving 3 items"));
        undo();
        QCOMPARE(browser.operationStatus(),QStringLiteral("Undone"));
        QCOMPARE(read("a.txt"),QByteArray("a")); QCOMPARE(read("Trip/day1/map.txt"),QByteArray("map"));
        QCOMPARE(QDir(at("dst")).entryList(QDir::AllEntries|QDir::NoDotAndDotDot),QStringList{QStringLiteral("keep.txt")});
        QVERIFY(!browser.canUndo());

        // Into itself, or where it already is: nothing happens, and it says why.
        browser.dropFiles({at("Trip")},at("Trip"),move); QVERIFY(!browser.working());
        QCOMPARE(browser.error(),QStringLiteral("“Trip” can't go inside itself."));
        QVERIFY(QFile::exists(at("Trip/list.txt")));

        // Moved, and another file by that name made since: both stay, and once
        // the way is free it goes back.
        browser.dropFiles({at("a.txt")},at("dst"),move); settle();
        put("a.txt","newer"); settle();
        undo();
        QCOMPARE(read("a.txt"),QByteArray("newer")); QCOMPARE(read("dst/a.txt"),QByteArray("a"));
        QVERIFY2(browser.error().contains(QStringLiteral("another “a.txt”")),qPrintable(browser.error()));
        QVERIFY(browser.canUndo());
        QVERIFY(QFile::remove(at("a.txt"))); settle();
        undo();
        QCOMPARE(read("a.txt"),QByteArray("a")); QVERIFY(!QFile::exists(at("dst/a.txt"))); QVERIFY(!browser.canUndo());
        // Blocked twice, it no longer stands before what was done earlier.
        browser.dropFiles({at("b.txt")},at("dst"),move); settle();
        browser.dropFiles({at("a.txt")},at("dst"),move); settle();
        put("a.txt","newer"); settle();
        undo(); undo();
        QCOMPARE(browser.undoText(),QStringLiteral("Undo moving “b.txt”"));
        QCOMPARE(read("a.txt"),QByteArray("newer")); QCOMPARE(read("dst/a.txt"),QByteArray("a"));
        undo(); QCOMPARE(read("b.txt"),QByteArray("b"));
        QVERIFY(QFile::remove(at("a.txt")) && QFile::rename(at("dst/a.txt"),at("a.txt"))); settle();

        // Moved, then changed: the change goes back with it.
        browser.dropFiles({at("a.txt")},at("dst"),move); settle();
        put("dst/a.txt","a, changed");
        undo(); QCOMPARE(read("a.txt"),QByteArray("a, changed")); put("a.txt","a");

        // Copied and taken back; a copy changed since stays, the others go, and
        // a folder with something new in it stays with that.
        QTest::qWait(20);
        browser.refresh(); settle();
        browser.dropFiles({at("a.txt"),at("Trip")},at("dst"),copy); settle();
        QCOMPARE(read("dst/Trip/list.txt"),QByteArray("list")); QVERIFY(QFileInfo(at("dst/Trip/short")).isSymLink());
        undo();
        QCOMPARE(browser.operationStatus(),QStringLiteral("Undone. What was copied is in Trash."));
        QCOMPARE(heldInTrash(),before+2); // the file, and the folder in one piece
        QVERIFY(!QFile::exists(at("dst/Trip")) && !QFile::exists(at("dst/a.txt"))); QCOMPARE(read("Trip/list.txt"),QByteArray("list"));
        browser.dropFiles({at("a.txt"),at("Trip")},at("dst"),copy); settle();
        QTest::qWait(30);
        put("dst/Trip/list.txt","edited"); put("dst/Trip/day1/new.txt","new");
        QVERIFY(QFile::remove(at("dst/Trip/short"))); put("dst/Trip/short","a real file now");
        undo();
        QVERIFY(!QFile::exists(at("dst/a.txt")) && !QFile::exists(at("dst/Trip/day1/map.txt")));
        QCOMPARE(read("dst/Trip/list.txt"),QByteArray("edited")); QCOMPARE(read("dst/Trip/day1/new.txt"),QByteArray("new"));
        QCOMPARE(read("dst/Trip/short"),QByteArray("a real file now"));
        QVERIFY2(browser.error().startsWith(QStringLiteral("Undone, except 2 items:")),qPrintable(browser.error()));
        QVERIFY(!browser.canUndo());
        QVERIFY(QDir(at("dst/Trip")).removeRecursively());

        // The original gone or changed since: the copy is the only one left of
        // what was copied, so it stays, and so does a folder's that holds one.
        put("only.txt","only"); settle();
        for(const bool gone:{true,false}) {
            put("only.txt","only"); settle();
            browser.dropFiles({at("only.txt"),at("Trip")},at("dst"),copy); settle();
            QTest::qWait(30);
            if(gone) { QVERIFY(QFile::remove(at("only.txt")) && QFile::rename(at("Trip/day1/map.txt"),at("Trip/day1/away"))); }
            else { put("only.txt","changed"); put("Trip/day1/map.txt","changed"); }
            settle(); undo();
            QCOMPARE(read("dst/only.txt"),QByteArray("only")); QCOMPARE(read("dst/Trip/day1/map.txt"),QByteArray("map"));
            QVERIFY(!QFile::exists(at("dst/Trip/list.txt")));
            QVERIFY2(browser.error().startsWith(QStringLiteral("Undone, except 2 items: “")),qPrintable(browser.error()));
            QVERIFY(!browser.canUndo());
            QVERIFY(browser.error().endsWith(QStringLiteral("” and its original are no longer the same, so the copy stays.")));
            if(gone) QVERIFY(QFile::rename(at("Trip/day1/away"),at("Trip/day1/map.txt")));
            else put("Trip/day1/map.txt","map");
            QVERIFY(QDir(at("dst/Trip")).removeRecursively() && QFile::remove(at("dst/only.txt")));
        }
        QVERIFY(QFile::remove(at("only.txt"))); settle();

        // A folder merged into one already there: undone, that one stays, empty
        // as it was. A name taken in it is asked about first.
        QVERIFY(QDir().mkpath(at("dst/Trip/day1")));
        QTest::qWait(1100);
        browser.dropFiles({at("Trip")},at("dst"),copy);
        QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(QStringLiteral("replace"),true); settle();
        QCOMPARE(read("dst/Trip/day1/map.txt"),QByteArray("map"));
        undo();
        QVERIFY(QFileInfo(at("dst/Trip/day1")).isDir()); QVERIFY(!QFile::exists(at("dst/Trip/day1/map.txt")));
        QVERIFY(QDir(at("dst/Trip")).removeRecursively());

        // A name already taken, moved over: Stop leaves both, Keep both undoes.
        put("dst/a.txt","theirs");
        browser.dropFiles({at("a.txt")},at("dst"),move);
        QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(QStringLiteral("stop"),false); settle();
        QCOMPARE(read("a.txt"),QByteArray("a")); QCOMPARE(read("dst/a.txt"),QByteArray("theirs")); QVERIFY(!browser.canUndo());
        browser.dropFiles({at("a.txt")},at("dst"),move);
        QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(QStringLiteral("keep"),false); settle();
        QCOMPARE(read("dst/a.txt"),QByteArray("theirs")); QVERIFY(!QFile::exists(at("a.txt")));
        undo(); QCOMPARE(read("a.txt"),QByteArray("a")); QCOMPARE(read("dst/a.txt"),QByteArray("theirs"));
        QVERIFY(QFile::remove(at("dst/a.txt")));

        // A link, a rename, a new folder and a new file.
        browser.dropFiles({at("a.txt")},at("dst"),link); settle();
        QVERIFY(QFileInfo(at("dst/a.txt")).isSymLink());
        undo(); QVERIFY(!QFileInfo(at("dst/a.txt")).isSymLink()); QCOMPARE(read("a.txt"),QByteArray("a"));
        browser.setSelectedPath(at("a.txt")); browser.renameSelected(QStringLiteral("c.txt")); settle();
        QCOMPARE(browser.undoText(),QStringLiteral("Undo renaming “a.txt”"));
        undo(); QCOMPARE(read("a.txt"),QByteArray("a")); QVERIFY(!QFile::exists(at("c.txt")));
        browser.newFolder(QStringLiteral("Fresh")); settle();
        put("Fresh/in.txt","in"); undo(); QCOMPARE(read("Fresh/in.txt"),QByteArray("in"));
        QCOMPARE(browser.error(),QStringLiteral("Nothing was undone: “Fresh” holds something newer, so it stays."));
        browser.newFolder(QStringLiteral("Empty")); settle(); undo(); QVERIFY(!QFile::exists(at("Empty")));
        browser.newTextFile(QStringLiteral("Notes")); settle(); QCOMPARE(read("Notes.txt"),QByteArray());
        QCOMPARE(browser.selectedPath(),at("Notes.txt"));
        put("Notes.txt","words"); undo(); QCOMPARE(read("Notes.txt"),QByteArray("words"));
        browser.newTextFile(QStringLiteral("Notes.txt")); settle(); QCOMPARE(read("Notes.txt"),QByteArray("words")); // never over one there
        browser.newTextFile(QStringLiteral("Blank.md")); settle(); undo(); QVERIFY(!QFile::exists(at("Blank.md")));

        // Duplicate: a second one beside each, under a free name.
        browser.selectPaths({at("a.txt"),at("Trip")}); QVERIFY(browser.canDuplicate()); browser.duplicateSelected(); settle();
        QCOMPARE(read("a (1).txt"),QByteArray("a")); QCOMPARE(read("Trip (1)/list.txt"),QByteArray("list")); QCOMPARE(read("a.txt"),QByteArray("a"));
        undo(); QVERIFY(!QFile::exists(at("a (1).txt")) && !QFile::exists(at("Trip (1)"))); QCOMPARE(read("Trip/list.txt"),QByteArray("list"));

        // Copy location, and the terminal in the folder shown or one in it.
        browser.selectPaths({at("a.txt"),at("b.txt")}); browser.copyLocation();
        QCOMPARE(QGuiApplication::clipboard()->text(),QString(at("a.txt")+QLatin1Char('\n')+at("b.txt")));
        browser.setSelectedPath(QString()); browser.copyLocation(); QCOMPARE(QGuiApplication::clipboard()->text(),dir.path());
        QSignalSpy terminals(&browser,&FileBrowser::terminalRequested);
        browser.openTerminal(at("a.txt")); QCOMPARE(terminals.size(),0);
        browser.openTerminal(at("Trip")); QCOMPARE(terminals.size(),1); QCOMPARE(terminals[0][0].toString(),at("Trip"));
        browser.finishOpen(QString());

        // A folder kept beside Files goes on being one when it is moved, and
        // comes back with it.
        browser.open(); browser.addPlace(at("Trip")); QTRY_VERIFY(browser.isPlace(at("Trip")));
        browser.dropFiles({at("Trip")},at("dst"),move); settle();
        QTRY_VERIFY(browser.isPlace(at("dst/Trip"))); QVERIFY(!browser.isPlace(at("Trip")));
        undo(); QTRY_VERIFY(browser.isPlace(at("Trip")));
        FileUndo::shared()->clear();
    }
    // A file replaced goes to Trash first, for the rest too, and Undo brings it
    // back. One that cannot is asked about again, saying so, before it goes.
    void replacesThroughTrash() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        FileUndo::shared()->clear();
        const QDir root(dir.path());
        const auto put=[&](const QString &p,const QByteArray &text){ QDir().mkpath(QFileInfo(root.filePath(p)).path()); QFile f(root.filePath(p)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(text); };
        const auto read=[&](const QString &p){ QFile f(root.filePath(p)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)"); };
        const QStringList names{QStringLiteral("a.txt"),QStringLiteral("b.txt"),QStringLiteral("c.txt")};
        for(const auto &n:names) { put(n,"new "+n.toLatin1()); put(QStringLiteral("dst/")+n,"old "+n.toLatin1()); }
        QStringList paths; for(const auto &n:names)paths.append(root.filePath(n));
        const auto dst=root.filePath(QStringLiteral("dst")), copy=QStringLiteral("copy"), move=QStringLiteral("move"), replace=QStringLiteral("replace");
        const QDir trash(QString::fromLocal8Bit(qgetenv("XDG_DATA_HOME"))+QStringLiteral("/Trash/files"));
        const auto inTrash=[&trash]{ return trash.entryList(QDir::Files|QDir::NoDotAndDotDot).size(); };
        auto before=inTrash();
        FileBrowser browser; browser.navigate(dir.path());
        const auto ready=[&]{ QTRY_VERIFY(!browser.working() && !browser.busy()); QTRY_COMPARE(browser.entries().size(),root.entryList(QDir::AllEntries|QDir::NoDotAndDotDot).size()); };
        const auto untouched=[&]{ for(const auto &n:names) { QCOMPARE(read(n),"new "+n.toLatin1()); QCOMPARE(read(QStringLiteral("dst/")+n),"old "+n.toLatin1()); } QTRY_COMPARE(inTrash(),before); };
        for(const auto &action:{copy,move})for(const bool rest:{true,false}) {
            ready();
            browser.dropFiles(paths,dst,action);
            for(int i=0;i<(rest ? 1 : 3);++i) {
                QTRY_COMPARE(browser.question().value(QStringLiteral("name")).toString(),names[i]);
                QVERIFY(!browser.question().contains(QStringLiteral("noTrash")));
                browser.answer(replace,rest);
            }
            ready();
            QCOMPARE(browser.operationStatus(),QStringLiteral("Done"));
            for(const auto &n:names) { QCOMPARE(read(QStringLiteral("dst/")+n),"new "+n.toLatin1()); QCOMPARE(root.exists(n),action==copy); }
            QCOMPARE(inTrash(),before+3);
            QVERIFY(browser.canUndo()); browser.undo(); ready();
            QCOMPARE(browser.operationStatus(),action==copy ? QStringLiteral("Undone. What was copied is in Trash.") : QStringLiteral("Undone"));
            if(action==copy)before+=3;
            untouched();
        }
        // The new one edited since: it stays, and the old one stays in Trash.
        browser.dropFiles({paths[0]},dst,copy); QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(replace,false); ready();
        QTest::qWait(20); put(QStringLiteral("dst/a.txt"),"edited");
        browser.undo(); ready();
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("edited")); QCOMPARE(inTrash(),before+1);
        QVERIFY(QFile::remove(root.filePath(QStringLiteral("dst/a.txt"))));
        browser.undo(); ready(); untouched();
        // One of three cannot be read: its old one never leaves its place.
        QVERIFY(QFile::setPermissions(paths[1],{}));
        browser.dropFiles(paths,dst,copy); QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(replace,true); ready();
        QVERIFY(QFile::setPermissions(paths[1],QFile::ReadOwner|QFile::WriteOwner));
        QVERIFY2(browser.operationStatus().startsWith(QStringLiteral("Done, except")),qPrintable(browser.operationStatus()));
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("new a.txt")); QCOMPARE(read(QStringLiteral("dst/b.txt")),QByteArray("old b.txt")); QCOMPARE(read(QStringLiteral("dst/c.txt")),QByteArray("new c.txt"));
        QCOMPARE(inTrash(),before+2); QCOMPARE(QDir(dst).entryList(QDir::Files),names);
        browser.undo(); ready(); before+=2; untouched();
        // As the old one leaves, something takes the new one away: it comes back.
        const auto old=root.filePath(QStringLiteral("dst/a.txt")), beside=root.filePath(QStringLiteral("dst/a (1).txt"));
        const auto onceGone=[&](const std::function<void()> &then) {
            std::atomic_bool stop=false;
            std::thread watch([&]{ while(!stop && QFile::exists(old)) {} if(!stop)then(); });
            const auto join=qScopeGuard([&]{ stop=true; watch.join(); });
            browser.dropFiles({paths[0]},dst,copy); QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(replace,false); ready();
        };
        onceGone([&]{ QFile::remove(beside); });
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a.txt")); QCOMPARE(inTrash(),before); QVERIFY(!browser.error().isEmpty());
        FileUndo::shared()->clear();
        // Something takes its name: the old one stays in Trash, Files says so,
        // and Undo brings it back once the name is free.
        onceGone([&]{ QFile f(old); if(f.open(QIODevice::WriteOnly))f.write("another"); });
        QCOMPARE(browser.error(),QStringLiteral("The old “a.txt” is in Trash, and the new one is here as “a (1).txt”."));
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("another")); QCOMPARE(read(QStringLiteral("dst/a (1).txt")),QByteArray("new a.txt")); QCOMPARE(inTrash(),before+1);
        browser.undo(); ready();
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("another")); QVERIFY(!QFile::exists(beside)); QCOMPARE(inTrash(),before+2);
        QVERIFY(QFile::remove(old)); browser.undo(); ready(); ++before; untouched();
        // Trash that cannot be written: asked again, and Stop leaves both.
        const auto place=QFileInfo(trash.path()).path();
        QVERIFY(QDir().rename(place,place+QStringLiteral(".away"))); { QFile f(place); QVERIFY(f.open(QIODevice::WriteOnly)); }
        const auto back=qScopeGuard([&]{ QFile::remove(place); QDir().rename(place+QStringLiteral(".away"),place); });
        browser.dropFiles({paths[0]},dst,copy); QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(replace,false);
        QTRY_VERIFY(browser.question().contains(QStringLiteral("noTrash")));
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a.txt"));
        browser.answer(QStringLiteral("stop"),false); ready();
        QCOMPARE(read(QStringLiteral("dst/a.txt")),QByteArray("old a.txt")); QCOMPARE(read(QStringLiteral("dst/a (1).txt")),QByteArray("new a.txt"));
        QVERIFY(QFile::remove(root.filePath(QStringLiteral("dst/a (1).txt"))));
        // Said once for the rest, it is not asked for each.
        browser.dropFiles(paths,dst,copy); QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(replace,true);
        QTRY_VERIFY(browser.question().contains(QStringLiteral("noTrash"))); browser.answer(replace,true); ready();
        for(const auto &n:names)QCOMPARE(read(QStringLiteral("dst/")+n),"new "+n.toLatin1());
        QCOMPARE(QDir(dst).entryList(QDir::Files),names);
        FileUndo::shared()->clear();
    }
    // On drives mounted for it by tests/verify-files-drives.sh: one too full,
    // and one pulled out halfway. Each file is whole on one side or the other
    // throughout, and Undo brings back what went.
    // Nothing out of sight stays chosen: left out by the typed text, gone from
    // the folder, or behind in another one. One just made or renamed stays.
    void nothingUnseenStaysChosen() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const QDir root(dir.path());
        for(const auto &n:{"plans","other"})QVERIFY(root.mkdir(QString::fromLatin1(n)));
        for(const auto &n:{"a.txt","b.txt","c.md"}) { QFile f(root.filePath(QString::fromLatin1(n))); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(n); }
        const auto at=[&](const char *n){ return root.filePath(QString::fromLatin1(n)); };
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy()); QTRY_COMPARE(browser.entries().size(),5);
        QSignalSpy told(&browser,&FileBrowser::selectionChanged);
        browser.setSelectedPath(at("plans")); told.clear();
        browser.setFilter(QStringLiteral("nothing like it"));
        QVERIFY(browser.entries().isEmpty()); QCOMPARE(browser.selectedPaths(),QStringList()); QCOMPARE(browser.selectedPath(),QString()); QVERIFY(!told.isEmpty());
        browser.setFilter(QString()); QCOMPARE(browser.selectedPaths(),QStringList());
        // Of several, those still shown stay chosen.
        browser.selectPaths({at("a.txt"),at("b.txt"),at("c.md")}); browser.setFilter(QStringLiteral(".md"));
        QCOMPARE(browser.selectedPaths(),QStringList{at("c.md")}); QCOMPARE(browser.selectedPath(),at("c.md"));
        browser.setFilter(QString());
        // Another order shows the same files, so the choice stays.
        browser.selectPaths({at("a.txt"),at("c.md")}); const auto two=browser.selectedPaths(); QCOMPARE(two.size(),2);
        for(const int sort:{1,2,3,0}) { browser.setSortMode(sort); QCOMPARE(browser.selectedPaths(),two); }
        // One that vanishes is no longer chosen; the other is.
        QVERIFY(QFile::remove(at("a.txt"))); QTRY_COMPARE(browser.selectedPaths(),QStringList{at("c.md")});
        QVERIFY(QFile::remove(at("c.md"))); QTRY_COMPARE(browser.selectedPaths(),QStringList());
        // Hidden files no longer shown.
        { QFile f(at(".quiet")); QVERIFY(f.open(QIODevice::WriteOnly)); }
        browser.setHidden(true); QTRY_VERIFY(!browser.busy()); QTRY_COMPARE(browser.entries().size(),4); browser.selectPaths({at(".quiet")}); QCOMPARE(browser.selectedPaths().size(),1);
        browser.setHidden(false); QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.selectedPaths(),QStringList());
        // Another folder and back.
        browser.setSelectedPath(at("b.txt")); browser.navigate(at("other")); QCOMPARE(browser.selectedPaths(),QStringList());
        QTRY_VERIFY(!browser.busy()); browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.selectedPaths(),QStringList());
        // Another tab: the choice waits there, unless its file has gone.
        browser.setSelectedPath(at("b.txt")); browser.addTab(); QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.selectedPaths(),QStringList());
        browser.selectTab(0); QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.selectedPaths(),QStringList{at("b.txt")});
        browser.selectTab(1); QTRY_VERIFY(!browser.busy()); QVERIFY(QFile::rename(at("b.txt"),QDir(at("other")).filePath(QStringLiteral("b.txt"))));
        browser.selectTab(0); QTRY_VERIFY(!browser.busy()); QTRY_COMPARE(browser.selectedPaths(),QStringList());
        // Just made, and just renamed.
        browser.newFolder(QStringLiteral("fresh")); QTRY_VERIFY(!browser.working()); QTRY_VERIFY(!browser.busy());
        QTest::qWait(300); QCOMPARE(browser.selectedPaths(),QStringList{at("fresh")});
        browser.renameSelected(QStringLiteral("newer")); QTRY_VERIFY(!browser.working()); QTRY_COMPARE(browser.selectedPaths(),QStringList{at("newer")});
        QTest::qWait(300); QCOMPARE(browser.selectedPaths(),QStringList{at("newer")});
        // Renamed to a name the typed text leaves out.
        browser.setFilter(QStringLiteral("new")); browser.renameSelected(QStringLiteral("later")); QTRY_VERIFY(!browser.working());
        QTRY_VERIFY(browser.entries().isEmpty()); QTRY_COMPARE(browser.selectedPaths(),QStringList());
        FileUndo::shared()->clear();
    }
    void smallDrives() {
        const auto small=qEnvironmentVariable("TETTE_SMALL_DRIVE"), pulled=qEnvironmentVariable("TETTE_PULLED_DRIVE"), beside=qEnvironmentVariable("TETTE_PULLED_BESIDE");
        if(small.isEmpty())QSKIP("Run by tests/verify-files-drives.sh");
        QTemporaryDir dir; QVERIFY(dir.isValid());
        FileUndo::shared()->clear();
        const QDir root(dir.path());
        QHash<QString,QByteArray> held;
        const auto fill=[&](const QString &name,int size,char letter){ const QByteArray text(size,letter); QFile f(root.filePath(name)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(text); held.insert(name,text); };
        const auto same=[&](const QString &where,const QString &name){ QFile f(QDir(where).filePath(name)); return f.open(QIODevice::ReadOnly) && f.readAll()==held.value(name); };
        const auto whole=[&]{ const auto names=held.keys(); return std::all_of(names.cbegin(),names.cend(),[&](const auto &n){ return same(dir.path(),n); }); };
        const auto kept=[&](const QString &there){ const auto names=held.keys(); return std::all_of(names.cbegin(),names.cend(),[&](const auto &n){ return same(dir.path(),n) || same(there,n); }); };
        FileBrowser browser; browser.navigate(dir.path()); browser.open(); QTRY_VERIFY(!browser.busy());
        const auto settle=[&]{ QTRY_VERIFY_WITH_TIMEOUT(!browser.working(),30000); QTRY_VERIFY(!browser.busy()); QTest::qWait(200); };
        QVERIFY(root.mkpath(QStringLiteral("Trip/day1")));
        fill(QStringLiteral("Trip/one"),1500000,'1'); fill(QStringLiteral("Trip/day1/two"),1500000,'2');
        fill(QStringLiteral("Trip/day1/three"),1500000,'3'); fill(QStringLiteral("Trip/four"),1500000,'4');
        const QStringList trip{root.filePath(QStringLiteral("Trip"))};
        for(const auto &drive:{small,pulled}) { browser.addPlace(drive); QTRY_VERIFY(browser.isPlace(drive)); }
        const auto listed=[&](const QString &name){ const auto rows=browser.entries(); return std::any_of(rows.cbegin(),rows.cend(),[&](const auto &e){ return e.toMap().value(QStringLiteral("name")).toString()==name; }); };
        QTRY_VERIFY(listed(QStringLiteral("Trip")));
        QVERIFY(browser.dropChoice(trip,small,{}).value(QStringLiteral("otherDrive")).toBool());

        // Too full: it stops, says so, and every file is whole somewhere.
        for(const auto &action:{QStringLiteral("move"),QStringLiteral("copy")}) {
            browser.dropFiles(trip,small,action); settle();
            qInfo().noquote()<<action<<"to a full drive:"<<browser.error();
            QVERIFY(!browser.error().isEmpty()); QVERIFY(kept(small));
            if(action==QLatin1String("copy"))QVERIFY(whole());
            while(browser.canUndo()) { browser.undo(); settle(); qInfo().noquote()<<"undo:"<<browser.operationStatus()<<browser.error(); }
            QVERIFY(whole());
            QCOMPARE(QDir(small).entryList(QDir::AllEntries|QDir::NoDotAndDotDot),QStringList());
        }
        // One that fits goes and comes back.
        fill(QStringLiteral("little"),1000,'s'); QTRY_VERIFY(listed(QStringLiteral("little")));
        browser.dropFiles({root.filePath(QStringLiteral("little"))},small,QStringLiteral("move")); settle();
        QVERIFY(!root.exists(QStringLiteral("little"))); QVERIFY(same(small,QStringLiteral("little")));
        browser.undo(); settle(); QVERIFY(whole()); QVERIFY(!QFile::exists(QDir(small).filePath(QStringLiteral("little"))));

        // Replacing: until a new file is whole, the old one keeps its place.
        const auto old=[&](const QString &there,const QString &name){ QFile f(QDir(there).filePath(name)); return f.open(QIODevice::ReadOnly) && f.readAll()==QByteArray("old "+name.toUtf8()); };
        const auto putOld=[&](const QString &there,const QStringList &names){ for(const auto &n:names) { QFile f(QDir(there).filePath(n)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("old "+n.toUtf8()); } };
        const auto replaceAll=[&]{ QTRY_VERIFY(!browser.question().isEmpty()); browser.answer(QStringLiteral("replace"),true); };
        // These drives have no Trash, which is asked about once a file arrived.
        const auto settleForGood=[&]{ QTRY_VERIFY(!browser.working() || !browser.question().isEmpty());
            if(browser.working()) { QVERIFY(browser.question().contains(QStringLiteral("noTrash"))); browser.answer(QStringLiteral("replace"),true); } settle(); };
        const auto shown=[](const QString &there){ return QDir(there).entryList(QDir::AllEntries|QDir::NoDotAndDotDot); };
        fill(QStringLiteral("great"),2500000,'g'); fill(QStringLiteral("small"),1000,'m');
        const QStringList three{QStringLiteral("great"),QStringLiteral("little"),QStringLiteral("small")};
        QStringList threePaths; for(const auto &n:three) { threePaths.append(root.filePath(n)); QTRY_VERIFY(listed(n)); }
        // Filled by something else while the question stands: too full for one
        // of three, then for the only one.
        const auto filler=QDir(small).filePath(QStringLiteral("filler"));
        const auto crowd=[&]{ QTRY_VERIFY(!browser.question().isEmpty()); QFile f(filler); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(QByteArray(2500000,'x')); };
        for(const auto &action:{QStringLiteral("copy"),QStringLiteral("move")}) {
            putOld(small,three);
            browser.dropFiles(threePaths,small,action); crowd(); replaceAll(); settleForGood(); QVERIFY(QFile::remove(filler));
            qInfo().noquote()<<action<<"replacing on a full drive:"<<browser.error();
            QVERIFY(!browser.error().isEmpty()); QVERIFY(kept(small)); QVERIFY(old(small,three[0]));
            for(const auto &n:three)QVERIFY2(n==three[0] || same(small,n),qPrintable(n));
            QCOMPARE(shown(small),three);
            while(browser.canUndo()) { browser.undo(); settle(); }
            QVERIFY(whole()); QVERIFY(old(small,three[0]));
            FileUndo::shared()->clear();
        }
        putOld(small,three);
        browser.dropFiles({threePaths[0]},small,QStringLiteral("copy")); crowd(); replaceAll(); settle(); QVERIFY(QFile::remove(filler));
        QVERIFY(!browser.error().isEmpty()); QVERIFY(old(small,three[0])); QCOMPARE(shown(small),three);
        for(const auto &n:three)QVERIFY(QFile::remove(QDir(small).filePath(n)));
        FileUndo::shared()->clear();

        const QStringList names{QStringLiteral("Trip/one"),QStringLiteral("Trip/day1/two"),QStringLiteral("Trip/day1/three"),QStringLiteral("Trip/four")};
        for(const auto &n:names)fill(n,90000000,n.at(5).toLatin1());
        const auto written=[&]{ qint64 bytes=0; QDirIterator it(beside,QDir::Files|QDir::Hidden,QDirIterator::Subdirectories); while(it.hasNext()) { it.next(); bytes+=it.fileInfo().size(); } return bytes; };
        QElapsedTimer clock; clock.start();
        // Filled by something else while a file is written to it.
        browser.dropFiles(trip,pulled,QStringLiteral("move"));
        while(written()<100000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
        QVERIFY(browser.working());
        QFile other(QDir(beside).filePath(QStringLiteral("other"))); QVERIFY(other.open(QIODevice::WriteOnly|QIODevice::Unbuffered));
        const QByteArray block(1<<20,'x'); while(other.write(block)==block.size()) {}
        settle();
        qInfo().noquote()<<"filled meanwhile:"<<browser.error();
        QVERIFY(!browser.error().isEmpty()); QVERIFY(kept(pulled)); QVERIFY(!whole());
        while(browser.canUndo()) { browser.undo(); settle(); qInfo().noquote()<<"undo:"<<browser.operationStatus()<<browser.error(); }
        QVERIFY(whole());
        other.close(); QVERIFY(other.remove());
        // Undo stopped while a file goes back: no part of it is left under its
        // name, and the whole one stays on the drive.
        QTRY_VERIFY(listed(QStringLiteral("Trip")));
        browser.dropFiles(trip,pulled,QStringLiteral("move")); settle();
        QVERIFY(!root.exists(QStringLiteral("Trip")));
        browser.undo(); clock.start();
        const auto back=[&]{ for(const auto &n:names)if(QFileInfo(root.filePath(n)).size()>0)return true; return false; };
        while(!back() && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
        QVERIFY(!browser.operations().isEmpty());
        browser.cancelOperation(browser.operations().first().toMap().value(QStringLiteral("id")).toString());
        settle(); QTest::qWait(300);
        QVERIFY(kept(pulled));
        for(const auto &n:names)QVERIFY2(!root.exists(n) || same(dir.path(),n),qPrintable(n));
        QVERIFY(browser.canUndo()); while(browser.canUndo()) { browser.undo(); settle(); }
        QVERIFY(whole());
        QCOMPARE(QDir(pulled).entryList(QDir::AllEntries|QDir::NoDotAndDotDot),QStringList());
        QTRY_VERIFY(listed(QStringLiteral("Trip")));

        // Stopped, then pulled out, while a new file is written beside the old.
        const auto big=root.filePath(QStringLiteral("big")); fill(QStringLiteral("big"),300000000,'b'); QTRY_VERIFY(listed(QStringLiteral("big")));
        putOld(pulled,{QStringLiteral("big")});
        const auto partWay=[&]{ browser.dropFiles({big},pulled,QStringLiteral("move")); replaceAll(); clock.start();
            while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1); QVERIFY(browser.working()); QVERIFY(old(pulled,QStringLiteral("big"))); };
        // Paused first or not, Stop leaves no part of the new one.
        for(const bool paused:{false,true}) {
            partWay(); const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            // Downloads would know the file by the name it is written under.
            QCOMPARE(browser.activitySnapshot().last().toMap().value(QStringLiteral("destinationUrl")).toString(),QUrl::fromLocalFile(QDir(pulled).filePath(QStringLiteral("big (1)"))).toString());
            QCOMPARE(browser.activitySnapshot().last().toMap().value(QStringLiteral("title")).toString(),QStringLiteral("big"));
            if(paused) { browser.suspendOperation(id); QTest::qWait(500); QVERIFY(browser.operations().first().toMap().value(QStringLiteral("suspended")).toBool()); }
            browser.cancelOperation(id); settle(); QTest::qWait(300);
            QVERIFY(whole()); QVERIFY(old(pulled,QStringLiteral("big"))); QCOMPARE(shown(pulled),QStringList{QStringLiteral("big")});
        }
        if(qEnvironmentVariableIsSet("TETTE_PULL_REPLACING")) {
            partWay(); QCOMPARE(QProcess::execute(QStringLiteral("umount"),{QStringLiteral("-l"),pulled}),0); QVERIFY(QDir().rmdir(pulled)); settle();
            qInfo().noquote()<<"pulled out while replacing:"<<browser.error();
            // The new one is whole on one side or the other, and the old one where it was.
            QVERIFY(!browser.error().isEmpty()); QVERIFY(old(beside,QStringLiteral("big")));
            QFile arrived(QDir(beside).filePath(QStringLiteral("big (1)")));
            QVERIFY(whole() || (arrived.open(QIODevice::ReadOnly) && arrived.readAll()==held.value(QStringLiteral("big"))));
            FileUndo::shared()->clear(); return;
        }
        // A copy or move to a free name, paused and stopped, leaves nothing; and
        // a file already there, met while paused, is never taken for its own.
        QVERIFY(QFile::remove(QDir(pulled).filePath(QStringLiteral("big"))));
        const auto stopPaused=[&](int after) { const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            QTest::qWait(after); browser.suspendOperation(id); QTest::qWait(500); browser.cancelOperation(id); settle(); };
        for(const auto &action:{QStringLiteral("copy"),QStringLiteral("move")}) {
            browser.dropFiles({big},pulled,action); clock.start(); while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
            stopPaused(0); QVERIFY(whole()); QCOMPARE(shown(pulled),QStringList());
        }
        // The folder a stopped move came from goes on showing what changes in it,
        // whether it was paused first or not.
        int news=0;
        const auto toldOf=[&](const char *how){ const auto name=QStringLiteral("news%1").arg(++news); { QFile f(root.filePath(name)); QVERIFY(f.open(QIODevice::WriteOnly)); }
            QTRY_VERIFY2(listed(name),how); QVERIFY(QFile::remove(root.filePath(name))); QTRY_VERIFY2(!listed(name),how); };
        toldOf("before");
        for(const bool paused:{false,true}) {
            browser.dropFiles({big},pulled,QStringLiteral("move")); clock.start(); while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
            QVERIFY(browser.working()); const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            if(paused) { browser.suspendOperation(id); QTest::qWait(100); }
            browser.cancelOperation(id); settle(); QVERIFY(whole()); toldOf(paused ? "paused" : "stopped");
        }
        // Paused, KDE finishes it; opened then, changed and saved, longer or
        // shorter, in place or as a new file, it is the person's, and stays.
        for(const int size:{250000000,300000000,300000010,12}) for(const bool anew:{false,true}) {
            const auto it=QDir(pulled).filePath(QStringLiteral("big"));
            browser.dropFiles({big},pulled,QStringLiteral("copy")); clock.start(); while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
            const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            browser.suspendOperation(id); QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(it).size(),qint64(300000000),10000); QTest::qWait(200);
            QByteArray edited(size,'b'); edited.replace(5,4,"mine");
            if(anew)QVERIFY(QFile::remove(it));
            { QFile f(it); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(edited),qint64(size)); }
            QTest::qWait(50); browser.cancelOperation(id); settle(); QTest::qWait(1100);
            qInfo()<<"edited while paused, size"<<size<<(anew ? "as a new file" : "in place")<<shown(pulled)<<browser.error();
            QFile f(it); QVERIFY(f.open(QIODevice::ReadOnly)); QVERIFY(f.readAll()==edited); QVERIFY(whole());
            QVERIFY2(browser.error().contains(QStringLiteral("big")),qPrintable(browser.error()));
            QVERIFY(QFile::remove(it)); FileUndo::shared()->clear();
        }
        // Stopped at once after the pause, while KDE still writes it unseen.
        for(const int after:{0,0,10,50}) {
            browser.dropFiles({big},pulled,QStringLiteral("copy")); clock.start(); while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
            const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            browser.suspendOperation(id); QTest::qWait(after); browser.cancelOperation(id); clock.start(); settle();
            qInfo()<<"stopped"<<after<<"ms after the pause, cleared in"<<clock.elapsed()<<"ms"<<shown(pulled)<<browser.error();
            QVERIFY(whole()); QCOMPARE(shown(pulled),QStringList()); FileUndo::shared()->clear();
        }
        // The same file copied again at once is a new file, and stays: by Files,
        // asked what to do where the stopped one is still there, or by another
        // application, before, between and after the times Files looks.
        const auto again=QDir(pulled).filePath(QStringLiteral("big"));
        for(const auto &action:{QStringLiteral("copy"),QStringLiteral("move")}) for(const bool elsewhere:{true,false}) for(const int after:{0,320,600}) {
            if(elsewhere && action==QLatin1String("move"))continue;
            browser.dropFiles({big},pulled,QStringLiteral("copy")); clock.start(); while(written()<50000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
            const auto id=browser.operations().first().toMap().value(QStringLiteral("id")).toString();
            browser.suspendOperation(id); QTest::qWait(500); browser.cancelOperation(id); QTest::qWait(after);
            const bool there=QFileInfo::exists(again);
            if(elsewhere) { if(there)QVERIFY(QFile::remove(again)); QVERIFY(QFile::copy(big,again)); }
            else { browser.dropFiles({big},pulled,action); clock.start();
                while(browser.working() && clock.elapsed()<20000) { if(!browser.question().isEmpty())browser.answer(QStringLiteral("replace"),true); QTest::qWait(1); } }
            settle(); QTest::qWait(1100);
            qInfo()<<"copied again after"<<after<<"ms,"<<(elsewhere ? "elsewhere" : "in Files")<<"with the stopped one there:"<<there<<shown(pulled)<<browser.error();
            QCOMPARE(shown(pulled),QStringList{QStringLiteral("big")}); QVERIFY(same(pulled,QStringLiteral("big")));
            if(action==QLatin1String("move")) { QVERIFY(!QFileInfo::exists(big)); fill(QStringLiteral("big"),300000000,'b'); QTRY_VERIFY(listed(QStringLiteral("big"))); }
            QVERIFY(whole()); QVERIFY(QFile::remove(again)); FileUndo::shared()->clear();
        }
        putOld(pulled,{QStringLiteral("big")});
        for(const int after:{0,5,20,60}) {
            browser.dropFiles({big},pulled,QStringLiteral("move")); stopPaused(after);
            QVERIFY(whole()); QVERIFY(old(pulled,QStringLiteral("big"))); QCOMPARE(shown(pulled),QStringList{QStringLiteral("big")});
        }
        QVERIFY(QFile::remove(QDir(pulled).filePath(QStringLiteral("big")))); QVERIFY(QFile::remove(big)); held.remove(QStringLiteral("big"));
        FileUndo::shared()->clear();

        // Pulled out while a file is written to it. The folder it was shown
        // under goes with it; what reached it is read where it is still held.
        clock.start();
        browser.dropFiles(trip,pulled,QStringLiteral("move"));
        while(written()<100000000 && browser.working() && clock.elapsed()<20000)QTest::qWait(1);
        QVERIFY(browser.working());
        QCOMPARE(QProcess::execute(QStringLiteral("umount"),{QStringLiteral("-l"),pulled}),0);
        QVERIFY(QDir().rmdir(pulled));
        settle();
        qInfo().noquote()<<"pulled out:"<<browser.error()<<browser.operationStatus();
        QVERIFY(!browser.error().isEmpty());
        QVERIFY(kept(beside));
        // Undone without the drive: nothing here is touched.
        while(browser.canUndo()) { browser.undo(); settle(); qInfo().noquote()<<"undo:"<<browser.operationStatus()<<browser.error(); QVERIFY(kept(beside)); }
        FileUndo::shared()->clear();
    }
    // A large folder arrives in batches, in no order. Files shows it once,
    // whole and sorted, so nothing shown moves.
    void largeFolderShowsOnceWhole() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QDir root(dir.path()); QVERIFY(root.mkdir(QStringLiteral("big")));
        const int count=3000;
        // Made in a scattered order, as a camera folder fills.
        for(int i=0;i<count;++i) {
            QFile f(dir.path()+QStringLiteral("/big/IMG_%1.jpg").arg((i*1999)%count,4,10,QLatin1Char('0')));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        FileBrowser browser; useThumbnails(browser);
        browser.navigate(dir.path());
        QTRY_VERIFY(!browser.busy());
        QList<int> shown;
        connect(&browser,&FileBrowser::changed,this,[&]{ if(!browser.entries().isEmpty())shown.append(browser.entries().size()); });
        QElapsedTimer clock; clock.start();
        browser.navigate(root.filePath(QStringLiteral("big")));
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),10000);
        qInfo()<<count<<"files shown in"<<clock.elapsed()<<"ms";
        QVERIFY(!shown.isEmpty());
        QCOMPARE(shown.first(),count);
        const auto entries=browser.entries();
        QCOMPARE(entries.first().toMap().value(QStringLiteral("name")).toString(),QStringLiteral("IMG_0000.jpg"));
        QCOMPARE(entries.last().toMap().value(QStringLiteral("name")).toString(),QStringLiteral("IMG_2999.jpg"));
    }
    // Hide lists a name in its folder's .hidden, which KDE and GNOME honor,
    // so the file keeps its name; Unhide takes it out again. A name starting
    // with a dot is hidden by its name and offers no Unhide.
    void hideAndUnhide() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QDir root(dir.path());
        for (const auto &name : {QStringLiteral("keep.txt"),QStringLiteral("tuck.txt"),QStringLiteral("spare.txt"),QStringLiteral(".dot.txt")}) {
            QFile f(root.filePath(name)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("test");
        }
        const auto list=root.filePath(QStringLiteral(".hidden"));
        { QFile f(list); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("other-app-entry\ntuck.txt\n"); }
        const auto names=[](const FileBrowser &b) {
            QStringList out; for (const auto &e : b.entries()) out.append(e.toMap().value(QStringLiteral("name")).toString());
            out.sort(); return out;
        };
        const auto listed=[&list] {
            QFile f(list); if (!f.open(QIODevice::ReadOnly)) return QStringList{};
            return QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'),Qt::SkipEmptyParts);
        };
        FileBrowser browser; browser.navigate(dir.path()); QTRY_VERIFY(!browser.busy());
        QCOMPARE(names(browser),(QStringList{QStringLiteral("keep.txt"),QStringLiteral("spare.txt")}));

        // The eye shows every hidden file, dimmed; only a listed one unhides.
        browser.setHidden(true); QTRY_VERIFY(!browser.busy());
        QVERIFY(entryNamed(browser,QStringLiteral("tuck.txt")).value(QStringLiteral("hidden")).toBool());
        QVERIFY(entryNamed(browser,QStringLiteral(".dot.txt")).value(QStringLiteral("hidden")).toBool());
        QVERIFY(!entryNamed(browser,QStringLiteral("keep.txt")).value(QStringLiteral("hidden")).toBool());
        browser.setSelectedPath(root.filePath(QStringLiteral(".dot.txt")));
        QVERIFY(!browser.canHide()); QVERIFY(!browser.canUnhide());
        browser.setSelectedPath(root.filePath(QStringLiteral("tuck.txt")));
        QVERIFY(!browser.canHide()); QVERIFY(browser.canUnhide());
        browser.setSelectedPath(root.filePath(QStringLiteral("keep.txt")));
        QVERIFY(browser.canHide()); QVERIFY(!browser.canUnhide());

        // Hiding two at once keeps what other applications listed.
        browser.selectPaths({root.filePath(QStringLiteral("keep.txt")),root.filePath(QStringLiteral("spare.txt"))});
        browser.hideSelected();
        QCOMPARE(listed(),(QStringList{QStringLiteral("other-app-entry"),QStringLiteral("tuck.txt"),QStringLiteral("keep.txt"),QStringLiteral("spare.txt")}));
        QVERIFY(browser.selectedPaths().isEmpty());
        QTRY_VERIFY(entryNamed(browser,QStringLiteral("keep.txt")).value(QStringLiteral("hidden")).toBool());
        browser.setHidden(false); QTRY_VERIFY(!browser.busy());
        QCOMPARE(names(browser),QStringList{});

        browser.setHidden(true); QTRY_VERIFY(!browser.busy());
        browser.selectPaths({root.filePath(QStringLiteral("tuck.txt")),root.filePath(QStringLiteral("keep.txt"))});
        QVERIFY(browser.canUnhide());
        browser.unhideSelected();
        QCOMPARE(listed(),(QStringList{QStringLiteral("other-app-entry"),QStringLiteral("spare.txt")}));
        QTRY_VERIFY(!entryNamed(browser,QStringLiteral("tuck.txt")).value(QStringLiteral("hidden")).toBool());
        browser.setHidden(false); QTRY_VERIFY(!browser.busy());
        QCOMPARE(names(browser),(QStringList{QStringLiteral("keep.txt"),QStringLiteral("tuck.txt")}));

        // An emptied list leaves no file behind.
        browser.setHidden(true); QTRY_VERIFY(!browser.busy());
        { QFile f(list); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("spare.txt\n"); }
        browser.refresh(); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(root.filePath(QStringLiteral("spare.txt"))); browser.unhideSelected();
        QVERIFY(!QFile::exists(list));

        // Nothing is offered where nothing can be written.
        QVERIFY(root.mkdir(QStringLiteral("locked")));
        { QFile f(root.filePath(QStringLiteral("locked/inside.txt"))); QVERIFY(f.open(QIODevice::WriteOnly)); }
        QVERIFY(QFile::setPermissions(root.filePath(QStringLiteral("locked")),QFileDevice::ReadOwner|QFileDevice::ExeOwner));
        auto unlock=qScopeGuard([&]{ QFile::setPermissions(root.filePath(QStringLiteral("locked")),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner); });
        browser.navigate(root.filePath(QStringLiteral("locked"))); QTRY_VERIFY(!browser.busy());
        browser.setSelectedPath(root.filePath(QStringLiteral("locked/inside.txt")));
        QVERIFY(!browser.canHide());
    }
    void browsing() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("TetteTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Files"));
        QDir root(dir.path());
        QVERIFY(root.mkdir(QStringLiteral("one")));
        QVERIFY(root.mkdir(QStringLiteral("two")));
        const QString first=dir.path()+QStringLiteral("/one");
        const QString second=dir.path()+QStringLiteral("/two");
        for(const auto &name : {QStringLiteral("a.txt"),QStringLiteral("z.txt"),QStringLiteral(".hidden")}) {
            QFile f(first+QLatin1Char('/')+name); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("test");
        }
        FileBrowser browser;
        QVERIFY(browser.places().isEmpty()); // no drive enumeration on Meta
        QQuickView view;
        view.setInitialProperties({{QStringLiteral("browser"), QVariant::fromValue(&browser)}});
        view.setSource(QUrl::fromLocalFile(QStringLiteral(FILES_PANE_SOURCE)));
        QCOMPARE(view.status(), QQuickView::Ready);
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(1000, 650);
        view.show();
        QElapsedTimer heartbeat; heartbeat.start();
        qint64 longestGap = 0;
        QTimer pulse;
        connect(&pulse, &QTimer::timeout, this, [&] {
            longestGap = std::max(longestGap, heartbeat.restart());
        });
        pulse.start(10);
        QSignalSpy placesChanged(&browser, &FileBrowser::placesChanged);
        QSignalSpy trashCounted(&browser, &FileBrowser::trashChanged);
        browser.open();
        // Trash's count and size come back later and note the Trash row; on
        // a machine whose Trash holds anything that changes Places, so they
        // settle before Places is taken as the starting point.
        QTRY_VERIFY_WITH_TIMEOUT(trashCounted.count() >= 2, 5000);
        QVERIFY(browser.places().size() >= 4);
        const auto initialPlaces = browser.places();
        const auto initialSignals = placesChanged.count();
        browser.navigate(first);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.busy(),5000);
        QVERIFY2(browser.error().isEmpty(),qPrintable(browser.error()));
        QCOMPARE(browser.entries().size(),2);
        QSignalSpy requests(&browser, &FileBrowser::openRequested);
        browser.openSelected(); QCOMPARE(requests.count(),0);
        browser.setSelectedPath(first+QStringLiteral("/a.txt"));
        browser.openSelected(); QCOMPARE(requests.count(),1); QVERIFY(browser.opening());
        QCOMPARE(requests[0][0].toUrl(),QUrl::fromLocalFile(first+QStringLiteral("/a.txt")));
        browser.openSelected(); QCOMPARE(requests.count(),1);
        browser.finishOpen(QStringLiteral("No associated application"));
        QVERIFY(!browser.opening()); QCOMPARE(browser.error(),QStringLiteral("No associated application"));
        browser.setSelectedPath(first+QStringLiteral("/missing.txt"));
        browser.openSelected(); QCOMPARE(requests.count(),1); QVERIFY(!browser.error().isEmpty());
        browser.setSelectedPath(QString());
        browser.setSortMode(1);
        QCOMPARE(browser.entries()[0].toMap().value(QStringLiteral("name")).toString(),QStringLiteral("z.txt"));
        browser.setFilter(QStringLiteral("a.")); QCOMPARE(browser.entries().size(),1);
        browser.setFilter(QString()); browser.setScroll(70);
        browser.addTab(); browser.navigate(second);
        QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.entries().size(),0);
        browser.selectTab(0); QCOMPARE(browser.path(),first); QCOMPARE(browser.scroll(),70.0);
        QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.entries().size(),2);
        browser.navigate(second); browser.back(); browser.forward(); browser.back();
        QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.path(),first); QCOMPARE(browser.entries().size(),2);
        browser.setHidden(true); QTRY_VERIFY(!browser.busy()); QCOMPARE(browser.entries().size(),3);
        browser.navigate(dir.path()+QStringLiteral("/missing"));
        QTRY_VERIFY(!browser.busy()); QVERIFY(!browser.error().isEmpty());
        browser.closeTab(1); QCOMPARE(browser.tabs().size(),1);
        browser.closeTab(0); QCOMPARE(browser.tabs().size(),1);
        QCOMPARE(browser.places(), initialPlaces);
        QCOMPARE(placesChanged.count(), initialSignals); // listings never rebuild Places
        QTest::qWait(100);
        QVERIFY2(longestGap < 500, qPrintable(QStringLiteral("UI heartbeat stalled for %1 ms").arg(longestGap)));
    }
};
QTEST_MAIN(FileBrowserTest)
#include "FileBrowserTest.moc"
