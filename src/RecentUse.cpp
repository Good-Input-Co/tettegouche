/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "RecentUse.h"
#include "UseRecord.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KIO/OpenUrlJob>
#include <KIO/StatJob>
#include <KService>
#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/Terms>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QSet>
#include <QUrl>

#include <algorithm>

#include <sys/stat.h>

namespace
{
const QString ApplicationScheme = QStringLiteral("applications:");
const QString OwnApplication = QStringLiteral("io.github.carlsonjm.Tettegouche.desktop");
const QString Application = QStringLiteral("application");
const QString File = QStringLiteral("file");
}

RecentUse::RecentUse(QObject *parent)
    : QAbstractListModel(parent)
    , m_reader(&RecentUse::readRecord)
    , m_places(&DistantPlaces::now)
    , m_asker(&RecentUse::askElsewhere)
{
    // Answers that come together are shown together.
    m_showAnswers.setSingleShot(true);
    m_showAnswers.setInterval(30);
    connect(&m_showAnswers, &QTimer::timeout, this, &RecentUse::rebuild);
}

int RecentUse::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant RecentUse::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }
    const Item &item = m_items.at(index.row());
    switch (role) {
    case NameRole:
        return item.name;
    case IconRole:
        return item.icon;
    case ThumbnailRole:
        return item.thumbnail;
    case KindRole:
        return item.kind;
    case WhereRole:
        return item.where;
    case WhenRole:
        return item.lastUsed ? QDateTime::fromSecsSinceEpoch(item.lastUsed) : QDateTime();
    default:
        return {};
    }
}

QHash<int, QByteArray> RecentUse::roleNames() const
{
    return {
        {NameRole, QByteArrayLiteral("name")},
        {IconRole, QByteArrayLiteral("icon")},
        {ThumbnailRole, QByteArrayLiteral("thumbnail")},
        {KindRole, QByteArrayLiteral("kind")},
        {WhereRole, QByteArrayLiteral("where")},
        {WhenRole, QByteArrayLiteral("when")},
    };
}

void RecentUse::setWithheld(bool withheld)
{
    if (m_withheld == withheld) {
        return;
    }
    m_withheld = withheld;
    rebuild();
}

void RecentUse::setOffered(bool applications, bool files)
{
    if (m_applicationsOffered == applications && m_filesOffered == files) {
        return;
    }
    m_applicationsOffered = applications;
    m_filesOffered = files;
    rebuild();
}

void RecentUse::refresh()
{
    m_record = m_reader ? m_reader() : QList<Used>{};
    // Asked afresh, and shown as last answered until then, so nothing moves
    // under a finger. A place that has yet to answer is asked nothing more
    // until it does, and none of its files are shown.
    m_answers.removeIf([this](const auto &answer) { return !m_answered.contains(answer.key()); });
    m_answered.clear();
    const QStringList asking = m_asking.keys();
    m_silent = QSet<QString>(asking.cbegin(), asking.cend());
    m_toAsk.clear();
    m_toOpen.clear();
    rebuild();
}

void RecentUse::refilter()
{
    rebuild();
}

void RecentUse::rebuild()
{
    // Afresh each time: a drive can be put in place while Search is closed,
    // and a window changing asks for this too.
    m_distant = m_places();
    QVector<Item> applications;
    QVector<Item> files;
    if (!m_withheld) {
        QList<Used> record = m_record;
        std::stable_sort(record.begin(), record.end(), [](const Used &left, const Used &right) {
            return left.lastUsed > right.lastUsed;
        });
        QSet<QString> seen;
        const QMimeDatabase mimes;
        for (const Used &used : std::as_const(record)) {
            const bool applicationsFull = !m_applicationsOffered || applications.size() >= ApplicationsKept;
            const bool filesFull = !m_filesOffered || files.size() >= FilesKept;
            if (applicationsFull && filesFull) {
                break;
            }
            if (used.resource.startsWith(ApplicationScheme)) {
                if (applicationsFull) {
                    continue;
                }
                const auto service = KService::serviceByStorageId(used.resource.mid(ApplicationScheme.size()));
                if (!service || !service->isApplication() || service->noDisplay()
                    || service->name().trimmed().isEmpty()) {
                    continue;
                }
                const QString id = service->storageId();
                if (id.compare(OwnApplication, Qt::CaseInsensitive) == 0 || seen.contains(id)) {
                    continue;
                }
                seen.insert(id);
                if (m_excluded && m_excluded(id, service->name().trimmed())) {
                    continue;
                }
                applications.append({Application, service->name().trimmed(), service->icon(), {}, id, {}, {}, {},
                                     used.lastUsed});
                continue;
            }
            if (filesFull) {
                continue;
            }
            const QUrl url = QUrl::fromUserInput(used.resource, QString(), QUrl::AssumeLocalFile);
            if (!url.isLocalFile()) {
                continue;
            }
            // A folder belongs to Files, and a file that is gone or hidden is
            // not offered.
            const QString path = QDir::cleanPath(url.toLocalFile());
            const QString name = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
            if (name.startsWith(QLatin1Char('.')) || seen.contains(path)) {
                continue;
            }
            // One on a drive that may not answer is offered once it has.
            const QString place = m_distant.placeOf(path);
            Answer answer;
            if (place.isEmpty()) {
                const QFileInfo info(path);
                answer.isFile = info.isFile();
                answer.modified = answer.isFile ? info.lastModified().toMSecsSinceEpoch() : 0;
            } else {
                if (!m_answered.contains(path)) {
                    ask(place, path);
                }
                if (!m_silent.contains(place)) {
                    answer = m_answers.value(path);
                }
            }
            if (!answer.isFile) {
                continue;
            }
            seen.insert(path);
            // Its kind is told from its name there, not by reading it; one its
            // name doesn't tell is left for KDE to find as it opens.
            const QMimeType kind = mimes.mimeTypeForFile(path,
                place.isEmpty() ? QMimeDatabase::MatchDefault : QMimeDatabase::MatchExtension);
            const QString mimeType = !place.isEmpty() && kind.isDefault() ? QString() : kind.name();
            const QString thumbnail = m_thumbnails ? m_thumbnails(path, mimeType, answer.modified) : QString();
            // Where it is, by its folder's name; a file at home says only when.
            const QString folder = path.left(path.size() - name.size() - 1);
            const QString where = folder == QDir::homePath() ? QString() : folder.mid(folder.lastIndexOf(QLatin1Char('/')) + 1);
            files.append({File, name, kind.iconName(), thumbnail, {}, path,
                          mimeType, where, used.lastUsed});
        }
    }
    const QVector<Item> items = applications + files;
    const bool countChanges = items.size() != m_items.size() || applications.size() != m_applicationCount;
    beginResetModel();
    m_items = items;
    m_applicationCount = applications.size();
    endResetModel();
    if (countChanges) {
        Q_EMIT countChanged();
    }
}

void RecentUse::ask(const QString &place, const QString &path)
{
    QStringList &waiting = m_toAsk[place];
    if (!waiting.contains(path) && m_asking.value(place) != path) {
        waiting.append(path);
    }
    askNext(place);
}

void RecentUse::askNext(const QString &place)
{
    // One question at a time to each place, and to few places at once: KDE
    // asks at most five of anything for a whole program, Files' folders
    // among them, and a silent place keeps its one for as long as it is silent.
    const bool opening = m_toOpen.contains(place);
    if (m_asking.contains(place) || m_asking.size() >= PlacesAsked
        || (!opening && m_toAsk.value(place).isEmpty())) {
        return;
    }
    // What the person is waiting for goes first.
    const QString path = opening ? m_toOpen.value(place).item.path : m_toAsk[place].takeFirst();
    m_asking.insert(place, path);
    m_asker(this, path, [this, place, path](const Answer &answer) {
        m_asking.remove(place);
        const bool wasSilent = m_silent.remove(place);
        const Answer before = m_answers.value(path);
        m_answers.insert(path, answer);
        m_answered.insert(path);
        if (wasSilent || before.isFile != answer.isFile || before.modified != answer.modified) {
            m_showAnswers.start();
        }
        if (m_toOpen.contains(place) && m_toOpen.value(place).item.path == path) {
            const Opening asked = m_toOpen.take(place);
            // One answered long after is no longer what the person is doing.
            if (answer.isFile && !asked.until.hasExpired()) {
                openFile(asked.item);
            }
        }
        const QStringList waiting = QStringList(place) + m_toOpen.keys() + m_toAsk.keys();
        for (const QString &next : waiting) {
            askNext(next);
        }
    });
}

void RecentUse::askElsewhere(RecentUse *recent, const QString &path, const Answered &answered)
{
    auto *job = KIO::stat(QUrl::fromLocalFile(path), KIO::StatJob::SourceSide,
                          KIO::StatBasic | KIO::StatResolveSymlink | KIO::StatTime, KIO::HideProgressInfo);
    job->setUiDelegate(nullptr);
    connect(job, &KJob::result, recent, [job, answered] {
        const KIO::UDSEntry entry = job->statResult();
        const bool isFile = !job->error() && S_ISREG(entry.numberValue(KIO::UDSEntry::UDS_FILE_TYPE, 0));
        answered({isFile, isFile ? entry.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME, 0) * 1000 : 0});
    });
}

QString RecentUse::kindFor(int row) const
{
    return row >= 0 && row < m_items.size() ? m_items.at(row).kind : QString();
}

QString RecentUse::applicationFor(int row) const
{
    if (row < 0 || row >= m_items.size()) {
        return {};
    }
    const Item &item = m_items.at(row);
    if (item.kind == Application) {
        return item.applicationId;
    }
    const auto service = KApplicationTrader::preferredService(item.mimeType);
    return service ? service->storageId() : QString();
}

bool RecentUse::open(int row)
{
    if (row < 0 || row >= m_items.size()) {
        return false;
    }
    const Item item = m_items.at(row);
    if (item.kind == Application) {
        const auto service = KService::serviceByStorageId(item.applicationId);
        if (!service) {
            return false;
        }
        auto *job = new KIO::ApplicationLauncherJob(service, this);
        job->start();
        noteApplicationUsed(item.applicationId);
        return true;
    }
    // Gone since the record was read: nothing opens. On a drive that may not
    // answer, that is known only once it has.
    m_distant = m_places();
    const QString place = m_distant.placeOf(item.path);
    if (!place.isEmpty()) {
        m_toOpen.insert(place, {item, QDeadlineTimer(OpenWait)});
        askNext(place);
        return true;
    }
    if (!QFileInfo(item.path).isFile()) {
        return false;
    }
    openFile(item);
    return true;
}

void RecentUse::openFile(const Item &item)
{
    const QUrl url = QUrl::fromLocalFile(item.path);
    auto *job = new KIO::OpenUrlJob(url, item.mimeType, this);
    job->setRunExecutables(false);
    job->setShowOpenOrExecuteDialog(false);
    job->start();
    noteUsed(url.toString());
}

QList<RecentUse::Used> RecentUse::readRecord()
{
    using namespace KActivities::Stats;
    using namespace KActivities::Stats::Terms;
    // The current activity is asked of KDE's activity service directly. The
    // library's own answer arrives on the event loop after the service is
    // first seen, so read the moment Search opens it named none, and nothing
    // was read.
    const QDBusReply<QString> current = QDBusConnection::sessionBus().call(
        QDBusMessage::createMethodCall(QStringLiteral("org.kde.ActivityManager"),
            QStringLiteral("/ActivityManager/Activities"), QStringLiteral("org.kde.ActivityManager.Activities"),
            QStringLiteral("CurrentActivity")),
        QDBus::Block, 500);
    if (!current.isValid() || current.value().isEmpty()) {
        return {};
    }
    // Enough to fill the grid once what is pinned, open or gone is left out.
    const Query query = UsedResources | RecentlyUsedFirst | Agent::any() | Type::any()
        | Activity(current.value()) | Limit(60);
    QList<Used> record;
    for (const ResultSet::Result &result : ResultSet(query)) {
        record.append({result.resource(), result.lastUpdate()});
    }
    return record;
}

QHash<QString, ApplicationUse> RecentUse::readApplicationUse()
{
    using namespace KActivities::Stats;
    using namespace KActivities::Stats::Terms;
    const Query query = UsedResources | HighScoredFirst | Agent::any() | Type::any()
        | Activity::any() | Url::startsWith(ApplicationScheme) | Limit(500);
    QHash<QString, ApplicationUse> use;
    for (const ResultSet::Result &result : ResultSet(query)) {
        const QString id = result.resource().mid(ApplicationScheme.size());
        if (!id.isEmpty()) {
            ApplicationUse &own = use[id];
            own.score += result.score();
            const QDateTime last = QDateTime::fromSecsSinceEpoch(result.lastUpdate());
            if (!own.last.isValid() || last > own.last) own.last = last;
        }
    }
    return use;
}
