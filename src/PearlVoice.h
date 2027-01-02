/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "VoiceClient.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <memory>

// The microphone beside the dot (docs/VOICE.md): one tap listens, right there
// in the panel. "Open" and an application's name opens it, or brings it
// forward, and Search never comes up; anything else goes on to Search.
class PearlVoice : public QObject
{
    Q_OBJECT
    // The voice package is installed.
    Q_PROPERTY(bool offered READ offered NOTIFY offeredChanged)
    Q_PROPERTY(VoiceClient *client READ client CONSTANT)
    // What came of it, for as long as the island says so: "opening", "open"
    // (already), "stayed" (open, but it did not come forward), "nothing"
    // (heard), "mic" (none to hear with), "stopped", or "".
    Q_PROPERTY(QString outcome READ outcome NOTIFY outcomeChanged)
    // The application it is about.
    Q_PROPERTY(QString name READ name NOTIFY outcomeChanged)
    Q_PROPERTY(QString icon READ icon NOTIFY outcomeChanged)

public:
    // Who does what is asked for. Search knows what is open and takes the
    // words; `start` is left empty but in tests.
    struct Ways {
        std::function<void(const QString &id, const std::function<void(bool)> &answered)> isOpen;
        std::function<void(const QString &id, const std::function<void(int)> &answered)> bring;
        std::function<void(const QString &id)> start;
        std::function<void(const QVariantMap &meant)> search;
    };
    explicit PearlVoice(Ways ways, QObject *parent = nullptr);

    bool offered() const { return m_client.available(); }
    VoiceClient *client() { return &m_client; }
    QString outcome() const { return m_outcome; }
    QString name() const { return m_name; }
    QString icon() const { return m_icon; }

    // Looks again for the package.
    Q_INVOKABLE void look() { m_client.look(); }
    // Turned on or off. Turned on without the package, it waits for it:
    // Settings downloads it then.
    Q_INVOKABLE void want(bool on);
    // Listens, or ends it sooner; true when it now listens.
    Q_INVOKABLE bool tap();
    // Forgets what is being said, and what was about to open.
    Q_INVOKABLE void forget();
    Q_INVOKABLE void openSoundSettings();

Q_SIGNALS:
    void offeredChanged();
    void outcomeChanged();

private:
    void take(const QString &said);
    void open(const QString &id);
    void start(const QString &id);
    void say(const QString &outcome, int forMs);

    void await();

    VoiceClient m_client;
    std::unique_ptr<QFileSystemWatcher> m_arrival;
    Ways m_ways;
    QString m_outcome;
    QString m_name;
    QString m_icon;
    QTimer m_rest;
    // Counts what was asked for, so an answer to one forgotten does nothing.
    int m_asked = 0;
};
