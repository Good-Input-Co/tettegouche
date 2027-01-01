#pragma once

#include <KBookmark>
#include <KBookmarkManager>
#include <KLocalizedString>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantList>
#include <memory>

// The places beside Files, kept where KDE keeps them, so a place added,
// renamed, hidden or moved here shows the same in Dolphin and in every Open
// dialog, and the other way round. Only local folders and Trash are places
// here: drives come from the hardware, and network and search places belong to
// Dolphin. Recent and the drives stand among the places where the person put
// them; KDE's list has no room for that order, so it is kept beside the places,
// in the same file, where every Files window sees it change.
class PlaceBook : public QObject
{
    Q_OBJECT
public:
    explicit PlaceBook(QObject *parent = nullptr) : QObject(parent) {}
    static QString file() {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/user-places.xbel");
    }
    static QString trashLocation() { return QStringLiteral("trash:/"); }

    // Reads the list again when something else, such as another Files window or
    // Dolphin, has changed it and word of that has not come yet, so a change
    // made here never writes over that one.
    void catchUp() {
        if (!m_manager || stampOfFile() == m_seen) return;
        m_manager.reset();
        manager();
        Q_EMIT changed();
    }
    // Every place in KDE's order, hidden ones too: id, label, path, icon,
    // hidden, and system for the ones KDE made rather than the person.
    QVariantList places() {
        QVariantList result;
        if (!QFile::exists(file()) && !m_manager) {
            for (const auto &standard : standards()) result.append(standard);
            return result;
        }
        const auto root = manager()->root();
        for (auto bookmark = root.first(); !bookmark.isNull(); bookmark = root.next(bookmark)) {
            const auto path = pathOf(bookmark);
            if (path.isEmpty()) continue;
            const bool system = bookmark.metaDataItem(QStringLiteral("isSystemItem")) == QLatin1String("true");
            result.append(QVariantMap{{QStringLiteral("id"), bookmark.address()},
                {QStringLiteral("label"), system ? standardLabel(path, bookmark.text()) : bookmark.text()},
                {QStringLiteral("path"), path}, {QStringLiteral("icon"), bookmark.icon().isEmpty() ? QStringLiteral("folder") : bookmark.icon()},
                {QStringLiteral("hidden"), bookmark.metaDataItem(QStringLiteral("IsHidden")) == QLatin1String("true")},
                {QStringLiteral("system"), system}});
        }
        return result;
    }
    bool contains(const QString &path) {
        for (const auto &place : places()) if (place.toMap().value(QStringLiteral("path")).toString() == path) return true;
        return false;
    }
    // A local folder, at the end, named for itself; one already there is left.
    bool add(const QString &path) {
        catchUp();
        const auto clean = QDir::cleanPath(path);
        if (!QDir::isAbsolutePath(clean) || !QFileInfo(clean).isDir() || contains(clean)) return false;
        auto root = manager(true)->root();
        const auto name = clean == QStringLiteral("/") ? clean : QFileInfo(clean).fileName();
        auto bookmark = root.addBookmark(name, QUrl::fromLocalFile(clean), QStringLiteral("folder"));
        stamp(bookmark);
        return save();
    }
    void rename(const QString &id, const QString &text) {
        const auto name = text.trimmed();
        if (name.isEmpty()) return;
        auto bookmark = current(id);
        if (bookmark.isNull()) return;
        bookmark.setFullText(name);
        // KDE names its own places in each language; once renamed, the name
        // is the person's.
        bookmark.setMetaDataItem(QStringLiteral("isSystemItem"), QStringLiteral("false"));
        save();
    }
    void setHidden(const QString &id, bool hidden) {
        auto bookmark = current(id);
        if (bookmark.isNull()) return;
        bookmark.setMetaDataItem(QStringLiteral("IsHidden"), hidden ? QStringLiteral("true") : QStringLiteral("false"));
        save();
    }
    // A folder the person keeps here moved or renamed in Files: its place goes
    // with it, and its name too where it was the folder's. KDE's own places
    // stand for a kind of folder and stay.
    void follow(const QString &from, const QString &to) {
        if (at(from).isNull() || QFileInfo::exists(from) || !QFileInfo(to).isDir()) return;
        catchUp();
        auto bookmark = at(from);
        if (bookmark.isNull() || bookmark.metaDataItem(QStringLiteral("isSystemItem")) == QLatin1String("true")) return;
        if (bookmark.text() == QFileInfo(from).fileName()) bookmark.setFullText(QFileInfo(to).fileName());
        bookmark.setUrl(QUrl::fromLocalFile(to));
        save();
    }
    // Only a place the person added goes; KDE's own are hidden instead.
    void remove(const QString &id) {
        auto bookmark = current(id);
        if (bookmark.isNull() || bookmark.metaDataItem(QStringLiteral("isSystemItem")) == QLatin1String("true")) return;
        bookmark.parentGroup().deleteBookmark(bookmark);
        save();
    }
    // Moves a place before another, or to the end when there is none.
    void move(const QString &id, const QString &beforeId) {
        const auto path = pathOf(find(id)), before = pathOf(find(beforeId));
        catchUp();
        if (!beforeId.isEmpty() && at(before).isNull()) return;
        if (shift(at(path).address(), beforeId.isEmpty() ? QString() : at(before).address())) save();
    }
    // The whole side bar's order as the person arranged it, by each row's key,
    // or nothing while they have not.
    QStringList order() {
        if (!QFile::exists(file()) && !m_manager) return {};
        const auto kept = QJsonDocument::fromJson(manager()->root().metaDataItem(orderItem()).toUtf8()).array();
        QStringList keys;
        for (const auto &key : kept) keys.append(key.toString());
        return keys;
    }
    // Keeps that order and, when the row moved is a place KDE keeps, moves it
    // in KDE's list too.
    void arrange(const QStringList &order, const QString &id, const QString &beforeId) {
        if (!id.isEmpty()) shift(id, beforeId);
        auto root = manager(true)->root();
        root.setMetaDataItem(orderItem(), QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(order)).toJson(QJsonDocument::Compact)));
        save();
    }
    // Rows of Files' side bar that are not places KDE keeps (Recent, a
    // drive, a phone), hidden or shown by the person, by the row's key. A
    // drive shown here stays shown though Dolphin hides it. Dolphin ignores
    // the list.
    QVariantMap rowsHidden() {
        if (!QFile::exists(file()) && !m_manager) return {};
        return QJsonDocument::fromJson(manager()->root().metaDataItem(hiddenItem()).toUtf8()).object().toVariantMap();
    }
    void setRowHidden(const QString &key, bool hidden) {
        if (key.isEmpty()) return;
        auto rows = rowsHidden();
        if (rows.contains(key) && rows.value(key).toBool() == hidden) return;
        rows.insert(key, hidden);
        auto root = manager(true)->root();
        root.setMetaDataItem(hiddenItem(), QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(rows)).toJson(QJsonDocument::Compact)));
        save();
    }

Q_SIGNALS:
    void changed();

private:
    // When the list was last written, and how long it was then.
    static std::pair<QDateTime, qint64> stampOfFile() {
        const QFileInfo info(file());
        return {info.lastModified(), info.size()};
    }
    // The place an id named, in the list as it is now: an id is a spot in the
    // list, so after a change elsewhere the place is found by its folder.
    KBookmark current(const QString &id) {
        const auto path = pathOf(find(id));
        catchUp();
        const auto same = find(id);
        return path.isEmpty() || pathOf(same) == path ? same : at(path);
    }
    KBookmark at(const QString &path) {
        if (!QFile::exists(file()) && !m_manager) return {};
        const auto root = manager()->root();
        for (auto b = root.first(); !path.isEmpty() && !b.isNull(); b = root.next(b)) if (pathOf(b) == path) return b;
        return {};
    }
    static QString orderItem() { return QStringLiteral("TettegoucheOrder"); }
    static QString hiddenItem() { return QStringLiteral("TettegoucheHidden"); }
    bool shift(const QString &id, const QString &beforeId) {
        if (id == beforeId) return false;
        auto bookmark = find(id);
        if (bookmark.isNull()) return false;
        auto root = manager()->root();
        KBookmark after;
        if (beforeId.isEmpty()) {
            for (auto b = root.first(); !b.isNull(); b = root.next(b)) after = b;
        } else {
            const auto before = find(beforeId);
            if (before.isNull()) return false;
            after = root.previous(before);
        }
        return after != bookmark && root.moveBookmark(bookmark, after);
    }
    // KDE's standard places, as Dolphin makes them on a new account; the
    // ones Files did not show before start hidden.
    static QVariantList standards() {
        QVariantList result;
        const auto add = [&result](const QString &path, const QString &icon, bool hidden) {
            if (path.isEmpty()) return;
            result.append(QVariantMap{{QStringLiteral("id"), QString(QStringLiteral("standard:") + path)},
                {QStringLiteral("label"), standardLabel(path, QFileInfo(path).fileName())}, {QStringLiteral("path"), path},
                {QStringLiteral("icon"), icon}, {QStringLiteral("hidden"), hidden}, {QStringLiteral("system"), true}});
        };
        add(QDir::homePath(), QStringLiteral("user-home"), false);
        add(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), QStringLiteral("user-desktop"), true);
        add(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), QStringLiteral("folder-documents"), false);
        add(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), QStringLiteral("folder-download"), false);
        add(QStandardPaths::writableLocation(QStandardPaths::MusicLocation), QStringLiteral("folder-music"), true);
        add(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation), QStringLiteral("folder-pictures"), false);
        add(QStandardPaths::writableLocation(QStandardPaths::MoviesLocation), QStringLiteral("folder-videos"), true);
        add(trashLocation(), QStringLiteral("user-trash"), false);
        // Two standard folders can be the same one, such as Home.
        QStringList seen;
        result.removeIf([&seen](const QVariant &place) {
            const auto path = place.toMap().value(QStringLiteral("path")).toString();
            if (seen.contains(path)) return true;
            seen.append(path);
            return false;
        });
        return result;
    }
    static QString standardLabel(const QString &path, const QString &fallback) {
        if (path == trashLocation()) return i18n("Trash");
        if (path == QDir::homePath()) return i18n("Home");
        const std::pair<QStandardPaths::StandardLocation, QString> names[] = {
            {QStandardPaths::DesktopLocation, i18n("Desktop")}, {QStandardPaths::DocumentsLocation, i18n("Documents")},
            {QStandardPaths::DownloadLocation, i18n("Downloads")}, {QStandardPaths::MusicLocation, i18n("Music")},
            {QStandardPaths::PicturesLocation, i18n("Pictures")}, {QStandardPaths::MoviesLocation, i18n("Videos")}};
        for (const auto &[location, name] : names)
            if (QStandardPaths::writableLocation(location) == path) return name;
        return fallback;
    }
    // A place's folder, or Trash; anything else is not a place here.
    static QString pathOf(const KBookmark &bookmark) {
        if (bookmark.isGroup() || bookmark.isSeparator()) return {};
        if (!bookmark.metaDataItem(QStringLiteral("OnlyInApp")).isEmpty()) return {};
        if (!bookmark.metaDataItem(QStringLiteral("UDI")).isEmpty()) return {};
        const auto url = bookmark.url();
        if (url.scheme() == QLatin1String("trash")) return trashLocation();
        return url.isLocalFile() ? QDir::cleanPath(url.toLocalFile()) : QString();
    }
    KBookmarkManager *manager(bool seed = false) {
        if (!m_manager) {
            const bool fresh = !QFile::exists(file());
            QDir().mkpath(QFileInfo(file()).path());
            m_seen = stampOfFile();
            m_manager = std::make_unique<KBookmarkManager>(file());
            connect(m_manager.get(), &KBookmarkManager::changed, this, [this] { m_seen = stampOfFile(); Q_EMIT changed(); });
            // A first change writes KDE's standard places before it, as
            // Dolphin would have, so the file never holds less than they do.
            if (fresh && seed) {
                auto root = m_manager->root();
                for (const auto &standard : standards()) {
                    const auto map = standard.toMap();
                    const auto path = map.value(QStringLiteral("path")).toString();
                    auto bookmark = root.addBookmark(map.value(QStringLiteral("label")).toString(),
                        path == trashLocation() ? QUrl(path) : QUrl::fromLocalFile(path), map.value(QStringLiteral("icon")).toString());
                    stamp(bookmark);
                    bookmark.setMetaDataItem(QStringLiteral("isSystemItem"), QStringLiteral("true"));
                    if (map.value(QStringLiteral("hidden")).toBool()) bookmark.setMetaDataItem(QStringLiteral("IsHidden"), QStringLiteral("true"));
                }
            }
        }
        return m_manager.get();
    }
    // The identity KDE's places keep for each place, in its own form.
    void stamp(KBookmark &bookmark) {
        static int count = 0;
        bookmark.setMetaDataItem(QStringLiteral("ID"),
            QString::number(QDateTime::currentSecsSinceEpoch()) + QLatin1Char('/') + QString::number(count++));
    }
    KBookmark find(const QString &id) {
        if (id.startsWith(QLatin1String("standard:"))) {
            // A standard place before the file exists: write the file, then
            // find the place by its folder.
            const auto path = id.mid(9);
            const auto root = manager(true)->root();
            for (auto b = root.first(); !b.isNull(); b = root.next(b)) if (pathOf(b) == path) return b;
            return {};
        }
        const auto bookmark = manager()->findByAddress(id);
        return pathOf(bookmark).isEmpty() ? KBookmark() : bookmark;
    }
    bool save() {
        const bool saved = m_manager->save(false);
        m_seen = stampOfFile();
        Q_EMIT changed();
        return saved;
    }
    std::unique_ptr<KBookmarkManager> m_manager;
    std::pair<QDateTime, qint64> m_seen;
};
