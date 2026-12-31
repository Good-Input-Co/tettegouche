#include "IncomingFileProvider.h"
#include "ActivityUtils.h"
#include <KLocalizedString>
#include <QFileInfo>
#include <QDir>
#include <QSet>
#include <QUrl>
#include <sys/inotify.h>
#include <unistd.h>
#include <cerrno>
#include <limits>
#include <utility>
#include <algorithm>

namespace {
// Firefox salts the name it writes: eight URL-safe characters after the
// first part of the name, before the rest, as "stem.f3IZq8Lx.tar.gz.part" for
// "stem.tar.gz".
QString unsalted(const QString &name) {
    const auto dot = name.indexOf(QLatin1Char('.'));
    if (dot <= 0 || name.size() < dot + 9) return name;
    for (int i = dot + 1; i < dot + 9; ++i) {
        const auto c = name.at(i);
        if (!(c.isLetterOrNumber() && c.unicode() < 128) && c != QLatin1Char('-') && c != QLatin1Char('_')) return name;
    }
    if (name.size() > dot + 9 && name.at(dot + 9) != QLatin1Char('.')) return name;
    // Eight digits are a date or a number someone chose, not salt.
    bool digits = true;
    for (int i = dot + 1; i < dot + 9; ++i) digits = digits && name.at(i).isDigit();
    if (digits) return name;
    return name.left(dot) + name.mid(dot + 9);
}
// Browsers write a download beside its final name and rename it there when it
// is whole: Firefox as a salted "name.part" beside an empty "name" it holds,
// Chromium as "name.crdownload". The arrival is the final name.
QString partialBase(const QString &name) {
    for (const auto suffix : {QLatin1String(".part"), QLatin1String(".crdownload"), QLatin1String(".partial")})
        if (name.size() > suffix.size() && name.endsWith(suffix, Qt::CaseInsensitive)) {
            const auto stripped = name.chopped(suffix.size());
            return suffix == QLatin1String(".part") ? unsalted(stripped) : stripped;
        }
    return {};
}
// A finished download, as FinishNotices reads a job's end.
QVariantMap arrival(const QString &id, const QString &path) {
    return {{QStringLiteral("id"), id}, {QStringLiteral("generation"), 1},
            {QStringLiteral("error"), 0}, {QStringLiteral("application"), i18n("Downloads")},
            {QStringLiteral("icon"), QStringLiteral("folder-download-symbolic")},
            {QStringLiteral("destinationUrl"), QUrl::fromLocalFile(path).toString()}};
}
QString stamp(const struct stat &s) {
    return QStringLiteral("%1:%2:%3:%4:%5").arg(s.st_size).arg(s.st_mtim.tv_sec)
        .arg(s.st_mtim.tv_nsec).arg(s.st_ctim.tv_sec).arg(s.st_ctim.tv_nsec);
}
}

IncomingFileProvider::IncomingFileProvider(const QString &directory, QObject *parent, int quietMs, int idleMs)
    : QObject(parent), m_directory(QDir::cleanPath(directory)), m_quietMs(quietMs), m_idleMs(idleMs) {
    if (directory.isEmpty() || !QDir::isAbsolutePath(directory)) return;
    m_expiry.setSingleShot(true);
    connect(&m_expiry, &QTimer::timeout, this, &IncomingFileProvider::expire);
    m_alone.setSingleShot(true);
    connect(&m_alone, &QTimer::timeout, this, [this] {
        const auto movedIn = std::exchange(m_movedIn, {});
        if (movedIn.size() == 1) Q_EMIT arrived(movedIn.first().toMap());
    });
    m_writtenWait.setSingleShot(true);
    connect(&m_writtenWait, &QTimer::timeout, this, [this] {
        const auto written = std::exchange(m_written, {});
        // Several at once, as an archive unpacked or a command writing many
        // files, are news to no one: none of them is told.
        if (written.size() != 1) return;
        const auto born = written.first().second;
        const auto others = std::count_if(m_births.cbegin(), m_births.cend(),
                                          [this, born](qint64 t) { return t >= born - m_crowdMs; });
        if (others <= 1) Q_EMIT arrived(written.first().first);
    });
    m_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_fd < 0) return;
    arm();
    if (m_watch < 0) watchParent();
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &IncomingFileProvider::drain);
    // No baseline admission: only subsequent create/move/write events create rows.
}
IncomingFileProvider::~IncomingFileProvider() {
    if (m_notifier) m_notifier->setEnabled(false);
    if (m_fd >= 0) ::close(m_fd);
}
void IncomingFileProvider::arm() {
    if (m_watch >= 0) inotify_rm_watch(m_fd, m_watch);
    m_watch = inotify_add_watch(m_fd, QFile::encodeName(m_directory).constData(),
        IN_CREATE | IN_MODIFY | IN_ATTRIB | IN_CLOSE_WRITE | IN_MOVED_FROM | IN_MOVED_TO
        | IN_DELETE | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR | IN_DONT_FOLLOW);
    m_entries.clear(); m_moves.clear(); m_expiry.stop();
}
// The parent (normally the home folder) is watched only while the folder is
// missing, to see it come back; watching it always would wake the panel for
// every file saved there.
void IncomingFileProvider::watchParent() {
    if (m_parentWatch < 0)
        m_parentWatch = inotify_add_watch(m_fd, QFile::encodeName(QFileInfo(m_directory).absolutePath()).constData(),
                                          IN_CREATE | IN_MOVED_TO | IN_ONLYDIR);
    // The folder may have come back before the parent was watched.
    arm();
    if (m_watch >= 0) unwatchParent();
}
void IncomingFileProvider::unwatchParent() {
    if (m_parentWatch >= 0) inotify_rm_watch(m_fd, m_parentWatch);
    m_parentWatch = -1;
}
void IncomingFileProvider::touch(const QString &name, bool settling, bool born) {
    const auto path = QDir(m_directory).filePath(name);
    struct stat s{};
    // Gone already: a rename or delete read in the same batch says where it
    // went, and a row left behind leaves when its time is up.
    if (::lstat(QFile::encodeName(path).constData(), &s)) return;
    if (!S_ISREG(s.st_mode)) { m_entries.remove(name); return; }
    const QString identity = Ambient::fileIdentity(path);
    auto &entry = m_entries[name];
    if (entry.identity != identity) {
        const auto now = Ambient::nowUs() / 1000;
        m_gone.removeIf([now](const auto &e) { return e.value() <= now; });
        entry = {QStringLiteral("incoming:%1").arg(++m_serial), name, identity};
        // A name that left a moment ago and comes back is a file saved again,
        // as an editor does by moving the old one aside.
        entry.created = born && !m_gone.contains(name);
        entry.born = now;
    }
    entry.name = name; entry.size = s.st_size; entry.settling = settling;
    entry.stamp = stamp(s); entry.quietChecks = 0;
    entry.deadline = Ambient::nowUs() / 1000 + (settling ? m_quietMs : m_idleMs);
}
void IncomingFileProvider::drain() {
    alignas(inotify_event) char buffer[16384];
    bool changed = false;
    QVariantList arrivals;
    for (;;) {
        const auto count = ::read(m_fd, buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        for (qsizetype offset = 0; offset < count;) {
            const auto *event = reinterpret_cast<const inotify_event *>(buffer + offset);
            offset += sizeof(inotify_event) + event->len;
            const QString name = event->len ? QFile::decodeName(event->name) : QString();
            if (event->mask & IN_Q_OVERFLOW) {
                arm();
                if (m_watch < 0) watchParent();
                changed = true; continue;
            }
            if (event->wd == m_parentWatch) {
                if (name == QFileInfo(m_directory).fileName()) {
                    arm();
                    if (m_watch >= 0) unwatchParent();
                    changed = true;
                }
                continue;
            }
            if (event->wd != m_watch) continue;
            if (event->mask & (IN_DELETE_SELF | IN_MOVE_SELF | IN_UNMOUNT | IN_IGNORED)) {
                if (!(event->mask & IN_IGNORED)) inotify_rm_watch(m_fd, m_watch);
                m_watch = -1; m_entries.clear(); m_moves.clear(); changed = true;
                watchParent();
                continue;
            }
            if (event->mask & IN_CREATE) {
                const auto now = Ambient::nowUs() / 1000;
                m_births.removeIf([now](qint64 t) { return t < now - 600000; });
                m_births.append(now);
            }
            if (name.isEmpty() || (event->mask & IN_ISDIR)) continue;
            if (event->mask & (IN_MOVED_FROM | IN_DELETE)) m_gone.insert(name, Ambient::nowUs() / 1000 + 10000);
            if ((event->mask & (IN_ATTRIB | IN_CLOSE_WRITE)) && !m_entries.contains(name)) continue;
            if (event->mask & IN_MOVED_FROM) {
                if (m_entries.contains(name)) {
                    auto old = m_entries.take(name);
                    old.deadline = Ambient::nowUs() / 1000 + 100;
                    m_moves.insert(event->cookie, old);
                } else {
                    // A partial whose row went quiet, as in a long stall, still
                    // ends when the browser gives it the final name. Any
                    // other file is only being renamed in the folder, which
                    // the move's other half must not take for an arrival.
                    Entry gone{partialBase(name).isEmpty() ? QString() : QStringLiteral("incoming:%1").arg(++m_serial), name, QString()};
                    gone.deadline = Ambient::nowUs() / 1000 + 100;
                    m_moves.insert(event->cookie, gone);
                }
            } else if (event->mask & IN_DELETE) m_entries.remove(name);
            else {
                if ((event->mask & IN_MOVED_TO) && m_moves.contains(event->cookie)) {
                    auto entry = m_moves.take(event->cookie);
                    const auto path = QDir(m_directory).filePath(name);
                    if (entry.id.isEmpty()) continue;
                    if (!entry.identity.isEmpty() && entry.identity != Ambient::fileIdentity(path)) {
                        // Not the file that was moved: an ordinary write.
                    } else if (!partialBase(entry.name).isEmpty() && partialBase(name).isEmpty()) {
                        const auto now = Ambient::nowUs() / 1000;
                        const auto identity = Ambient::fileIdentity(path);
                        m_ended.removeIf([now](const auto &e) { return e.value() <= now; });
                        // A job already told of this file's end.
                        if (!identity.isEmpty() && m_ended.contains(identity)) { m_entries.remove(name); changed = true; continue; }
                        // The browser renamed its partial to a whole name,
                        // which it does only once the file is whole. That
                        // need not be the name it first promised: Chromium,
                        // and the apps built on it, start as "Unconfirmed
                        // 123.crdownload" and, when the file is done before
                        // the person has named it, go straight to that name.
                        // The held empty file under that name went with the
                        // rename.
                        m_entries.remove(name);
                        if (!identity.isEmpty()) { m_ended.insert(identity, now + 2000); m_told.insert(identity, now + 3600000); }
                        arrivals.append(arrival(entry.id, path));
                        changed = true;
                        continue;
                    } else if (!entry.identity.isEmpty()) {
                        // Renamed in the folder, as an editor puts its saved
                        // copy in place: not a file written in.
                        entry.created = false;
                        m_entries.insert(name, entry);
                    }
                } else if (event->mask & IN_MOVED_TO) {
                    // A file already told of to its end only takes its name.
                    const auto now = Ambient::nowUs() / 1000;
                    m_ended.removeIf([now](const auto &e) { return e.value() <= now; });
                    const auto path = QDir(m_directory).filePath(name);
                    const auto identity = Ambient::fileIdentity(path);
                    if (!identity.isEmpty() && m_ended.contains(identity)) continue;
                    // A whole file moved in from outside the folder: an app
                    // that saves elsewhere and moves the file here at the
                    // end, as the Claude app does, has finished.
                    // Several moved in at once, as photos dragged here from
                    // Files or put back from the Trash, were the person's
                    // own doing, and a hidden file isn't news.
                    struct stat s{};
                    if (partialBase(name).isEmpty() && !name.startsWith(QLatin1Char('.'))
                            && !::lstat(QFile::encodeName(path).constData(), &s) && S_ISREG(s.st_mode)) {
                        m_entries.remove(name);
                        if (!identity.isEmpty()) m_ended.insert(identity, now + 2000);
                        auto end = arrival(QStringLiteral("incoming:%1").arg(++m_serial), path);
                        end[QStringLiteral("movedIn")] = true;
                        m_births.append(now);
                        if (!identity.isEmpty()) m_told.insert(identity, now + 3600000);
                        m_movedIn.append(end);
                        m_alone.start(m_aloneMs);
                        changed = true;
                        continue;
                    }
                }
                touch(name, event->mask & (IN_CLOSE_WRITE | IN_MOVED_TO), event->mask & IN_CREATE);
            }
            changed = true;
        }
    }
    scheduleExpiry();
    if (changed) Q_EMIT this->changed();
    for (const auto &end : arrivals) Q_EMIT arrived(end.toMap());
}
void IncomingFileProvider::scheduleExpiry() {
    qint64 next = std::numeric_limits<qint64>::max();
    for (const auto &e : m_entries) next = qMin(next, e.deadline);
    for (const auto &e : m_moves) next = qMin(next, e.deadline);
    if (next == std::numeric_limits<qint64>::max()) m_expiry.stop();
    else m_expiry.start(int(qBound(qint64(1), next - Ambient::nowUs()/1000, qint64(60000))));
}
void IncomingFileProvider::expire() {
    // Quiet retirement is not completion, with one exception below. No
    // success, percentage, Open or history.
    const auto now = Ambient::nowUs()/1000;
    m_ended.removeIf([now](const auto &e) { return e.value() <= now; });
    m_told.removeIf([now](const auto &e) { return e.value() <= now; });
    for (auto it = m_entries.begin(); it != m_entries.end();) {
        auto &entry = it.value();
        if (entry.deadline > now) { ++it; continue; }
        const auto path = QDir(m_directory).filePath(entry.name);
        struct stat s{};
        const bool sameFile = !::lstat(QFile::encodeName(path).constData(), &s)
            && entry.identity == Ambient::fileIdentity(path);
        if (sameFile && stamp(s) != entry.stamp && entry.quietChecks++ == 0) {
            // One bounded recheck for metadata changed without a delivered write event.
            entry.stamp = stamp(s); entry.size = s.st_size;
            entry.deadline = now + m_quietMs; ++it;
        } else {
            // A new file written straight under its own name, as a copy from
            // another disk or a program that saves there directly, that its
            // writer closed and then left alone: the writer is done with it.
            // Not a file that was there before, saved again or renamed in
            // place, a partial, which ends by its rename, an empty file,
            // which a browser holds, a hidden one, or one already told of.
            if (sameFile && stamp(s) == entry.stamp && entry.created && entry.settling && entry.size > 0
                    && partialBase(entry.name).isEmpty() && !entry.name.startsWith(QLatin1Char('.'))
                    && !entry.identity.isEmpty() && !m_ended.contains(entry.identity) && !m_told.contains(entry.identity)) {
                m_ended.insert(entry.identity, now + 2000);
                m_told.insert(entry.identity, now + 3600000);
                auto end = arrival(entry.id, path);
                end[QStringLiteral("written")] = true;
                m_written.append({end, entry.born});
                m_writtenWait.start(m_writtenWaitMs);
            }
            it = m_entries.erase(it);
        }
    }
    m_moves.removeIf([now](const auto &e) { return e.value().deadline <= now; });
    scheduleExpiry(); Q_EMIT changed();
}
QVariantList IncomingFileProvider::activities() const {
    QSet<QString> held;
    for (const auto &e : m_entries)
        if (const auto base = partialBase(e.name); !base.isEmpty()) held.insert(base);
    QVariantList rows;
    const QDir folder(m_directory);
    for (const auto &e : m_entries) {
        // The empty file a browser holds at the final name is the same arrival
        // as the partial file beside it, not a second one.
        if (e.size == 0 && held.contains(e.name)) continue;
        const auto base = partialBase(e.name);
        QString destination = folder.filePath(e.name), identity = e.identity, expected;
        if (!base.isEmpty()) {
            // The name the browser will give the file when it ends: a job
            // that reports it before the file is there is the same arrival.
            expected = QDir::cleanPath(folder.filePath(base));
            // Where the browser holds the final name, the row is addressed
            // there, so a job reporting that file is the same arrival.
            const auto finalPath = folder.filePath(base);
            if (const auto heldIdentity = Ambient::fileIdentity(finalPath); !heldIdentity.isEmpty()) {
                destination = finalPath; identity = heldIdentity;
            }
        }
        rows.append(QVariantMap{{QStringLiteral("id"), e.id}, {QStringLiteral("generation"), 1}, {QStringLiteral("kind"), QStringLiteral("transfer")},
            {QStringLiteral("state"), QStringLiteral("running")}, {QStringLiteral("source"), i18n("Downloading")}, {QStringLiteral("icon"), QStringLiteral("folder-download-symbolic")},
            {QStringLiteral("title"), base.isEmpty() ? e.name : base}, {QStringLiteral("observedSizeBytes"), e.size}, {QStringLiteral("evidence"), QStringLiteral("filesystem")},
            {QStringLiteral("arrivalState"), e.settling ? QStringLiteral("settling") : QStringLiteral("changing")},
            {QStringLiteral("destinationUrl"), QUrl::fromLocalFile(destination).toString()},
            {QStringLiteral("fileIdentity"), identity}, {QStringLiteral("expectedPath"), expected},
            {QStringLiteral("capabilities"), QVariantMap{{QStringLiteral("showInFiles"), true}}}});
    }
    return rows;
}
bool IncomingFileProvider::matchesFile(const QVariantMap &row) const {
    return !row.value(QStringLiteral("fileIdentity")).toString().isEmpty()
        && row.value(QStringLiteral("fileIdentity")).toString() == Ambient::fileIdentity(Ambient::localPath(row.value(QStringLiteral("destinationUrl"))));
}
void IncomingFileProvider::consume(const QString &id) {
    // The empty file held at a consumed partial's final name goes with it.
    QSet<QString> held;
    for (const auto &e : m_entries)
        if (e.id == id) {
            if (!e.identity.isEmpty()) m_ended.insert(e.identity, Ambient::nowUs() / 1000 + 2000);
            if (const auto base = partialBase(e.name); !base.isEmpty()) held.insert(base);
        }
    m_entries.removeIf([&id, &held](const auto &e) { return e.value().id == id || (held.contains(e.key()) && e.value().size == 0); });
    scheduleExpiry();
}
