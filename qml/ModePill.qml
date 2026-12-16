/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.kirigami as Kirigami

// The suite's pill inside Search's modes, a raised key: 30 high in a 42
// touch in the header, 44 below; the light one, Ghost White, for the main
// action.
Item {
    id: pill
    // A duration at Plasma's animation speed: 1 ms when it is instant.
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    property string label
    property string glyph: ""
    property bool tall: false
    property bool light: false
    property bool dimmed: false
    SearchColors {
        id: tone
        theme: pill.Kirigami.Theme
    }
    property color primaryText: tone.primaryText
    property color surfaceColor: tone.surface
    property color controlColor: tone.control
    signal activated()
    width: pillRow.implicitWidth + (tall ? 36 : 28)
    height: tall ? 44 : 42
    opacity: dimmed ? 0.45 : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: pill.activated()
    Keys.onReturnPressed: pill.activated()
    Keys.onEnterPressed: pill.activated()
    Keys.onSpacePressed: pill.activated()
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: pill.tall ? 44 : 30
        radius: height / 2
        scale: pillTap.pressed ? 1.04 : 1
        Behavior on scale { NumberAnimation { duration: pill.ms(120); easing.type: Easing.OutCubic } }
        color: "transparent"
        // Itasca 2.0: a raised key, or for the main action Ghost White with
        // only its bottom line. Hover and press step the face, never add a
        // shadow.
        FlatKey {
            anchors.fill: parent
            radius: parent.radius
            fill: pill.light
                ? (pillTap.pressed ? Qt.tint(tone.mainFill, Qt.rgba(tone.mainText.r, tone.mainText.g, tone.mainText.b, 0.16))
                    : pillHover.hovered ? Qt.tint(tone.mainFill, Qt.rgba(tone.mainText.r, tone.mainText.g, tone.mainText.b, 0.08)) : tone.mainFill)
                : (pillTap.pressed ? tone.modeKeyFill
                    : pillHover.hovered ? Qt.tint(tone.keyFill, tone.modeHover) : tone.keyFill)
            topLine: pill.light ? Qt.rgba(1, 1, 1, 0) : tone.keyTopLine
            bottomLine: pill.light ? tone.mainBottomLine : tone.keyBottomLine
            underLine: pill.light ? "transparent" : Qt.rgba(0, 0, 0, 0.35)
            baseWidth: pill.light ? 1 : 2
        }
        Row {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6
            SuiteIcon {
                visible: pill.glyph !== ""
                glyph: pill.glyph === "" ? "circle" : pill.glyph
                width: 14
                height: 14
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: pill.label
                color: pill.light ? tone.mainText : pill.primaryText
                font.pixelSize: pill.tall ? 15 : 14
                font.weight: pill.light ? Font.Bold : Font.DemiBold
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: height / 2
        color: "transparent"
        border.width: 1.5
        border.color: tone.focusRing
        visible: pill.activeFocus
    }
    HoverHandler {
        id: pillHover
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        id: pillTap
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: pill.activated()
    }
}
