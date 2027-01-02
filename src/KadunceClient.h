/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QString>
#include <QStringList>
#include <QVariantList>

// Kadunce's interface, which it serves on KWin's name. Every call Search makes
// to Kadunce is built here, so the service, path and interface are named once.
namespace Kadunce
{
inline QString service() { return QStringLiteral("org.kde.KWin"); }
inline QString path() { return QStringLiteral("/Kadunce"); }
inline QString interface() { return QStringLiteral("co.goodinput.Kadunce"); }

inline QDBusMessage method(const QString &name, const QVariantList &arguments = {})
{
    QDBusMessage request = QDBusMessage::createMethodCall(service(), path(), interface(), name);
    request.setArguments(arguments);
    return request;
}

// Waits for Kadunce's answer, at most `timeout` milliseconds.
inline QDBusMessage call(const QString &name, const QVariantList &arguments, int timeout)
{
    return QDBusConnection::sessionBus().call(method(name, arguments), QDBus::Block, timeout);
}

// Asks without waiting; the answer comes to whoever watches the call.
inline QDBusPendingCall ask(const QString &name, const QVariantList &arguments = {}, int timeout = -1)
{
    return QDBusConnection::sessionBus().asyncCall(method(name, arguments), timeout);
}

// Tells Kadunce something that needs no answer.
inline void tell(const QString &name, const QVariantList &arguments = {})
{
    QDBusConnection::sessionBus().asyncCall(method(name, arguments));
}

inline const QString OpenBeside = QStringLiteral("openBeside");
// The windows a saved layout brought over from other workspaces ({token,
// count, names}, empty for none), putting them back by that token, and the
// signal that either changed.
inline const QString BroughtOver = QStringLiteral("layoutBroughtOver");
inline const QString PutBackBroughtOver = QStringLiteral("putBackBroughtOver");
inline const QString BroughtOverChanged = QStringLiteral("layoutBroughtOverChanged");
// An application's own window kept beside the cards, for a panel that shows
// and folds it (Kadunce's docs/REQUESTS.md).
inline const QString HeldPath = QStringLiteral("/Kadunce/Held");
inline const QString HeldInterface = QStringLiteral("co.goodinput.Kadunce.Held");
// The name of a layer surface that Kadunce keeps over the window it holds.
inline const QString HeldCover = QStringLiteral("kadunce-held");

// The next window one of these applications opens shares the view with the
// card in front where both fit, and has a view of its own after it where they
// don't, however new windows open otherwise. Kadunce decides which, and one
// without the call opens the window as any other. Waited for briefly, so that
// it is known before the window comes.
inline void openBeside(const QStringList &applicationIds)
{
    call(OpenBeside, {QVariant(applicationIds)}, 300);
}

// Follows one of Kadunce's signals.
inline bool follow(const QString &signal, QObject *receiver, const char *slot)
{
    return QDBusConnection::sessionBus().connect(service(), path(), interface(), signal, receiver, slot);
}
}
