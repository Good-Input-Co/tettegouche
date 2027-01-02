/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n

// Search's own field in the bar of a mode's window: the sunk well with the
// eye, what is typed, and Clear once anything is.
Rectangle {
    id: field
    required property SearchColors tone
    property string placeholder: ""
    property alias text: filter.text
    readonly property alias input: filter
    signal accepted()
    readonly property bool lit: filter.activeFocus || filter.text.length > 0
    function insert(words) {
        filter.forceActiveFocus()
        filter.insert(filter.cursorPosition, words)
    }
    height: 36
    radius: height / 2
    color: "transparent"
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }
    FieldWell {
        anchors.fill: parent
        colors: field.tone
        radius: field.radius
        lit: field.lit
    }
    SuiteIcon {
        id: filterGlyph
        glyph: "search"
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        opacity: field.lit ? 0.9 : 0.55
    }
    TextInput {
        id: filter
        objectName: field.objectName + "-query"
        anchors.left: filterGlyph.right
        anchors.leftMargin: 12
        anchors.right: clear.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        color: field.tone.primaryText
        selectionColor: field.tone.selection
        selectedTextColor: field.tone.selectedText
        font.pixelSize: Letters.size(15)
        font.weight: Font.Medium
        clip: true
        inputMethodHints: Qt.ImhNoPredictiveText
        Accessible.name: field.placeholder
        Keys.onReturnPressed: field.accepted()
        Keys.onEnterPressed: field.accepted()
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: filter.text.length === 0
            textFormat: Text.PlainText
            text: field.placeholder
            color: field.tone.placeholderText
            font.pixelSize: Letters.size(15)
            font.weight: Font.Medium
        }
    }
    Item {
        id: clear
        objectName: field.objectName + "-clear"
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 40
        visible: filter.text.length > 0
        Accessible.role: Accessible.Button
        Accessible.name: words.i18n("Clear search")
        Rectangle {
            anchors.centerIn: parent
            width: 30
            height: 30
            radius: 15
            color: clearHover.hovered ? field.tone.controlHover : "transparent"
        }
        SuiteIcon {
            anchors.centerIn: parent
            glyph: "shuffle-close"
            width: 18
            height: 18
        }
        HoverHandler {
            id: clearHover
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        }
        TapHandler {
            onTapped: {
                filter.text = ""
                filter.forceActiveFocus()
            }
        }
    }
}
