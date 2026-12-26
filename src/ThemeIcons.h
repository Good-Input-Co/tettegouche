/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KIconLoader>

#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QTimer>

#include <chrono>

namespace tettegouche
{
// Kirigami's Icon looks its icon up when its name, its size or its colours
// change, and keeps that picture after. Another icon theme changes none of the
// three, so the item goes on drawing the picture it has until it is polished.
// This asks that of every Icon at or under an object, and says how many were
// asked. An Icon made later looks its icon up as it is made.
inline int lookUpIconsAgain(QObject *object, QSet<QObject *> &seen)
{
    if (!object || seen.contains(object)) return 0;
    seen.insert(object);
    int asked = 0;
    if (auto *item = qobject_cast<QQuickItem *>(object)) {
        if (item->inherits("Icon") && item->property("source").isValid()) {
            item->polish();
            ++asked;
        }
        // What a view draws, such as its rows, is its child on screen
        // without being its child as an object.
        const QList<QQuickItem *> drawn = item->childItems();
        for (QQuickItem *child : drawn) asked += lookUpIconsAgain(child, seen);
    }
    const QObjectList owned = object->children();
    for (QObject *child : owned) asked += lookUpIconsAgain(child, seen);
    return asked;
}

// The same for every window of this program, shown or not: a hidden one looks
// its icons up as it next shows.
inline int lookUpIconsAgain()
{
    QSet<QObject *> seen;
    int asked = 0;
    const QWindowList windows = QGuiApplication::allWindows();
    for (QWindow *window : windows) {
        auto *quick = qobject_cast<QQuickWindow *>(window);
        if (!quick) continue;
        asked += lookUpIconsAgain(quick->contentItem(), seen);
        asked += lookUpIconsAgain(quick, seen);
    }
    return asked;
}

// Keeps the icons on screen in step with the icon theme, for as long as
// context lives. KDE says icons changed once for each kind of icon, and takes
// up the new theme somewhere among those; the icons are looked up again once
// the last has been heard.
inline void followIconTheme(QObject *context)
{
    auto *settle = new QTimer(context);
    settle->setSingleShot(true);
    settle->setInterval(std::chrono::milliseconds(300));
    QObject::connect(settle, &QTimer::timeout, context, [] { lookUpIconsAgain(); });
    QObject::connect(KIconLoader::global(), &KIconLoader::iconChanged, settle, qOverload<>(&QTimer::start));
}
}
