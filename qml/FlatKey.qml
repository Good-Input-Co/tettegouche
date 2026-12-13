/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// A face drawn the Itasca 2.0 way: one flat shade and two hairlines on the
// object itself, light fixed from above. A raised key catches it on its top
// edge and is darker along its bottom; a sunk well is the other way round.
// No gradient, glow, grain or shadow, so every layer can draw it the same.
Item {
    id: flat
    property color fill
    // The hairline along the top edge and the one along the bottom.
    property color topLine
    property color bottomLine
    property real radius: height / 2

    // The bottom line shows below the face, the top line above it: each is
    // the face's own shape, one pixel out of step.
    Rectangle {
        anchors.fill: parent
        radius: flat.radius
        color: Qt.tint(flat.fill, flat.bottomLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: 1
        radius: flat.radius
        color: Qt.tint(flat.fill, flat.topLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 1
        anchors.bottomMargin: 1
        radius: Math.max(0, flat.radius - 0.5)
        color: flat.fill
    }
}
