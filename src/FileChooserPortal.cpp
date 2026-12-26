/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "FileChooserPortal.h"

#include <KLocalizedString>
#include <KService>

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QUrl>

#include <utility>

QDBusArgument &operator<<(QDBusArgument &argument, const PickRule &rule)
{
    argument.beginStructure();
    argument << rule.kind << rule.pattern;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PickRule &rule)
{
    argument.beginStructure();
    argument >> rule.kind >> rule.pattern;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PickFilter &filter)
{
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PickFilter &filter)
{
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PickChoiceOption &option)
{
    argument.beginStructure();
    argument << option.id << option.label;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PickChoiceOption &option)
{
    argument.beginStructure();
    argument >> option.id >> option.label;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PickChoice &choice)
{
    argument.beginStructure();
    argument << choice.id << choice.label << choice.options << choice.initial;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PickChoice &choice)
{
    argument.beginStructure();
    argument >> choice.id >> choice.label >> choice.options >> choice.initial;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PickChosen &chosen)
{
    argument.beginStructure();
    argument << chosen.id << chosen.option;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PickChosen &chosen)
{
    argument.beginStructure();
    argument >> chosen.id >> chosen.option;
    argument.endStructure();
    return argument;
}

namespace
{
// The object the portal names for each request, through which it can
// withdraw it while it is still open.
class PickRequest final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Request")
public:
    PickRequest(std::function<void()> close, QObject *parent)
        : QObject(parent), m_close(std::move(close)) {}
public Q_SLOTS:
    void Close() { if (m_close) m_close(); }
private:
    std::function<void()> m_close;
};

// A value from the options, as the portal sends it: a plain value, or one
// still in its D-Bus form.
template<typename T>
T optionValue(const QVariantMap &options, const QString &key)
{
    const QVariant value = options.value(key);
    if (!value.isValid()) return T();
    if (value.userType() == qMetaTypeId<QDBusArgument>()) return qdbus_cast<T>(value.value<QDBusArgument>());
    return value.value<T>();
}

// A path sent as bytes ending in a nul.
QString pathOption(const QVariantMap &options, const QString &key)
{
    QByteArray bytes = optionValue<QByteArray>(options, key);
    while (bytes.endsWith('\0')) bytes.chop(1);
    return QFile::decodeName(bytes);
}

// Whether a file type is pictures alone: every rule an image type or the
// ending of a picture.
bool picturesOnly(const PickFilter &filter)
{
    static const QStringList endings{QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
        QStringLiteral("gif"), QStringLiteral("webp"), QStringLiteral("bmp"), QStringLiteral("svg"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("heic"), QStringLiteral("avif"),
        QStringLiteral("jxl"), QStringLiteral("ico"), QStringLiteral("xcf"), QStringLiteral("raw")};
    if (filter.rules.isEmpty()) return false;
    for (const PickRule &rule : filter.rules) {
        if (rule.kind == 1) {
            if (!rule.pattern.startsWith(QLatin1String("image/"))) return false;
        } else {
            const QString ending = rule.pattern.section(QLatin1Char('.'), -1).toLower();
            if (!rule.pattern.startsWith(QLatin1String("*.")) || !endings.contains(ending)) return false;
        }
    }
    return true;
}

// A name pattern's plain ending: "png" for "*.png", and for "*.[pP][nN][gG]",
// as browsers write one that takes either case. Empty for any other pattern.
QString endingOf(const QString &pattern)
{
    if (!pattern.startsWith(QLatin1String("*."))) return {};
    QString ending;
    for (qsizetype i = 2; i < pattern.size(); ++i) {
        QChar letter = pattern.at(i);
        if (letter == QLatin1Char('[')) {
            if (i + 3 >= pattern.size() || pattern.at(i + 3) != QLatin1Char(']')
                || pattern.at(i + 1).toLower() != pattern.at(i + 2).toLower()) return {};
            letter = pattern.at(i + 1);
            i += 3;
        }
        if (!letter.isLetterOrNumber() && !QStringLiteral(".-_+").contains(letter)) return {};
        ending.append(letter.toLower());
    }
    return ending;
}

// The endings a file type's names have, and the one a new name is given:
// the usual one of the kind of file it is, and none where the type holds
// several kinds, as "All pictures" does.
std::pair<QStringList, QString> endingsOf(const PickFilter &filter)
{
    const QMimeDatabase types;
    QStringList endings;
    for (const PickRule &rule : filter.rules) {
        const QString ending = rule.kind == 1 ? types.mimeTypeForName(rule.pattern).preferredSuffix() : endingOf(rule.pattern);
        // A rule with no ending of its own takes names of any kind.
        if (ending.isEmpty()) return {};
        if (!endings.contains(ending)) endings.append(ending);
    }
    QString kind, usual;
    for (const QString &ending : std::as_const(endings)) {
        const QMimeType type = types.mimeTypeForFile(QStringLiteral("a.") + ending, QMimeDatabase::MatchExtension);
        const QString name = type.isDefault() ? ending : type.name();
        if (kind.isEmpty()) {
            kind = name;
            usual = endings.contains(type.preferredSuffix()) ? type.preferredSuffix() : ending;
        } else if (kind != name) {
            return {endings, {}};
        }
    }
    return {endings, usual};
}

QVariantMap filterMap(const PickFilter &filter)
{
    QStringList patterns, mimeTypes;
    for (const PickRule &rule : filter.rules) (rule.kind == 1 ? mimeTypes : patterns).append(rule.pattern);
    const auto [endings, ending] = endingsOf(filter);
    return {{QStringLiteral("name"), filter.name}, {QStringLiteral("patterns"), patterns},
            {QStringLiteral("mimeTypes"), mimeTypes}, {QStringLiteral("endings"), endings},
            {QStringLiteral("ending"), ending}};
}

void registerTypes()
{
    static bool done = false;
    if (done) return;
    done = true;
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
    qDBusRegisterMetaType<QList<QByteArray>>();
}
}

FileChooserPortal::FileChooserPortal(Ask ask, Withdraw withdraw, QObject *parent)
    : QObject(parent), m_ask(std::move(ask)), m_withdraw(std::move(withdraw))
{
    registerTypes();
}

bool FileChooserPortal::publish(QDBusConnection bus)
{
    if (!bus.registerObject(QString::fromLatin1(ObjectPath), this,
                            QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties))
        return false;
    if (bus.registerService(QString::fromLatin1(ServiceName))) return true;
    bus.unregisterObject(QString::fromLatin1(ObjectPath));
    return false;
}

QString FileChooserPortal::applicationName(const QString &appId)
{
    if (appId.isEmpty()) return {};
    KService::Ptr service = KService::serviceByDesktopName(appId);
    if (!service) service = KService::serviceByStorageId(appId + QStringLiteral(".desktop"));
    if (!service) service = KService::serviceByDesktopName(appId.toLower());
    return service ? service->name() : QString();
}

QVariantMap FileChooserPortal::readRequest(const QString &handle, const QString &kind, const QString &appId,
                                           const QVariantMap &options)
{
    registerTypes();
    const QList<PickFilter> filters = optionValue<QList<PickFilter>>(options, QStringLiteral("filters"));
    const PickFilter current = optionValue<PickFilter>(options, QStringLiteral("current_filter"));
    // The type to start on: the one asked for where it is among the
    // types, else the first. One asked for that is not among them is added.
    QList<PickFilter> offered = filters;
    int start = offered.isEmpty() ? -1 : 0;
    if (!current.rules.isEmpty()) {
        start = -1;
        for (int i = 0; i < offered.size(); ++i) {
            if (offered.at(i).name == current.name) { start = i; break; }
        }
        if (start < 0) { offered.prepend(current); start = 0; }
    }
    QVariantList filterList;
    for (const PickFilter &filter : std::as_const(offered)) filterList.append(filterMap(filter));

    const bool multiple = kind == QLatin1String("open") && options.value(QStringLiteral("multiple")).toBool();
    const bool directory = (kind == QLatin1String("open") && options.value(QStringLiteral("directory")).toBool())
        || kind == QLatin1String("saveFiles");
    QString name = options.value(QStringLiteral("current_name")).toString();
    QString folder = pathOption(options, QStringLiteral("current_folder"));
    const QString currentFile = pathOption(options, QStringLiteral("current_file"));
    if (kind == QLatin1String("save") && !currentFile.isEmpty()) {
        const QFileInfo file(currentFile);
        if (name.isEmpty()) name = file.fileName();
        if (folder.isEmpty()) folder = file.absolutePath();
    }
    // A page's or a song's title can hold what no file's name can.
    name.replace(QLatin1Char('/'), QLatin1Char('-'));
    // Whether it is there is asked later, away from the screen: a drive that
    // has stopped answering would hold everything still.
    if (!QDir::isAbsolutePath(folder)) folder.clear();
    QStringList files;
    for (const QByteArray &bytes : optionValue<QList<QByteArray>>(options, QStringLiteral("files"))) {
        QByteArray plain = bytes;
        while (plain.endsWith('\0')) plain.chop(1);
        const QString file = QFileInfo(QFile::decodeName(plain)).fileName();
        if (!file.isEmpty()) files.append(file);
    }

    // What the application wants, in Search's words: pictures where the
    // type it starts on takes only pictures.
    const bool pictures = start >= 0 && picturesOnly(offered.at(start));
    QString heading;
    if (kind == QLatin1String("saveFiles")) heading = i18n("Choose where to save");
    else if (kind == QLatin1String("save")) heading = pictures ? i18n("Save a picture") : i18n("Save a file");
    else if (directory) heading = i18n("Choose a folder");
    else if (multiple) heading = pictures ? i18n("Open pictures") : i18n("Open files");
    else heading = pictures ? i18n("Open a picture") : i18n("Open a file");
    // An application's own word for the button, without its mnemonic mark.
    QString accept = options.value(QStringLiteral("accept_label")).toString();
    accept.replace(QLatin1String("__"), QLatin1String("\x01"));
    accept.remove(QLatin1Char('_'));
    accept.replace(QLatin1Char('\x01'), QLatin1Char('_'));

    return {{QStringLiteral("handle"), handle},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("heading"), heading},
            {QStringLiteral("app"), applicationName(appId)},
            {QStringLiteral("appId"), appId},
            {QStringLiteral("multiple"), multiple},
            {QStringLiteral("directory"), directory},
            {QStringLiteral("filters"), filterList},
            {QStringLiteral("filter"), start},
            {QStringLiteral("name"), name},
            {QStringLiteral("folder"), folder},
            {QStringLiteral("accept"), accept.trimmed()},
            {QStringLiteral("files"), files}};
}

uint FileChooserPortal::take(const QString &kind, const QDBusObjectPath &handle, const QString &appId,
                             const QVariantMap &options)
{
    const QString key = handle.path();
    // The same handle twice: the first is given up.
    if (m_pending.contains(key)) answer(key, Cancelled);
    Pending pending;
    pending.kind = kind;
    pending.filters = optionValue<QList<PickFilter>>(options, QStringLiteral("filters"));
    const PickFilter current = optionValue<PickFilter>(options, QStringLiteral("current_filter"));
    if (!current.rules.isEmpty()) {
        bool listed = false;
        for (const PickFilter &filter : std::as_const(pending.filters)) listed = listed || filter.name == current.name;
        if (!listed) pending.filters.prepend(current);
    }
    pending.choices = optionValue<QList<PickChoice>>(options, QStringLiteral("choices"));
    const QVariantMap request = readRequest(key, kind, appId, options);
    pending.files = request.value(QStringLiteral("files")).toStringList();
    if (kind == QLatin1String("saveFiles") && pending.files.isEmpty()) return Failed;
    setDelayedReply(true);
    pending.message = message();
    pending.bus = connection().name();
    auto *object = new PickRequest([this, key] {
        if (!m_pending.contains(key)) return;
        if (m_withdraw) m_withdraw(key);
        answer(key, Cancelled);
    }, this);
    if (connection().registerObject(key, object, QDBusConnection::ExportAllSlots)) pending.request = object;
    else delete object;
    m_pending.insert(key, pending);
    if (m_ask) m_ask(request);
    return Cancelled;
}

uint FileChooserPortal::OpenFile(const QDBusObjectPath &handle, const QString &app_id, const QString &,
                                 const QString &, const QVariantMap &options, QVariantMap &)
{
    return take(QStringLiteral("open"), handle, app_id, options);
}

uint FileChooserPortal::SaveFile(const QDBusObjectPath &handle, const QString &app_id, const QString &,
                                 const QString &, const QVariantMap &options, QVariantMap &)
{
    return take(QStringLiteral("save"), handle, app_id, options);
}

uint FileChooserPortal::SaveFiles(const QDBusObjectPath &handle, const QString &app_id, const QString &,
                                  const QString &, const QVariantMap &options, QVariantMap &)
{
    return take(QStringLiteral("saveFiles"), handle, app_id, options);
}

void FileChooserPortal::answer(const QString &handle, uint response, const QStringList &paths, int filter)
{
    const auto found = m_pending.constFind(handle);
    if (found == m_pending.cend()) return;
    const Pending pending = *found;
    m_pending.erase(found);
    QDBusConnection bus(pending.bus);
    if (pending.request) {
        bus.unregisterObject(handle);
        pending.request->deleteLater();
    }
    QVariantMap results;
    if (response == Chosen) {
        QStringList uris;
        if (pending.kind == QLatin1String("saveFiles")) {
            const QString folder = paths.value(0);
            for (const QString &file : pending.files)
                uris.append(QUrl::fromLocalFile(QDir(folder).filePath(file)).toString(QUrl::FullyEncoded));
        } else {
            for (const QString &path : paths) uris.append(QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded));
        }
        if (uris.isEmpty()) response = Cancelled;
        results.insert(QStringLiteral("uris"), uris);
        if (filter >= 0 && filter < pending.filters.size())
            results.insert(QStringLiteral("current_filter"), QVariant::fromValue(pending.filters.at(filter)));
        // Choices are answered with the option each started on.
        if (!pending.choices.isEmpty()) {
            QList<PickChosen> chosen;
            for (const PickChoice &choice : pending.choices) chosen.append({choice.id, choice.initial});
            results.insert(QStringLiteral("choices"), QVariant::fromValue(chosen));
        }
        if (response != Chosen) results.clear();
    }
    bus.send(pending.message.createReply({QVariant::fromValue(response), results}));
}

#include "FileChooserPortal.moc"
