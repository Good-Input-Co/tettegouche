/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "VoiceClient.h"
#include "VoicePlace.h"

#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace {
// The model stays ready between one thing said and the next, then gives its
// memory back.
constexpr int Unused = 2 * 60 * 1000;
// The last words take about half a second; past this the program is stuck.
constexpr int Late = 20 * 1000;
// It says there is no microphone well before the first, and has stopped
// listening by itself before the second.
constexpr int Deaf = 10 * 1000;
constexpr int Longest = 70 * 1000;
// Beside the program's model, the last of its package to be unpacked.
constexpr const char *ModelsLast = "/tokens.txt";
// No line it writes is longer than a couple of minutes of speech.
constexpr qsizetype LongestLine = 64 * 1024;
// How sure to be of a name that was not heard as written, from counting many
// voices (docs/VOICE.md): to open it, to put it in the field, and to list it
// first under the words as they were heard.
constexpr double OpensWithin = 8;
constexpr double NamesWithin = 5;
// As good as heard as written, asked to be opened: less far ahead will do.
constexpr double HeardAhead = 4.5;
constexpr double HeardWithin = 2.5;
constexpr double ClearlyAhead = 8;
constexpr double ListsWithin = 14;
constexpr double ListsAhead = 5;
constexpr int NameWords = 4;
// A word or two that sound this near a name list it, whatever comes next.
constexpr double ListsNear = 11;
constexpr int FewWords = 2;
// Heard before a name, the first also where something else was.
constexpr const char *Leads[] = {"Open", "Open up", "Opened", "Launch", "Find", "Search for", "Look for", "Show me"};
}

VoiceClient::VoiceClient(QObject *parent)
    : QObject(parent)
    , m_program(QString::fromLatin1(VoicePlace::Program))
    , m_arguments{QString::fromLatin1(VoicePlace::Model), QStringLiteral("--for"), QStringLiteral("Search")}
    , m_deafMs(Deaf)
{
    m_process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &VoiceClient::read);
    connect(&m_process, &QProcess::errorOccurred, this, [this] { failed(QStringLiteral("voice")); });
    connect(&m_process, &QProcess::finished, this, [this] { failed(QStringLiteral("voice")); });
    m_unused.setSingleShot(true);
    m_unused.setInterval(Unused);
    // Its input ending is what tells it to leave.
    connect(&m_unused, &QTimer::timeout, this, [this] { m_process.closeWriteChannel(); });
    m_late.setSingleShot(true);
    m_late.setInterval(Late);
    connect(&m_late, &QTimer::timeout, this, [this] { m_process.kill(); });
    m_deaf.setSingleShot(true);
    connect(&m_deaf, &QTimer::timeout, this, [this] { m_process.kill(); });
    look();
}

VoiceClient::~VoiceClient()
{
    m_process.disconnect(this);
    m_process.closeWriteChannel();
    if (m_process.state() != QProcess::NotRunning && !m_process.waitForFinished(1000)) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

void VoiceClient::setProgram(const QString &program, const QStringList &arguments, int unusedMs, int lateMs, int deafMs)
{
    m_program = program;
    m_arguments = arguments;
    if (unusedMs > 0) m_unused.setInterval(unusedMs);
    if (lateMs > 0) m_late.setInterval(lateMs);
    if (deafMs > 0) m_deafMs = deafMs;
    look();
}

QStringList VoiceClient::places() const
{
    return {m_program, m_arguments.value(0) + QLatin1String(ModelsLast)};
}

void VoiceClient::look()
{
    const QFileInfo model(m_arguments.value(0));
    const bool found = QFileInfo(m_program).isExecutable() && model.exists()
        && (!model.isDir() || QFileInfo::exists(model.filePath() + QLatin1String(ModelsLast)));
    if (found == m_available) return;
    m_available = found;
    Q_EMIT availableChanged();
}

void VoiceClient::start()
{
    m_text.clear();
    m_process.start(m_program, m_arguments);
    m_names = m_findNames ? m_findNames() : QList<VoiceNames::Name>();
    for (const char *lead : Leads) order(QByteArray("before ") + lead);
    for (const VoiceNames::Name &name : std::as_const(m_names)) order("name " + name.text.toUtf8());
}

void VoiceClient::prepare()
{
    if (!m_available || m_state != Quiet || m_process.state() != QProcess::NotRunning) return;
    start();
    m_unused.start();
}

void VoiceClient::begin(bool byItself)
{
    if (!m_available || m_state != Quiet) return;
    m_unused.stop();
    // One on its way out has had its input closed, and can't be asked again.
    if (m_process.state() != QProcess::NotRunning && !m_process.isWritable()) {
        m_process.blockSignals(true);
        if (!m_process.waitForFinished(500)) {
            m_process.kill();
            m_process.waitForFinished(500);
        }
        m_process.blockSignals(false);
    }
    if (m_process.state() == QProcess::NotRunning) start();
    if (!m_words.isEmpty()) {
        m_words.clear();
        Q_EMIT wordsChanged();
    }
    m_near.reset();
    enter(Listening);
    order(byItself ? "listen" : "start");
    if (byItself) m_deaf.start(m_deafMs);
}

void VoiceClient::end()
{
    if (m_state != Listening) return;
    order("stop");
    enter(Finishing);
    m_late.start();
}

void VoiceClient::drop()
{
    if (m_state == Quiet) return;
    m_late.stop();
    if (m_state == Listening) {
        order("drop");
    } else {
        // The microphone is shut; its last words are still on their way and
        // are not wanted. Its leaving is quicker than telling them apart.
        m_process.closeWriteChannel();
    }
    enter(Quiet);
    m_unused.start();
}

void VoiceClient::order(const QByteArray &word)
{
    m_process.write(word + '\n');
}

void VoiceClient::enter(State state)
{
    m_state = state;
    m_hearing = false;
    m_deaf.stop();
    if (state != Listening && m_level != 0) {
        m_level = 0;
        Q_EMIT levelChanged();
    }
    if (state == Quiet && !m_words.isEmpty()) {
        m_words.clear();
        Q_EMIT wordsChanged();
    }
    Q_EMIT stateChanged();
}

void VoiceClient::failed(const QString &what)
{
    m_late.stop();
    if (m_state == Quiet) return;
    enter(Quiet);
    Q_EMIT problem(what);
}

void VoiceClient::read()
{
    m_text += m_process.readAllStandardOutput();
    for (qsizetype end = m_text.indexOf('\n'); end >= 0; end = m_text.indexOf('\n')) {
        const QString line = QString::fromUtf8(m_text.first(end));
        m_text.remove(0, end + 1);
        take(line.section(QLatin1Char(' '), 0, 0), line.section(QLatin1Char(' '), 1).trimmed());
    }
    if (m_text.size() > LongestLine) m_process.kill();
}

void VoiceClient::take(const QString &kind, const QString &rest)
{
    if (kind == QLatin1String("problem")) {
        // Its input ending is what shuts a microphone and sends it off,
        // whatever went wrong; the next hold starts a new one.
        m_process.closeWriteChannel();
        failed(rest == QLatin1String("mic") ? rest : QStringLiteral("voice"));
        return;
    }
    if (m_state == Quiet) return;
    if (kind == QLatin1String("level") && m_state == Listening) {
        if (!m_hearing) {
            m_hearing = true;
            if (m_deaf.isActive()) m_deaf.start(Longest);
            Q_EMIT stateChanged();
        }
        m_level = std::clamp(rest.toDouble(), 0.0, 1.0);
        Q_EMIT levelChanged();
    } else if (kind == QLatin1String("words")) {
        if (m_words != rest) {
            m_words = rest;
            Q_EMIT wordsChanged();
        }
    } else if (kind == QLatin1String("ended") && m_state == Listening) {
        // Its microphone is shut already.
        enter(Finishing);
        m_late.start();
    } else if (kind == QLatin1String("near")) {
        const QStringList parts = rest.split(QLatin1Char('\t'));
        const QStringList numbers = parts.constFirst().split(QLatin1Char(' '));
        if (parts.size() == 3 && numbers.size() == 2)
            m_near = Near{numbers.at(0).toDouble(), numbers.at(1).toDouble(), parts.at(1), parts.at(2)};
    } else if (kind == QLatin1String("final")) {
        m_late.stop();
        m_unused.start();
        enter(Quiet);
        Q_EMIT said(rest);
    }
}

QString VoiceClient::asTyped(const QString &said)
{
    QString text = said.simplified();
    // The stop a sentence ends with, but never the one in "3 p.m."
    static const QRegularExpression halfDay(QStringLiteral("\\b[ap]\\.m\\.$"), QRegularExpression::CaseInsensitiveOption);
    while ((text.endsWith(QLatin1Char('.')) && !halfDay.match(text).hasMatch()) || text.endsWith(QLatin1Char(','))
           || text.endsWith(QLatin1Char('!')))
        text.chop(1);
    text = text.trimmed();
    // Said to a person, not typed in a field: "Open Krita, please."
    static const QRegularExpression please(QStringLiteral(",? please$|^please,? "), QRegularExpression::CaseInsensitiveOption);
    text.remove(please);
    static const QRegularExpression ask(QStringLiteral("^(?:open|opened|launch|find|search for|look for|show me)(?: up)?[,.:;]? (?=\\S)"),
                                        QRegularExpression::CaseInsensitiveOption);
    const QString named = QString(text).remove(ask);
    return named.isEmpty() ? text : named;
}

QVariantMap VoiceClient::meaning(const QString &said) const
{
    const QString typed = asTyped(said);
    const auto as = [&said](const QString &text, bool opens, const QString &id, bool asked = false) {
        return QVariantMap{{QStringLiteral("typed"), text}, {QStringLiteral("opens"), opens}, {QStringLiteral("id"), id},
                           {QStringLiteral("asked"), opens || asked || asksToOpen(said)}};
    };
    const QVariantMap plain = as(typed, asksToOpen(said), {});
    const QString heard = VoiceNames::letters(typed);
    if (heard.isEmpty()) return plain;
    const VoiceNames::Name *found = nullptr;
    for (const VoiceNames::Name &name : m_names) {
        // Heard in pieces, "Fire, fox", it is still that name, and only
        // written whole does Search find it.
        if (const QString whole = VoiceNames::beginning(name.text, heard); whole.size() == name.text.size())
            return as(whole.compare(typed, Qt::CaseInsensitive) == 0 ? typed : whole, asksToOpen(said), {});
        if (m_near && name.text == m_near->text) found = &name;
    }
    if (!found) return plain;
    // "Open" may be misheard too, "Up and Dolphin", or run into the name,
    // "Open-alpit" or "Opencade", but one word alone that doesn't begin so is
    // never taken for two.
    static const QRegularExpression between(QStringLiteral("\\w[^\\w']+\\w|^open\\w"), QRegularExpression::CaseInsensitiveOption);
    const bool opens = asksToOpen(m_near->lead + QLatin1Char(' ') + found->text)
        && (asksToOpen(said) || said.contains(between));
    const bool clearly = m_near->ahead >= ClearlyAhead && m_near->behind <= (opens && !found->first ? OpensWithin : NamesWithin);
    if (clearly || (opens && m_near->ahead >= HeardAhead && m_near->behind <= HeardWithin)) return as(found->text, opens, found->id);
    // Further off, the words stay as they were heard and nothing opens, unless
    // they begin a name as it is written.
    for (const VoiceNames::Name &name : m_names)
        if (VoiceNames::letters(name.text).startsWith(heard)) {
            const QString words = VoiceNames::beginning(name.text, heard);
            return words.isEmpty() ? plain : as(words.compare(typed, Qt::CaseInsensitive) == 0 ? typed : words, asksToOpen(said), {});
        }
    const auto words = typed.count(QLatin1Char(' ')) + 1;
    if ((m_near->ahead >= ListsAhead && m_near->behind <= ListsWithin && words <= NameWords)
        || (m_near->behind <= ListsNear && words <= FewWords))
        return as(typed, false, found->id, opens);
    return plain;
}

QString VoiceClient::named(const QString &text) const
{
    const QString said = VoiceNames::letters(text);
    for (const VoiceNames::Name &name : m_names)
        if (!said.isEmpty() && VoiceNames::letters(name.text) == said) return name.id;
    return {};
}

bool VoiceClient::asksToOpen(const QString &said)
{
    static const QRegularExpression ask(QStringLiteral("^(?:please,? )?(?:open|opened|launch)(?: up)?[,.:;]? (?=\\S)"),
                                        QRegularExpression::CaseInsensitiveOption);
    return ask.match(said.simplified()).hasMatch();
}
