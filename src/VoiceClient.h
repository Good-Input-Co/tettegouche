/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "VoiceNames.h"

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <optional>

// Talking to Search (docs/VOICE.md). The listening is a program of its own,
// shuffle-voice, from an optional package: this starts it, tells it when to
// open and shut the microphone, and hands on the words. Nothing here opens a
// microphone, writes what was said anywhere, or lets another program ask.
class VoiceClient : public QObject
{
    Q_OBJECT
    // The program and its speech model are on this computer.
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    // The microphone is open or on its way.
    Q_PROPERTY(bool listening READ listening NOTIFY stateChanged)
    // Sound is coming in: from here on nothing said is missed.
    Q_PROPERTY(bool hearing READ hearing NOTIFY stateChanged)
    // The microphone shut, and the last words being worked out.
    Q_PROPERTY(bool finishing READ finishing NOTIFY stateChanged)
    // How loud the voice is, from 0 to 1.
    Q_PROPERTY(qreal level READ level NOTIFY levelChanged)
    // What was said so far.
    Q_PROPERTY(QString words READ words NOTIFY wordsChanged)

public:
    explicit VoiceClient(QObject *parent = nullptr);
    ~VoiceClient() override;

    bool available() const { return m_available; }
    bool listening() const { return m_state == Listening; }
    bool hearing() const { return m_state == Listening && m_hearing; }
    bool finishing() const { return m_state == Finishing; }
    qreal level() const { return m_level; }
    QString words() const { return m_words; }

    // The program and what it needs beside it.
    QStringList places() const;
    // Looks again for the program, as when its package was just installed.
    Q_INVOKABLE void look();
    // Gets the program ready with its microphone shut, so the first word
    // isn't waited for.
    Q_INVOKABLE void prepare();
    // Listens until end() or drop(), or `byItself`, until what is said has
    // ended: a moment after the last word, or when none comes.
    Q_INVOKABLE void begin(bool byItself = false);
    // Shuts the microphone and says what was heard.
    Q_INVOKABLE void end();
    // Esc, or Search closing: shuts it and forgets.
    Q_INVOKABLE void drop();

    // What was said, as Search looks for it: without the full stop speech
    // ends with, or "open" and the like before a name.
    Q_INVOKABLE static QString asTyped(const QString &said);
    // What was said, as it is to be searched for: the words in `typed`, and
    // in `id` the application or settings page they most sound like, where it
    // was not heard by name. `opens` says "open" was asked of something clear
    // enough to open by itself, and `asked` that it seems to have
    // been asked at all.
    Q_INVOKABLE QVariantMap meaning(const QString &said) const;
    // The application or settings page of exactly that name, or that first word
    // of a name, where only one has it.
    QString named(const QString &text) const;
    // "Open Krita" asks for it to open; "Krita" alone only looks for it.
    Q_INVOKABLE static bool asksToOpen(const QString &said);

    // Tests give a stand-in for the program, and shorter waits.
    void setProgram(const QString &program, const QStringList &arguments, int unusedMs = 0, int lateMs = 0, int deafMs = 0);
    void setNames(const std::function<QList<VoiceNames::Name>()> &names) { m_findNames = names; }

Q_SIGNALS:
    void availableChanged();
    void stateChanged();
    void levelChanged();
    void wordsChanged();
    // All that was said; empty when nothing was.
    void said(const QString &text);
    // "mic": no microphone to open. "voice": the program could not listen.
    void problem(const QString &what);

private:
    enum State { Quiet, Listening, Finishing };
    void start();
    void read();
    void take(const QString &kind, const QString &rest);
    void enter(State state);
    void failed(const QString &what);
    void order(const QByteArray &word);

    // The name on this computer the words most sound like.
    struct Near {
        // How much less likely than the words themselves, and how far ahead
        // of the next name.
        double behind = 0;
        double ahead = 0;
        QString lead;
        QString text;
    };

    QProcess m_process;
    QString m_program;
    QStringList m_arguments;
    QByteArray m_text;
    QString m_words;
    std::function<QList<VoiceNames::Name>()> m_findNames = &VoiceNames::here;
    QList<VoiceNames::Name> m_names;
    std::optional<Near> m_near;
    QTimer m_unused;
    QTimer m_late;
    // Listening by itself, with no sound come in, or for longer than the
    // program ever would.
    QTimer m_deaf;
    int m_deafMs;
    qreal m_level = 0;
    State m_state = Quiet;
    bool m_hearing = false;
    bool m_available = false;
};
