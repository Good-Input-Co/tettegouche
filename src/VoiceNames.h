/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KApplicationTrader>
#include <KPluginMetaData>

#include <QDir>
#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>

// The names on this computer that someone may say: its applications, its
// settings pages and the folders at home. Handed to the program that listens
// and to nothing else, so it knows "Krita" where it would write "creator".
namespace VoiceNames {

struct Name {
    QString text;
    // The application's storage id or the settings page's plugin; empty for a
    // folder, or where two answer to the name.
    QString id;
    // Only the first word of an application's name.
    bool first = false;
};

inline QString letters(const QString &text)
{
    QString kept;
    for (const QChar letter : text)
        if (letter.isLetterOrNumber()) kept += letter.toCaseFolded();
    return kept;
}

// The whole words a name begins with that have these letters, as they are
// written; the name itself where it has no others. Empty where no word ends there.
inline QString beginning(const QString &name, const QString &heard)
{
    QString kept;
    for (qsizetype i = 0; i < name.size() && kept.size() < heard.size(); ++i) {
        if (name.at(i).isLetterOrNumber()) kept += name.at(i).toCaseFolded();
        if (kept != heard) continue;
        qsizetype end = i + 1;
        while (end < name.size() && !name.at(end).isLetterOrNumber()) ++end;
        if (end == name.size()) return name;
        return end > i + 1 ? name.first(i + 1) : QString();
    }
    return {};
}

class List
{
public:
    void add(const QString &text, const QString &id, bool first = false)
    {
        const QString said = text.simplified();
        const QString key = letters(said);
        if (key.size() < 2) return;
        if (const auto known = m_places.constFind(key); known != m_places.cend()) {
            // The first kind added keeps its name; two of one kind share it.
            if (*known >= m_kind && m_names[*known].id != id) m_names[*known].id.clear();
            return;
        }
        m_places.insert(key, m_names.size());
        m_names.append({said, id, first});
    }
    // An application, and what people call it: "Chrome" for Google Chrome,
    // "GIMP" for GNU Image Manipulation Program, "Output" for Output Browser.
    void addApplication(const QString &name, const QString &id)
    {
        add(name, id);
        static const QRegularExpression maker(QStringLiteral("^(?:Google|Mozilla|Microsoft|GNOME|KDE|LibreOffice) (?=\\S)"));
        static const QRegularExpression word(QStringLiteral("^[A-Za-z]{4,}$"));
        const QString own = QString(name).remove(maker);
        if (own != name) m_other.append({own, id});
        // A short first word sounds like too much else.
        static const QRegularExpression first(QStringLiteral("^[A-Za-z]{5,}(?= \\S)"));
        if (const auto match = first.match(own); match.hasMatch()) m_other.append({match.captured(), id, true});
        QString last = id.section(QLatin1Char('/'), -1);
        if (last.endsWith(QLatin1String(".desktop"))) last.chop(8);
        // Only one named in full, as org.gimp.GIMP, ends in a name.
        if (last.count(QLatin1Char('.')) < 2) return;
        last = last.section(QLatin1Char('.'), -1);
        if (word.match(last).hasMatch() && !letters(name).contains(letters(last))) m_other.append({last, id});
    }
    void nextKind()
    {
        // After every application's own name, which it never takes.
        m_kind = m_names.size();
        for (const Name &other : std::as_const(m_other)) add(other.text, other.id, other.first);
        m_other.clear();
        m_kind = m_names.size();
    }
    QList<Name> names() const { return m_names; }

private:
    QList<Name> m_names;
    QList<Name> m_other;
    QHash<QString, qsizetype> m_places;
    qsizetype m_kind = 0;
};

inline QList<Name> here()
{
    List list;
    const auto applications = KApplicationTrader::query([](const KService::Ptr &service) { return !service->noDisplay(); });
    for (const KService::Ptr &service : applications) list.addApplication(service->name(), service->storageId());
    list.nextKind();
    for (const QString &where : {QStringLiteral("plasma/kcms/systemsettings"), QStringLiteral("plasma/kcms/systemsettings_qwidgets")})
        for (const KPluginMetaData &page : KPluginMetaData::findPlugins(where)) list.add(page.name(), page.pluginId());
    list.nextKind();
    for (const QString &folder : QDir::home().entryList(QDir::Dirs | QDir::NoDotAndDotDot)) list.add(folder, {});
    return list.names();
}

}
