/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// A face drawn the Itasca 2.0 way: one flat shade and two hairlines on the
// object itself, light fixed from above. A raised key is something to press:
// lit along its top edge, darker along its bottom. A sunk well takes input,
// such as a level's track: the other way round. The main button is Ghost
// White with only its bottom line. No gradient, glow or shadow.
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

    readonly property color baseFill: kind === "sunk" ? colors.sunkFill
        : kind === "main" ? colors.mainFill
        : chosen ? colors.chosenKeyFill : colors.keyFill
    readonly property color wash: kind === "main" ? colors.mainWash : colors.hoverWash
    readonly property color fill: pressed ? Qt.tint(baseFill, Qt.rgba(wash.r, wash.g, wash.b, wash.a * 1.7))
        : hovered ? Qt.tint(baseFill, wash) : baseFill
    readonly property color topLine: kind === "sunk" ? colors.sunkTopLine
        : kind === "main" ? "transparent"
        : chosen ? colors.chosenKeyTopLine : colors.keyTopLine
    readonly property color bottomLine: kind === "sunk" ? colors.sunkBottomLine
        : kind === "main" ? colors.mainBottomLine : colors.keyBottomLine

    // The bottom line shows below the face, the top line above it: each is
    // the face's own shape, one pixel out of step.
    Rectangle {
        anchors.fill: parent
        radius: face.radius
        color: Qt.tint(face.fill, face.bottomLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: 1
        radius: face.radius
        color: Qt.tint(face.fill, face.topLine)
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 1
        anchors.bottomMargin: 1
        radius: Math.max(0, face.radius - 0.5)
        color: face.fill
        Behavior on color { ColorAnimation { duration: 120 } }
    }
}
