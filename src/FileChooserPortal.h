/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

// One rule of a file type an application accepts: a name pattern such as
// "*.jpg" (kind 0) or a type such as "image/jpeg" (kind 1).
struct PickRule {
    uint kind = 0;
    QString pattern;
};
// A file type an application offers, as "Images" with its rules.
struct PickFilter {
    QString name;
    QList<PickRule> rules;
};
// A choice an application adds beside the files, such as an encoding, and
// the option it starts on.
struct PickChoiceOption {
    QString id;
    QString label;
};
struct PickChoice {
    QString id;
    QString label;
    QList<PickChoiceOption> options;
    QString initial;
};
// A choice as it is answered: its id and the option taken.
struct PickChosen {
    QString id;
    QString option;
};

Q_DECLARE_METATYPE(PickRule)
Q_DECLARE_METATYPE(PickFilter)
Q_DECLARE_METATYPE(PickChoiceOption)
Q_DECLARE_METATYPE(PickChoice)
Q_DECLARE_METATYPE(PickChosen)

QDBusArgument &operator<<(QDBusArgument &argument, const PickRule &rule);
const QDBusArgument &operator>>(const QDBusArgument &argument, PickRule &rule);
QDBusArgument &operator<<(QDBusArgument &argument, const PickFilter &filter);
const QDBusArgument &operator>>(const QDBusArgument &argument, PickFilter &filter);
QDBusArgument &operator<<(QDBusArgument &argument, const PickChoiceOption &option);
const QDBusArgument &operator>>(const QDBusArgument &argument, PickChoiceOption &option);
QDBusArgument &operator<<(QDBusArgument &argument, const PickChoice &choice);
const QDBusArgument &operator>>(const QDBusArgument &argument, PickChoice &choice);
QDBusArgument &operator<<(QDBusArgument &argument, const PickChosen &chosen);
const QDBusArgument &operator>>(const QDBusArgument &argument, PickChosen &chosen);

// The desktop portal's file chooser, as xdg-desktop-portal asks a desktop
// for it: an application's Open or Save, answered by Search's Files rather
// than Plasma's dialog. Each request goes to ask as a plain map, and its
// answer waits until answer is called with the same handle; the portal can
// withdraw a request still open, which goes to withdraw. It is used only
// where the portal's settings name Tettegouche for the file chooser.
class FileChooserPortal final : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.FileChooser")
    Q_PROPERTY(uint version READ version CONSTANT)
public:
    using Ask = std::function<void(const QVariantMap &request)>;
    using Withdraw = std::function<void(const QString &handle)>;

    static constexpr auto ServiceName = "org.freedesktop.impl.portal.desktop.tettegouche";
    static constexpr auto ObjectPath = "/org/freedesktop/portal/desktop";

    // The portal's answers.
    enum Response : uint { Chosen = 0, Cancelled = 1, Failed = 2 };

    FileChooserPortal(Ask ask, Withdraw withdraw, QObject *parent = nullptr);

    uint version() const { return 4; }

    // Puts the portal on the bus at its path and takes its name; false
    // when another program already answers by that name.
    bool publish(QDBusConnection bus);

    // The request as Search reads it: "handle", "kind" ("open", "save" or
    // "saveFiles"), "heading" (what the application wants, in Search's own
    // words), "app" (its name, or empty), "multiple", "directory",
    // "filters" (each with "name", "patterns", "mimeTypes", the "endings" its
    // names have and the "ending" a new name is given, or empty), "filter"
    // (the one to start on, or -1), "name" (a name to save as), "folder"
    // (where to start), "accept" (the application's word for Open or Save,
    // or empty) and "files" (the names Save files is to write).
    static QVariantMap readRequest(const QString &handle, const QString &kind, const QString &appId,
                                   const QVariantMap &options);
    // The application's name, from its desktop entry.
    static QString applicationName(const QString &appId);

    // Answers the request: the paths chosen and the type the person had on,
    // or -1. Cancelled and Failed send no paths.
    void answer(const QString &handle, uint response, const QStringList &paths = {}, int filter = -1);
    bool pending(const QString &handle) const { return m_pending.contains(handle); }

public Q_SLOTS:
    uint OpenFile(const QDBusObjectPath &handle, const QString &app_id, const QString &parent_window,
                  const QString &title, const QVariantMap &options, QVariantMap &results);
    uint SaveFile(const QDBusObjectPath &handle, const QString &app_id, const QString &parent_window,
                  const QString &title, const QVariantMap &options, QVariantMap &results);
    uint SaveFiles(const QDBusObjectPath &handle, const QString &app_id, const QString &parent_window,
                   const QString &title, const QVariantMap &options, QVariantMap &results);

private:
    uint take(const QString &kind, const QDBusObjectPath &handle, const QString &appId, const QVariantMap &options);

    struct Pending {
        QDBusMessage message;
        QString bus;
        QString kind;
        QList<PickFilter> filters;
        QList<PickChoice> choices;
        QStringList files;
        QObject *request = nullptr;
    };
    Ask m_ask;
    Withdraw m_withdraw;
    QHash<QString, Pending> m_pending;
};
