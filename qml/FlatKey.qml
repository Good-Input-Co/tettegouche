/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// A face drawn the Itasca 2.0 way, light fixed from above, in flat shades
// and lines on the object itself: no gradient, glow, grain or shadow, so
// every layer can draw it the same. Lines strong enough to carry the light on
// a bright screen (16 Dec). A raised key: a 1 px lit top edge, a 2 px shaded
// base and a 1 px line just under it. A sunk well: a 3 px shaded top inside
// (two shades), a 1 px line just above it and a 1 px lit lip just below it.
Item {
    id: flat
    property color fill
    // A key's lit top edge and shaded base; a well's shaded top and lit lip.
    property color topLine
    property color bottomLine
    // A key's line under it; transparent for the main button.
    property color underLine: Qt.rgba(0, 0, 0, 0.35)
    // How deep a key's shaded base runs: 1 for the main button.
    property int baseWidth: 2
    // A well, and its second shade and the line above it.
    property bool sunk: false
    property color softLine: Qt.rgba(0, 0, 0, 0.35)
    property color aboveLine: Qt.rgba(0, 0, 0, 0.35)
    property real radius: height / 2

    // Outside the face, one pixel out of step.
    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: -1
        radius: flat.radius
        color: flat.sunk ? flat.bottomLine : flat.underLine
    }
    Rectangle {
        visible: flat.sunk
        anchors.fill: parent
        anchors.topMargin: -1
        radius: flat.radius
        color: flat.aboveLine
    }
    // The face, its lines stacked as its own shape.
    Rectangle {
        anchors.fill: parent
        radius: flat.radius
        color: Qt.tint(flat.fill, flat.sunk ? flat.topLine : flat.bottomLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: flat.sunk ? 2 : 0
        anchors.bottomMargin: flat.sunk ? 0 : flat.baseWidth
        radius: flat.radius
        color: Qt.tint(flat.fill, flat.sunk ? flat.softLine : flat.topLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: flat.sunk ? 3 : 1
        anchors.bottomMargin: flat.sunk ? 0 : flat.baseWidth
        radius: Math.max(0, flat.radius - 0.5)
        color: flat.fill
    }
}
