#pragma once

#include <KIO/CopyJob>
#include <KIO/FileCopyJob>
#include <KIO/Job>
#include <KIO/MkdirJob>
#include <KIO/RestoreJob>
#include <KIO/SimpleJob>
#include <KIO/StatJob>
#include <KIO/UDSEntry>
#include <KDirNotify>
#include <KJob>
#include <KLocalizedString>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QSet>
#include <QTimeZone>
#include <QTimer>
#include <QUrl>
#include <functional>
#include <memory>

// What Files did to files, so the last of it can be taken back, for every
// Files window of this process. KDE's own undo belongs to programs with
// widgets: it answers with a message box, which aborts a process without them.
// The steps back here are KIO's own jobs, one for each file, none of them
// allowed to overwrite, and nothing is deleted that is not still exactly what
// Files put there.
struct FileUndoCommand {
    enum Kind { Copy, Move, Link, Rename, Trash, NewFolder, NewFile };
    struct Step {
        // Renamed stands for a whole file or folder that changed its address;
        // Carried for one file whose contents were written; Folder for a
        // folder made on the way; Replaced for a file that went to Trash to
        // make room for the one after it.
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
};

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

Q_SIGNALS:
    // A file or folder is at another address again.
    void returned(const QUrl &from, const QUrl &to);
    void leftTrash(const QUrl &url);

protected:
    bool doKill() override {
        m_stopped = true;
        if (m_current) m_current->kill(KJob::Quietly);
        tell();
        return true;
    }

private:
    using Command = FileUndoCommand;
    using Step = FileUndoCommand::Step;
    struct Turn {
        enum What { MakeFolder, Return, Remove, Restore, RemoveFolder };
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
        auto *stat = KIO::stat(url, KIO::StatJob::SourceSide, KIO::StatDefaultDetails, KIO::HideProgressInfo);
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
    static bool sameTime(const QDateTime &then, const KIO::UDSEntry &entry) {
        const auto seconds = entry.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME, -1);
        if (!then.isValid() || seconds < 0) return false;
        const auto now = seconds * 1000 + entry.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME_NS_OFFSET, 0) / 1000000;
        const auto was = then.toMSecsSinceEpoch();
        // A USB stick's file system keeps only every other second.
        return now == was || (now % 2000 == 0 && std::abs(now - was) <= 2000);
    }
    // Takes away what Files put there, only while it is still just that.
    void remove(const Step &step) {
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
            if (error == KIO::ERR_DOES_NOT_EXIST) { gone(step); return; }
            if (error) { missing(step); return; }
            const auto link = entry.stringValue(KIO::UDSEntry::UDS_LINK_DEST);
            const bool ours = step.what == Step::Link ? link == step.target
                : link.isEmpty() && !entry.isDir()
                    && (m_command.kind == Command::NewFile ? entry.numberValue(KIO::UDSEntry::UDS_SIZE, -1) == 0 : sameTime(step.modified, entry));
            if (!ours) { changed(step); return; }
            run(KIO::file_delete(step.to, KIO::HideProgressInfo), [this, step](KIO::Job *job) {
                if (job->error()) keep(job->errorString(), true);
                else done();
            });
        });
    }
    // Deleted meanwhile, a copy is as undone as it can be, unless its drive
    // is away.
    void gone(const Step &step) {
        const auto folder = step.to.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
        look(folder, [this, step](int error, const KIO::UDSEntry &) { if (error) missing(step); else done(); });
    }
    void restore(const Step &step) {
        look(step.to, [this, step](int error, const KIO::UDSEntry &entry) {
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
            if (command->kind == Command::Move || command->kind == Command::Trash)
                for (const auto &step : std::as_const(command->steps))
                    if (step.what == Command::Step::Renamed || step.what == Command::Step::Folder) Q_EMIT moved(step.from, step.to);
            stampThenAdd(command);
        });
    }
    // A folder of this job goes into one already there.
    void merging(KJob *job) { if (const auto command = m_followed.value(job)) command->merged = true; }
    // A file this job replaces has gone to Trash.
    void replaced(KJob *job, const QUrl &from, const QUrl &inTrash) {
        if (const auto command = m_followed.value(job)) command->steps.append({Command::Step::Replaced, from, inTrash, {}, QDateTime::currentDateTimeUtc()});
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
    void forgetTrash(const std::function<bool(const QUrl &)> &gone) {
        for (auto &command : m_commands)
            command.steps.removeIf([&gone](const Command::Step &step) { return step.to.scheme() == QLatin1String("trash") && gone(step.to); });
        if (m_commands.removeIf([](const Command &command) { return command.steps.isEmpty(); })) Q_EMIT changed();
    }
    void clear() { m_commands.clear(); Q_EMIT changed(); }

Q_SIGNALS:
    void changed();
    void moved(const QUrl &from, const QUrl &to);
    void leftTrash(const QUrl &url);

private:
    using QObject::QObject;
    // A file from the web says nothing of its time; it is read once it is
    // here, so Undo can tell whether it changed since.
    void stampThenAdd(const std::shared_ptr<Command> &command) {
        auto waiting = std::make_shared<int>(0);
        if (command->kind == Command::Copy)
            for (qsizetype i = 0; i < command->steps.size(); ++i) {
                const auto &step = command->steps[i];
                if (step.what != Command::Step::Carried || (step.modified.isValid() && step.modified.toSecsSinceEpoch() > 0)) continue;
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
