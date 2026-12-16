/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// A face drawn the Itasca 2.0 way, light fixed from above. A raised key is
// something to press: a 1 px lit top edge, a 2 px shaded base and a 1 px line
// just under it. A sunk well takes input, such as a level's track: a 3 px
// shaded top inside, a 1 px line just above it and a 1 px lit lip just below
// it. The main button is Ghost White with only its bottom line. Flat shades
// only: no gradient, glow or shadow.
Item {
    id: face
    required property QtObject colors
    // "raised", "sunk" or "main".
    property string kind: "raised"
    // A chosen key, a step brighter than one at rest.
    property bool chosen: false
    property bool hovered: false
    property bool pressed: false
    property real radius: height / 2

    readonly property bool sunk: kind === "sunk"
    readonly property bool main: kind === "main"
    readonly property color baseFill: sunk ? colors.sunkFill
        : main ? colors.mainFill
        : chosen ? colors.chosenKeyFill : colors.keyFill
    readonly property color wash: main ? colors.mainWash : colors.hoverWash
    readonly property color fill: pressed ? Qt.tint(baseFill, Qt.rgba(wash.r, wash.g, wash.b, wash.a * 1.7))
        : hovered ? Qt.tint(baseFill, wash) : baseFill

    // Outside the face, one pixel out of step: a key's line under it; a
    // well's line above it and its lit lip below it.
    Rectangle {
        visible: !face.main
        anchors.fill: parent
        anchors.bottomMargin: -1
        radius: face.radius
        color: face.sunk ? face.colors.sunkLip : face.colors.keyUnderLine
    }
    Rectangle {
        visible: face.sunk
        anchors.fill: parent
        anchors.topMargin: -1
        radius: face.radius
        color: face.colors.sunkAboveLine
    }

    // The face, its lines stacked as its own shape: a key's base shaded
    // (main: one line), its top lit; a well's top shaded three deep.
    Rectangle {
        anchors.fill: parent
        radius: face.radius
        color: Qt.tint(face.fill, face.sunk ? face.colors.sunkShade
            : face.main ? face.colors.mainBottomLine : face.colors.keyBottomLine)
    }
    Rectangle {
        visible: !face.main
        anchors.fill: parent
        anchors.topMargin: face.sunk ? 2 : 0
        anchors.bottomMargin: face.sunk ? 0 : 2
        radius: face.radius
        color: Qt.tint(face.fill, face.sunk ? face.colors.sunkShadeSoft
            : face.chosen ? face.colors.chosenKeyTopLine : face.colors.keyTopLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: face.sunk ? 3 : face.main ? 0 : 1
        anchors.bottomMargin: face.sunk ? 0 : face.main ? 1 : 2
        radius: Math.max(0, face.radius - 0.5)
        color: face.fill
        Behavior on color { ColorAnimation { duration: 120 } }
    }
}
