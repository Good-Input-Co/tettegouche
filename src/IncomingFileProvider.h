#pragma once
#include <QObject>
#include <QVariantList>
#include <QHash>
#include <QMap>
#include <QTimer>
#include <QSocketNotifier>

class IncomingFileProvider : public QObject {
    Q_OBJECT
public:
    explicit IncomingFileProvider(const QString &directory, QObject *parent = nullptr,
                                  int quietMs = 2000, int idleMs = 5000);
    ~IncomingFileProvider() override;
    QVariantList activities() const;
    bool valid() const { return m_watch >= 0; }
    void consume(const QString &id);
    bool matchesFile(const QVariantMap &row) const;
    QString directory() const { return m_directory; }
    // How long a file moved in waits to see whether it came alone.
    int m_aloneMs = 400;
Q_SIGNALS:
    void changed();
    // A browser gave its partial file the final name: its own word that the
    // download is whole. The map is a finished job, as FinishNotices reads it.
    void arrived(const QVariantMap &end);
private:
    struct Entry {
        QString id, name, identity;
        qint64 size = 0, deadline = 0;
        bool settling = false;
        QString stamp;
        int quietChecks = 0;
    };
    void drain();
    void arm();
    void watchParent();
    void unwatchParent();
    void touch(const QString &name, bool settling);
    void scheduleExpiry();
    void expire();
    QString m_directory;
    int m_fd = -1, m_watch = -1, m_parentWatch = -1;
    int m_quietMs, m_idleMs, m_serial = 0;
    QSocketNotifier *m_notifier = nullptr;
    QMap<QString, Entry> m_entries;
    QMap<quint32, Entry> m_moves;
    QHash<QString, qint64> m_ended;
    QTimer m_expiry;
    // Whole files moved in from outside, waiting out m_aloneMs: one alone is
    // an arrival, several at once were moved in by the person.
    QVariantList m_movedIn;
    QTimer m_alone;
};
