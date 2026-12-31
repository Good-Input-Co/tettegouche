/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "PearlVoice.h"
#include "SettingsPage.h"
#include "UseRecord.h"

#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <QDir>
#include <QFileInfo>

#include <utility>

namespace {
// Long enough to read that it was open already.
constexpr int BeforeBringing = 1200;
constexpr int Opening = 1300;
constexpr int Nothing = 2600;
constexpr int Told = 3500;
// Time to reach Sound settings.
constexpr int NoMicrophone = 6000;
}

PearlVoice::PearlVoice(Ways ways, QObject *parent)
    : QObject(parent)
    , m_ways(std::move(ways))
{
    m_rest.setSingleShot(true);
    connect(&m_rest, &QTimer::timeout, this, [this] { say({}, 0); });
    connect(&m_client, &VoiceClient::availableChanged, this, &PearlVoice::offeredChanged);
    connect(&m_client, &VoiceClient::said, this, &PearlVoice::take);
    connect(&m_client, &VoiceClient::problem, this, [this](const QString &what) {
        if (what == QLatin1String("mic")) say(what, NoMicrophone);
        else say(QStringLiteral("stopped"), Told);
    });
}

void PearlVoice::want(bool on)
{
    m_client.look();
    m_arrival.reset();
    if (!on || m_client.available()) return;
    m_arrival = std::make_unique<QFileSystemWatcher>();
    connect(m_arrival.get(), &QFileSystemWatcher::directoryChanged, this, &PearlVoice::await);
    await();
}

// Watches the nearest folder there is on the way to each part of the package,
// and stops once all of it is there.
void PearlVoice::await()
{
    m_client.look();
    if (!m_arrival) return;
    if (m_client.available()) {
        m_arrival.release()->deleteLater();
        return;
    }
    bool closer = false;
    for (const QString &part : m_client.places()) {
        QDir folder = QFileInfo(part).absolutePath();
        while (!folder.exists() && !folder.isRoot()) folder.setPath(QFileInfo(folder.path()).absolutePath());
        if (!m_arrival->directories().contains(folder.path()) && m_arrival->addPath(folder.path())) closer = true;
    }
    // What came before a folder was watched wakes nothing: look once more.
    if (closer) await();
}

bool PearlVoice::tap()
{
    m_client.look();
    if (m_client.listening()) {
        // Nothing said yet, there is nothing to work out.
        if (m_client.words().isEmpty()) m_client.drop();
        else m_client.end();
        return false;
    }
    // Something is on its way already.
    if (!m_client.available() || m_client.finishing() || m_outcome == QLatin1String("opening")
        || m_outcome == QLatin1String("open"))
        return false;
    ++m_asked;
    say({}, 0);
    m_client.begin(true);
    return m_client.listening();
}

void PearlVoice::forget()
{
    ++m_asked;
    m_client.drop();
    say({}, 0);
}

void PearlVoice::say(const QString &outcome, int forMs)
{
    m_rest.stop();
    if (forMs > 0) m_rest.start(forMs);
    if (outcome.isEmpty() && m_outcome.isEmpty()) return;
    m_outcome = outcome;
    Q_EMIT outcomeChanged();
}

void PearlVoice::take(const QString &said)
{
    const QVariantMap meant = m_client.meaning(said);
    const QString typed = meant.value(QStringLiteral("typed")).toString();
    if (typed.isEmpty()) {
        say(QStringLiteral("nothing"), Nothing);
        return;
    }
    if (meant.value(QStringLiteral("opens")).toBool()) {
        QString id = meant.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) id = m_client.named(typed);
        // An application shown in Apps, and only one; a settings page, or a
        // name two share, is Search's to open or ask about.
        const KService::Ptr service = id.isEmpty() ? KService::Ptr() : KService::serviceByStorageId(id);
        if (service && service->isApplication() && !service->noDisplay()) {
            m_name = service->name();
            m_icon = service->icon();
            open(service->storageId());
            return;
        }
    }
    m_ways.search(meant);
}

void PearlVoice::open(const QString &id)
{
    // Said at once, and corrected should it be open already.
    say(QStringLiteral("opening"), 0);
    const int asked = m_asked;
    m_ways.isOpen(id, [this, id, asked](bool isOpen) {
        if (asked != m_asked) return;
        if (!isOpen) {
            start(id);
            return;
        }
        say(QStringLiteral("open"), 0);
        QTimer::singleShot(BeforeBringing, this, [this, id, asked] {
            if (asked != m_asked) return;
            m_ways.bring(id, [this, id, asked](int came) {
                if (asked != m_asked) return;
                if (came > 0) say({}, 0);
                else if (came < 0) say(QStringLiteral("stayed"), Told);
                // Closed in the meantime.
                else start(id);
            });
        });
    });
}

void PearlVoice::start(const QString &id)
{
    say(QStringLiteral("opening"), Opening);
    if (m_ways.start) {
        m_ways.start(id);
        return;
    }
    const KService::Ptr service = KService::serviceByStorageId(id);
    if (!service) return;
    auto *job = new KIO::ApplicationLauncherJob(service, this);
    job->start();
    noteApplicationUsed(id);
}

void PearlVoice::openSoundSettings()
{
    say({}, 0);
    openSettingsPage(QStringLiteral("sound"));
}
