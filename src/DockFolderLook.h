/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QString>

// How Shuffle's dock draws its folders, so a folder in Apps is drawn the same.
// The dock keeps its Folder look in shuffledockrc and the appearance its main
// colour in shufflelookrc; both are read when they change. Without Shuffle
// neither file is there, and a folder is a badge.
class DockFolderLook : public QObject
{
    Q_OBJECT
    // "badge", "pearl" or "color".
    Q_PROPERTY(QString look READ look NOTIFY changed)
    // The look's main colour as "#rrggbb", or empty where it names none.
    Q_PROPERTY(QString mainColor READ mainColor NOTIFY changed)

public:
    explicit DockFolderLook(QObject *parent = nullptr);

    [[nodiscard]] QString look() const { return m_look; }
    [[nodiscard]] QString mainColor() const { return m_mainColor; }
    void read();

Q_SIGNALS:
    void changed();

private:
    QString m_look;
    QString m_mainColor;
};
