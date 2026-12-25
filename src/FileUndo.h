#pragma once

#include <KIO/CopyJob>
#include <KIO/FileCopyJob>
#include <KIO/Job>
#include <KIO/ListJob>
#include <KIO/MkdirJob>
#include <KIO/RestoreJob>
#include <KIO/SimpleJob>
#include <KIO/StatJob>
#include <KIO/UDSEntry>
#include <KDirNotify>
#include <KDirWatch>
#include <KJob>
#include <KLocalizedString>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QSet>
#include <QStandardPaths>
#include <QTimeZone>
#include <QTimer>
#include <QUrl>
#include <functional>
#include <memory>

// Stops a job for good. KIO stops watching the folders a move takes from while
// it runs, and watches them again only when it ends by itself; one stopped
// leaves every view of them blind, so they are watched again here, and looked
// at for what the move had already done.
inline void stopJob(KJob *job, KJob::KillVerbosity how) {
    QSet<QString> folders;
    if (const auto *copy = qobject_cast<KIO::CopyJob *>(job); copy && copy->operationMode() == KIO::CopyJob::Move)
        for (const auto &url : copy->srcUrls())
            if (url.isLocalFile()) {
                const auto path = QDir::cleanPath(url.toLocalFile());
                folders << path << QFileInfo(path).absolutePath();
            }
    if (!job->kill(how)) return;
    for (const auto &folder : std::as_const(folders))
        if (KDirWatch::self()->restartDirScan(folder)) KDirWatch::self()->setDirty(folder);
}

// What Files did to files, so the last of it can be taken back, for every
// Files window of this process. KDE's own undo belongs to programs with
// widgets: it answers with a message box, which aborts a process without them.
// The steps back here are KIO's own jobs, one for each file, none of them
// allowed to overwrite. A copy goes to Trash, never away for good, and only
// while it is still just what Files put there and its original is too.
struct FileUndoCommand {
    enum Kind { Copy, Move, Link, Rename, Trash, NewFolder, NewFile };
    struct Step {
        // Renamed stands for a whole file or folder that changed its address;
        // Carried for one file whose contents were written; Folder for a
        // folder made on the way; Replaced for a file that went to Trash when
        // the one after it took its name.
        enum What { Carried, Renamed, Link, Folder, Replaced };
        What what = Carried;
        QUrl from, to;
        QString target;
        QDateTime modified;
    };
    Kind kind = Copy;
    QList<Step> steps;
    // The first item's name and how many the person chose.
    QString name;
    int count = 1;
    QDateTime started;
    // A folder went into one already there, so not every folder is ours.
    bool merged = false;
    // Undone once already, with something left that could not be then.
    bool tried = false;
    // Files that arrived beside the one they replace and have yet to take its
    // name; the command stands once they have and its job is over.
    int waiting = 0;
    bool over = false;
};

// Makes the person's Trash, as KIO does, in an account that has none yet. When
// two of KIO's workers make it at once, one fails and goes on refusing.
inline void makeTrash()
{
    const QString trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Trash");
    QDir().mkpath(QFileInfo(trash).path());
    for (const auto &part : {QString(), QStringLiteral("/info"), QStringLiteral("/files")})
        QDir().mkdir(trash + part, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
}

// Moves one item to Trash, then says how it went and where in Trash it is. A
// refusal is asked about once more, since Trash can refuse for a moment.
inline KIO::CopyJob *moveToTrash(const QUrl &url, QObject *context, const std::function<void(const QString &, const QUrl &)> &then,
                                 const std::function<void(KIO::CopyJob *)> &started = {}, bool again = true)
{
    makeTrash();
    auto *job = KIO::trash({url}, KIO::HideProgressInfo);
    job->setUiDelegate(nullptr);
    job->setUiDelegateExtension(nullptr);
    if (started) started(job);
    auto held = std::make_shared<QUrl>();
    QObject::connect(job, &KIO::CopyJob::copyingDone, context, [held](KIO::Job *, const QUrl &, const QUrl &to) { *held = to; });
    QObject::connect(job, &KIO::CopyJob::copyingLinkDone, context, [held](KIO::Job *, const QUrl &, const QString &, const QUrl &to) { *held = to; });
    QObject::connect(job, &KJob::result, context, [job, held, url, context, then, started, again] {
        if (job->error() && again) {
            QTimer::singleShot(200, context, [url, context, then, started] { moveToTrash(url, context, then, started, false); });
            return;
        }
        then(job->error() ? job->errorString() : QString(), *held);
    });
    return job;
}

class FileUndoJob : public KJob
{
    Q_OBJECT
public:
    explicit FileUndoJob(const FileUndoCommand &command) : m_command(command) {
        setCapabilities(KJob::Killable);
        setProgressUnit(KJob::Files);
        QList<qsizetype> others, folders;
        for (qsizetype i = 0; i < command.steps.size(); ++i) (command.steps[i].what == Step::Folder ? folders : others).append(i);
        const bool back = command.kind == Command::Move || command.kind == Command::Rename;
        if (back) for (const auto folder : std::as_const(folders)) m_turns.append({Turn::MakeFolder, folder});
        for (auto step = others.crbegin(); step != others.crend(); ++step)
            m_turns.append({command.kind == Command::Trash || command.steps[*step].what == Step::Replaced ? Turn::Restore : back ? Turn::Return : Turn::Remove, *step});
        for (auto folder = folders.crbegin(); folder != folders.crend(); ++folder) m_turns.append({Turn::RemoveFolder, *folder});
        // A copied folder goes to Trash as one, where all of it can.
        if (command.kind == Command::Copy && !command.merged)
            for (const auto folder : std::as_const(folders))
                if (std::none_of(folders.cbegin(), folders.cend(), [&](qsizetype other) { return command.steps[other].to.isParentOf(command.steps[folder].to); }))
                    m_turns.prepend({Turn::RemoveWhole, folder});
        setTotalAmount(KJob::Files, m_turns.size());
    }
    void start() override { QTimer::singleShot(0, this, &FileUndoJob::next); }
    // What could not be taken back, said plainly, or nothing.
    QString left() const {
        if (m_left.isEmpty()) return {};
        if (!m_done) return i18n("Nothing was undone: %1", m_left.first());
        return i18np("Undone, except one item: %2", "Undone, except %1 items: %2", m_left.size(), m_left.first());
    }
    // What another try could still take back.
    FileUndoCommand remaining() const {
        auto command = m_command;
        command.steps.clear();
        if (m_again.isEmpty() && m_turns.isEmpty()) return command;
        auto again = m_again;
        for (const auto &turn : m_turns) again.insert(turn.step);
        // In the order they were done, with the folders they went into.
        for (qsizetype i = 0; i < m_command.steps.size(); ++i)
            if (again.contains(i) || m_command.steps[i].what == Step::Folder) command.steps.append(m_command.steps[i]);
        return command;
    }
    bool stopped() const { return m_stopped; }
    // Copies went to Trash.
    bool trashed() const { return m_trashed; }

Q_SIGNALS:
    // A file or folder is at another address again.
    void returned(const QUrl &from, const QUrl &to);
    void leftTrash(const QUrl &url);

protected:
    bool doKill() override {
        m_stopped = true;
        if (m_current) stopJob(m_current, KJob::Quietly);
        tell();
        return true;
    }

private:
    using Command = FileUndoCommand;
    using Step = FileUndoCommand::Step;
    struct Turn {
        enum What { MakeFolder, Return, Remove, Restore, RemoveFolder, RemoveWhole };
        What what;
        qsizetype step;
    };
    // Every window showing a folder touched here, Dolphin's too, reads it again.
    void tell() {
        QSet<QUrl> folders;
        for (const auto &step : m_command.steps)
            for (const auto &url : {step.from, step.to})
                if (url.isLocalFile()) folders.insert(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash));
        for (const auto &folder : std::as_const(folders)) org::kde::KDirNotify::emitFilesAdded(folder);
    }
    static QString nameOf(const QUrl &url) { return url.adjusted(QUrl::StripTrailingSlash).fileName(); }
    void run(KIO::Job *job, const std::function<void(KIO::Job *)> &then) {
        job->setUiDelegate(nullptr);
        job->setUiDelegateExtension(nullptr);
        m_current = job;
        connect(job, &KJob::result, this, [this, job, then] { if (!m_stopped) then(job); });
    }
    void look(const QUrl &url, const std::function<void(int, const KIO::UDSEntry &)> &then) {
        auto *stat = KIO::stat(url, KIO::StatJob::SourceSide, KIO::StatDefaultDetails | KIO::StatTimeNsOffset, KIO::HideProgressInfo);
        run(stat, [stat, then](KIO::Job *) { then(stat->error(), stat->statResult()); });
    }
    void next() {
        if (m_stopped) return;
        if (m_turns.isEmpty()) { tell(); emitResult(); return; }
        const auto turn = m_turns.first();
        const auto step = m_command.steps[turn.step];
        switch (turn.what) {
        case Turn::MakeFolder: makeFolder(step); break;
        case Turn::Return: giveBack(step); break;
        case Turn::Remove: remove(step); break;
        case Turn::Restore: restore(step); break;
        case Turn::RemoveFolder: removeFolder(step); break;
        case Turn::RemoveWhole: removeWhole(step); break;
        }
    }
    void ended() {
        m_turns.removeFirst();
        setProcessedAmount(KJob::Files, processedAmount(KJob::Files) + 1);
        next();
    }
    void done() { ++m_done; ended(); }
    // Said once, and kept for another try where one could end differently.
    void keep(const QString &why, bool again = false) {
        m_left.append(why);
        if (again) m_again.insert(m_turns.first().step);
        ended();
    }
    void failed(const Step &step, KIO::Job *job) {
        const auto error = job->error();
        if (error == KIO::ERR_FILE_ALREADY_EXIST || error == KIO::ERR_DIR_ALREADY_EXIST || error == KIO::ERR_IDENTICAL_FILES)
            keep(i18n("another “%1” is where it was, so it stays here.", nameOf(step.from)), true);
        else keep(job->errorString(), true);
    }
    // A drive that is not there now may come back; anything else gone is gone.
    void missing(const Step &step) {
        const auto path = step.to.toLocalFile();
        bool away = false;
        for (const char *root : {"/run/media/", "/media/", "/mnt/"})
            away = away || path.startsWith(QLatin1String(root));
        keep(i18n("“%1” isn't there any more.", nameOf(step.to)), away);
    }
    void makeFolder(const Step &step) {
        // As it was for others: a private folder comes back private.
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
            const auto access = error ? -1 : int(entry.numberValue(KIO::UDSEntry::UDS_ACCESS, -1));
            run(KIO::mkdir(step.from, access < 0 ? -1 : access | 0700), [this](KIO::Job *) {
                // One still there takes its files back; one that cannot be
                // made says so with each file.
                ended();
            });
        });
    }
    void giveBack(const Step &step) {
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
            if (error) { missing(step); return; }
            if (step.what == Step::Link) {
                if (entry.stringValue(KIO::UDSEntry::UDS_LINK_DEST) != step.target) { changed(step); return; }
                run(KIO::symlink(step.target, step.from, KIO::HideProgressInfo), [this, step](KIO::Job *job) {
                    if (job->error()) { failed(step, job); return; }
                    run(KIO::file_delete(step.to, KIO::HideProgressInfo), [this](KIO::Job *) { done(); });
                });
                return;
            }
            KIO::Job *job = step.what == Step::Renamed ? static_cast<KIO::Job *>(KIO::rename(step.to, step.from, KIO::HideProgressInfo))
                                                      : static_cast<KIO::Job *>(KIO::file_move(step.to, step.from, -1, KIO::HideProgressInfo));
            run(job, [this, step](KIO::Job *job) {
                if (job->error()) { failed(step, job); return; }
                Q_EMIT returned(step.to, step.from);
                done();
            });
        });
    }
    void changed(const Step &step) { keep(i18n("“%1” has changed since, so it stays.", nameOf(step.to))); }
    static qint64 timeOf(const KIO::UDSEntry &entry) {
        const auto seconds = entry.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME, -1);
        return seconds < 0 ? -1 : seconds * 1000 + entry.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME_NS_OFFSET, 0) / 1000000;
    }
    // The time KIO told of a copy is in whole seconds.
    static bool sameTime(const QDateTime &then, const KIO::UDSEntry &entry) {
        const auto now = timeOf(entry);
        return then.isValid() && now >= 0 && std::abs(now / 1000 - then.toSecsSinceEpoch()) <= (now % 2000 == 0 ? 2 : 0);
    }
    // A copy and its original still hold the same: the copy was given the
    // original's time, so one written to since has another. A USB stick's file
    // system keeps only every other second, others whole ones.
    static bool alike(const Step &step, const KIO::UDSEntry &copy, const KIO::UDSEntry &original) {
        if (step.what == Step::Link) return same(step, copy) && same(step, original);
        if (copy.isLink() || original.isLink() || copy.isDir() || original.isDir()) return false;
        const auto one = timeOf(copy), other = timeOf(original);
        return copy.numberValue(KIO::UDSEntry::UDS_SIZE, -1) == original.numberValue(KIO::UDSEntry::UDS_SIZE, -2)
            && (one == other || (one % 1000 == 0 && std::abs(one - other) < (one % 2000 == 0 ? 2000 : 1000)));
    }
    // Takes away what Files put there, only while it is still just that.
    void remove(const Step &step) {
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
            if (error == KIO::ERR_DOES_NOT_EXIST) { gone(step); return; }
            if (error) { missing(step); return; }
            const bool ours = m_command.kind == Command::NewFile
                ? !entry.isLink() && !entry.isDir() && entry.numberValue(KIO::UDSEntry::UDS_SIZE, -1) == 0 : same(step, entry);
            if (m_command.kind == Command::Copy && step.from.isLocalFile()) { removeCopy(step, entry); return; }
            if (!ours) { changed(step); return; }
            if (m_command.kind == Command::Copy) { toTrash(step); return; }
            run(KIO::file_delete(step.to, KIO::HideProgressInfo), [this, step](KIO::Job *job) {
                if (job->error()) keep(job->errorString(), true);
                else done();
            });
        });
    }
    static bool same(const Step &step, const KIO::UDSEntry &entry) {
        const auto link = entry.stringValue(KIO::UDSEntry::UDS_LINK_DEST);
        return step.what == Step::Link ? link == step.target : link.isEmpty() && !entry.isDir() && sameTime(step.modified, entry);
    }
    // The original may be gone since, or hold something else: then this is the
    // only one left of what was copied. A page from the web is not asked for
    // again; its copy only has to be as it came.
    void removeCopy(const Step &step, const KIO::UDSEntry &copy) {
        look(step.from, [this, step, copy](int error, const KIO::UDSEntry &original) {
            if (error || !alike(step, copy, original)) keep(originalGone(step), error && error != KIO::ERR_DOES_NOT_EXIST);
            else toTrash(step);
        });
    }
    static QString originalGone(const Step &step) { return i18n("“%1” and its original are no longer the same, so the copy stays.", nameOf(step.to)); }
    void toTrash(const Step &step) {
        trash(step.to, [this, step](const QString &why) {
            if (!why.isEmpty()) { keep(i18n("“%1” can't go to Trash, so it stays. %2", nameOf(step.to), why), true); return; }
            m_trashed = true;
            done();
        });
    }
    void trash(const QUrl &url, const std::function<void(const QString &)> &then) {
        moveToTrash(url, this, [this, then](const QString &why, const QUrl &) { if (!m_stopped) then(why); },
                    [this](KIO::CopyJob *job) { m_current = job; if (m_stopped) stopJob(job, KJob::Quietly); });
    }
    // Everything under a folder, by its address.
    void list(const QUrl &folder, const std::function<void(bool, const QHash<QUrl, KIO::UDSEntry> &)> &then) {
        auto held = std::make_shared<QHash<QUrl, KIO::UDSEntry>>();
        auto *job = KIO::listRecursive(folder, KIO::HideProgressInfo, KIO::ListJob::ListFlag::IncludeHidden);
        job->addMetaData(QStringLiteral("details"), QString::number(int(KIO::StatDefaultDetails | KIO::StatTimeNsOffset)));
        connect(job, &KIO::ListJob::entries, this, [held, folder](KIO::Job *, const KIO::UDSEntryList &entries) {
            for (const auto &entry : entries) {
                const auto name = entry.stringValue(KIO::UDSEntry::UDS_NAME);
                if (name == QLatin1String(".") || name == QLatin1String("..")) continue;
                held->insert(QUrl::fromLocalFile(QDir(folder.toLocalFile()).filePath(name)), entry);
            }
        });
        run(job, [held, then](KIO::Job *job) { then(!job->error(), *held); });
    }
    // A folder copied whole goes to Trash in one piece when it holds just what
    // was copied and every original is as it was. Otherwise each file in it is
    // looked at by itself.
    void removeWhole(const Step &top) {
        if (!top.from.isLocalFile() || !top.to.isLocalFile()) { ended(); return; }
        list(top.to, [this, top](bool listed, const QHash<QUrl, KIO::UDSEntry> &copies) {
            if (!listed) { ended(); return; }
            list(top.from, [this, top, copies](bool listed, const QHash<QUrl, KIO::UDSEntry> &originals) {
                qsizetype held = 0;
                bool whole = listed;
                for (const auto &step : std::as_const(m_command.steps)) {
                    if (!whole) break;
                    if (!top.to.isParentOf(step.to)) continue;
                    ++held;
                    const auto copy = copies.constFind(step.to), original = originals.constFind(step.from);
                    whole = copy != copies.cend() && original != originals.cend()
                        && (step.what == Step::Folder ? copy->isDir() && !copy->isLink() : alike(step, *copy, *original));
                }
                if (!whole || held != copies.size()) { ended(); return; }
                trash(top.to, [this, top](const QString &why) {
                    if (!why.isEmpty()) { ended(); return; }
                    m_trashed = true;
                    const auto first = m_turns.first();
                    m_turns.removeIf([this, &top, &first](const Turn &turn) {
                        const auto &to = m_command.steps[turn.step].to;
                        return !(turn.what == first.what && turn.step == first.step) && (to == top.to || top.to.isParentOf(to));
                    });
                    done();
                });
            });
        });
    }
    // Deleted meanwhile, a copy is as undone as it can be, unless its drive
    // is away.
    void gone(const Step &step) {
        const auto folder = step.to.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
        look(folder, [this, step](int error, const KIO::UDSEntry &) { if (error) missing(step); else done(); });
    }
    void restore(const Step &step, bool again = true) {
        look(step.to, [this, step, again](int error, const KIO::UDSEntry &entry) {
            // Trash that does not answer is not Trash that lost the item.
            if (error && error != KIO::ERR_DOES_NOT_EXIST && error != KIO::ERR_CANNOT_OPEN_FOR_READING) {
                if (again) QTimer::singleShot(200, this, [this, step] { if (!m_stopped) restore(step, false); });
                else keep(KIO::buildErrorString(error, nameOf(step.to)), true);
                return;
            }
            const auto origin = entry.stringValue(KIO::UDSEntry::UDS_EXTRA);
            const auto deleted = QDateTime::fromString(entry.stringValue(KIO::UDSEntry::UDS_EXTRA + 1), Qt::ISODate);
            // Trash emptied elsewhere can hold another item under this name.
            const bool other = (!origin.isEmpty() && QDir::cleanPath(origin) != QDir::cleanPath(step.from.toLocalFile()))
                || (deleted.isValid() && step.modified.isValid() && std::abs(deleted.secsTo(step.modified)) > 60);
            if (error || other) { Q_EMIT leftTrash(step.to); keep(i18n("“%1” is no longer in Trash.", nameOf(step.from))); return; }
            run(KIO::restoreFromTrash({step.to}, KIO::HideProgressInfo), [this, step](KIO::Job *job) {
                if (job->error() == KIO::ERR_FILE_ALREADY_EXIST && step.what == Step::Replaced) {
                    keep(i18n("“%1” is in use again, so the one it replaced stays in Trash.", nameOf(step.from)), true);
                    return;
                }
                if (job->error()) { failed(step, job); return; }
                Q_EMIT leftTrash(step.to);
                done();
            });
        });
    }
    // Only an empty folder goes, and only one Files made.
    void removeFolder(const Step &step) {
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
            if (error || !entry.isDir()) { ended(); return; }
            const auto made = entry.numberValue(KIO::UDSEntry::UDS_CREATION_TIME, -1);
            if (m_command.merged && (made < 0 || made < m_command.started.toSecsSinceEpoch())) { ended(); return; }
            run(KIO::rmdir(step.to), [this, step](KIO::Job *job) {
                if (!job->error()) {
                    if (m_command.kind == Command::Move) Q_EMIT returned(step.to, step.from);
                    done(); return;
                }
                if (m_left.isEmpty()) keep(i18n("“%1” holds something newer, so it stays.", nameOf(step.to)));
                else ended();
            });
        });
    }
    FileUndoCommand m_command;
    QList<Turn> m_turns;
    QPointer<KIO::Job> m_current;
    QStringList m_left;
    QSet<qsizetype> m_again;
    int m_done = 0;
    bool m_stopped = false;
    bool m_trashed = false;
};

class FileUndo : public QObject
{
    Q_OBJECT
public:
    using Command = FileUndoCommand;
    static FileUndo *shared() {
        static QPointer<FileUndo> one;
        if (!one) one = new FileUndo(QCoreApplication::instance());
        return one;
    }
    bool available() const { return !m_commands.isEmpty() && !m_running; }
    // What Undo would take back, for its line in the menu.
    QString text() const {
        if (m_commands.isEmpty()) return i18n("Undo");
        const auto &last = m_commands.last();
        const auto name = last.name.size() > 28 ? QString(last.name.left(16) + QChar(0x2026) + last.name.right(10)) : last.name;
        const bool one = last.count == 1;
        switch (last.kind) {
        case Command::Copy: return one ? i18n("Undo copying “%1”", name) : i18np("Undo copying 1 item", "Undo copying %1 items", last.count);
        case Command::Move: return one ? i18n("Undo moving “%1”", name) : i18np("Undo moving 1 item", "Undo moving %1 items", last.count);
        case Command::Link: return one ? i18n("Undo linking “%1”", name) : i18np("Undo linking 1 item", "Undo linking %1 items", last.count);
        case Command::Rename: return i18n("Undo renaming “%1”", name);
        case Command::Trash: return one ? i18n("Undo moving “%1” to Trash", name) : i18np("Undo moving 1 item to Trash", "Undo moving %1 items to Trash", last.count);
        case Command::NewFolder: return i18n("Undo new folder “%1”", name);
        case Command::NewFile: return i18n("Undo new file “%1”", name);
        }
        return i18n("Undo");
    }
    void add(const Command &command) {
        if (command.steps.isEmpty()) return;
        m_commands.append(command);
        if (m_commands.size() > 50) m_commands.removeFirst();
        Q_EMIT changed();
    }
    // Follows a copy, move, link or trip to Trash, and keeps what it did, also
    // when it stops halfway.
    void follow(Command::Kind kind, KIO::CopyJob *job) {
        auto command = std::make_shared<Command>();
        command->kind = kind;
        command->started = QDateTime::currentDateTimeUtc();
        const auto sources = job->srcUrls();
        command->count = sources.size();
        command->name = sources.isEmpty() ? QString() : sources.first().adjusted(QUrl::StripTrailingSlash).fileName();
        m_followed.insert(job, command);
        connect(job, &KIO::CopyJob::copyingDone, this, [command](KIO::Job *, const QUrl &from, const QUrl &to, const QDateTime &modified, bool folder, bool renamed) {
            if (command->kind == Command::Trash) {
                // An item in Trash comes back whole, whatever it holds.
                if (to.path().count(QLatin1Char('/')) == 1) command->steps.append({Command::Step::Renamed, from, to, {}, QDateTime::currentDateTimeUtc()});
                return;
            }
            command->steps.append({renamed ? Command::Step::Renamed : folder ? Command::Step::Folder : Command::Step::Carried, from, to, {}, modified});
        });
        connect(job, &KIO::CopyJob::copyingLinkDone, this, [command](KIO::Job *, const QUrl &from, const QString &target, const QUrl &to) {
            if (command->kind == Command::Trash) {
                if (to.path().count(QLatin1Char('/')) == 1) command->steps.append({Command::Step::Renamed, from, to, {}, QDateTime::currentDateTimeUtc()});
                return;
            }
            command->steps.append({Command::Step::Link, from, to, target, {}});
        });
        connect(job, &KJob::finished, this, [this, command](KJob *finished) {
            m_followed.remove(finished);
            command->over = true;
            if (!command->waiting) stands(command);
        });
    }
    // A folder of this job goes into one already there.
    void merging(KJob *job) { if (const auto command = m_followed.value(job)) command->merged = true; }
    // A file of this job arrived beside the one it replaces. The answer goes
    // to tookName() once it has that name, or has kept its own.
    std::shared_ptr<Command> takesName(KJob *job) {
        const auto command = m_followed.value(job);
        if (command) ++command->waiting;
        return command;
    }
    // Where it is now, and where in Trash the one it replaced is, if it is
    // there; that one comes back under the name it had.
    void tookName(const std::shared_ptr<Command> &command, const QUrl &beside, const QUrl &now, const QUrl &old, const QUrl &inTrash) {
        if (!command) return;
        const auto at = std::find_if(command->steps.begin(), command->steps.end(), [&beside](const Command::Step &step) { return step.to == beside; });
        if (at != command->steps.end()) {
            at->to = now;
            if (inTrash.isValid()) command->steps.insert(at, {Command::Step::Replaced, old, inTrash, {}, QDateTime::currentDateTimeUtc()});
        }
        if (!--command->waiting && command->over) stands(command);
    }
    // Takes back the last thing done. The job is started by the caller's event loop.
    FileUndoJob *undo() {
        if (!available()) return nullptr;
        const auto command = m_commands.takeLast();
        auto *job = new FileUndoJob(command);
        m_running = true;
        connect(job, &FileUndoJob::returned, this, &FileUndo::moved);
        connect(job, &FileUndoJob::leftTrash, this, &FileUndo::leftTrash);
        connect(job, &KJob::finished, this, [this, job] {
            m_running = false;
            auto rest = job->remaining();
            // What could not go back now can be tried once more; after that
            // it no longer stands before what was done earlier.
            if (!rest.steps.isEmpty() && (job->stopped() || !rest.tried)) {
                rest.tried = rest.tried || !job->stopped();
                m_commands.append(rest);
            }
            Q_EMIT changed();
        });
        Q_EMIT changed();
        job->start();
        return job;
    }
    // Restored or deleted in Trash another way: nothing is left to take back.
    void forgetTrash(const std::function<bool(const QUrl &)> &gone, const QDateTime &before = {}) {
        for (auto &command : m_commands)
            command.steps.removeIf([&](const Command::Step &step) {
                return step.to.scheme() == QLatin1String("trash") && (!before.isValid() || step.modified < before) && gone(step.to);
            });
        if (m_commands.removeIf([](const Command &command) { return command.steps.isEmpty(); })) Q_EMIT changed();
    }
    void clear() { m_commands.clear(); Q_EMIT changed(); }

Q_SIGNALS:
    void changed();
    void moved(const QUrl &from, const QUrl &to);
    void leftTrash(const QUrl &url);

private:
    using QObject::QObject;
    // All of it is done, as far as it went.
    void stands(const std::shared_ptr<Command> &command) {
        if (command->kind == Command::Move || command->kind == Command::Trash)
            for (const auto &step : std::as_const(command->steps))
                if (step.what == Command::Step::Renamed || step.what == Command::Step::Folder) Q_EMIT moved(step.from, step.to);
        stampThenAdd(command);
    }
    // A file from the web says nothing of its time; it is read once it is
    // here, so Undo can tell whether it changed since.
    void stampThenAdd(const std::shared_ptr<Command> &command) {
        auto waiting = std::make_shared<int>(0);
        if (command->kind == Command::Copy)
            for (qsizetype i = 0; i < command->steps.size(); ++i) {
                const auto &step = command->steps[i];
                if (step.what != Command::Step::Carried || step.from.isLocalFile() || (step.modified.isValid() && step.modified.toSecsSinceEpoch() > 0)) continue;
                auto *stat = KIO::stat(step.to, KIO::StatJob::SourceSide, KIO::StatDefaultDetails, KIO::HideProgressInfo);
                stat->setUiDelegate(nullptr);
                ++*waiting;
                connect(stat, &KJob::result, this, [this, stat, command, waiting, i] {
                    if (!stat->error()) command->steps[i].modified = stat->statResult().isDir() ? QDateTime()
                        : QDateTime::fromMSecsSinceEpoch(stat->statResult().numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME, 0) * 1000
                              + stat->statResult().numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME_NS_OFFSET, 0) / 1000000, QTimeZone::UTC);
                    if (!--*waiting) add(*command);
                });
            }
        if (!*waiting) add(*command);
    }
    QList<Command> m_commands;
    QHash<KJob *, std::shared_ptr<Command>> m_followed;
    bool m_running = false;
};
