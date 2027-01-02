/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n
import org.kde.kirigami as Kirigami

pragma ComponentBehavior: Bound

// Ask in a window of its own, as Pop out leaves it: Search's field, the
// Helpers' tiles under it while nothing is typed, and once something is,
// Ask's answer over the Helpers that match it, one row each. A Helper opens
// on its own and the window stays, as a window does; its close button closes it.
Rectangle {
    id: window
    objectName: "ask-window"
    required property var searchResults
    required property var askClient
    required property var launcherController
    signal dismissed()
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    readonly property int contentInset: 22
    color: tone.surface
    focus: true

    // What the tiles ask of the Search they were drawn for, answered for a
    // window: the Helpers always shown, nothing leaving.
    readonly property var helpers: (window.searchResults && window.searchResults.helpers || [])
        .filter(helper => helper.id !== "quickActions")
    readonly property bool helpersShown: true
    readonly property bool drawerOpen: false
    readonly property bool modeOpen: false
    readonly property bool applicationLaunchPending: false
    readonly property bool guestDragged: false
    readonly property var query: field.input
    readonly property color primaryText: tone.primaryText
    readonly property color secondaryText: tone.secondaryText
    readonly property int paperRadius: 10
    function openHelper(id) { return window.searchResults.openHelper(id) }

    readonly property bool askOffered: !!window.askClient && window.askClient.available
    readonly property string typed: field.text.trim()
    // Typed, the Helpers Ask names for it first, then those whose name or
    // line has the words.
    readonly property var matches: {
        if (window.typed.length === 0) return []
        const needle = window.typed.toLowerCase()
        const named = window.askOffered ? window.askClient.helpers : []
        const first = window.helpers.filter(h => named.indexOf(h.id) >= 0)
        const rest = window.helpers.filter(h => named.indexOf(h.id) < 0
            && ((h.title || "").toLowerCase().indexOf(needle) >= 0
                || (h.sub || "").toLowerCase().indexOf(needle) >= 0))
        return first.concat(rest)
    }
    onTypedChanged: if (window.askOffered) window.askClient.type(field.text)

    SearchColors {
        id: tone
        theme: window.Kirigami.Theme
    }
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }

    readonly property bool shown: !!window.Window.window && window.Window.window.visible
    onShownChanged: if (shown) field.text = window.launcherController.typedForWindow
    Component.onCompleted: field.text = window.launcherController.typedForWindow

    // Enter opens the Helper chosen, or the first; with none, the question
    // goes to Ask.
    function submit() {
        if (window.typed.length === 0) {
            if (tiles.editing) tiles.stopEditing()
        } else if (window.matches.length > 0) {
            window.openHelper(window.matches[Math.max(0, list.currentIndex)].id)
        } else if (window.askOffered && window.typed.length > 0) {
            if (window.askClient.state === "codexOnly") window.askClient.askCodex()
            else window.askClient.askNow()
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape) {
            if (field.text.length > 0) field.text = ""
            else if (tiles.stepBack()) { /* An edit ends, or the rest fold away. */ }
            else window.dismissed()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
            if (list.count > 0) {
                list.currentIndex = Math.max(0, Math.min(list.count - 1,
                    list.currentIndex + (event.key === Qt.Key_Down ? 1 : -1)))
                event.accepted = true
            }
            return
        }
        if (!field.input.activeFocus && event.text.length > 0
                && event.text.charCodeAt(0) >= 32 && event.text !== "\x7f"
                && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
            field.insert(event.text)
            event.accepted = true
        }
    }

    WindowBar {
        id: bar
        page: window
        tone: tone
        icon: "../assets/co.goodinput.tettegouche-ask.svg"
    }
    Item {
        id: body
        x: window.contentInset
        width: window.width - 2 * window.contentInset
        height: window.height

        WindowField {
            id: field
            objectName: "ask-window-search"
            tone: tone
            placeholder: window.askOffered ? words.i18n("Find a Helper or Ask a question")
                : words.i18n("Look over the computer, free up space…")
            x: bar.fieldX - window.contentInset
            y: 4
            width: bar.fieldWidth
            onAccepted: window.submit()
        }

        HelpersRow {
            id: tiles
            launcher: window
            tone: tone
            words: words
            searchField: field
            // A row as Search's sheet holds it, centred in a wider
            // window: 840 less the inset at each side.
            maxRowWidth: 840 - 2 * window.contentInset
            roomHeight: window.height - (field.y + field.height + tiles.gap) - window.contentInset
        }

        // Typed: Ask's answer, then the Helpers that match.
        Flickable {
            id: typedArea
            objectName: "ask-window-results"
            y: field.y + field.height + 16
            width: parent.width
            height: parent.height - y
            visible: window.typed.length > 0
            clip: true
            contentHeight: typedColumn.height + window.contentInset
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: typedColumn
                width: parent.width
                spacing: 8
                AskAnswer {
                    width: parent.width
                    askClient: window.askClient
                    tone: tone
                    words: words
                    visible: window.askOffered && shown
                    onInstallEngine: window.searchResults.openHelper("install", "llama.cpp")
                    onAskCodex: window.askClient.askCodex()
                }
                Text {
                    objectName: "ask-window-none"
                    x: 12
                    visible: window.matches.length === 0 && !window.askOffered
                    textFormat: Text.PlainText
                    text: words.i18n("No Helper by that name")
                    color: window.secondaryText
                    font.pixelSize: Letters.size(13)
                }
                ListView {
                    id: list
                    objectName: "ask-window-list"
                    width: parent.width
                    height: contentHeight
                    interactive: false
                    spacing: 4
                    model: window.matches
                    currentIndex: count > 0 ? 0 : -1
                    delegate: Item {
                        id: row
                        required property var modelData
                        required property int index
                        objectName: "ask-window-helper-" + row.modelData.id
                        width: list.width
                        height: Letters.room(48)
                        Accessible.role: Accessible.Button
                        Accessible.name: row.modelData.title
                        Accessible.onPressAction: window.openHelper(row.modelData.id)
                        Rectangle {
                            anchors.fill: parent
                            radius: window.paperRadius
                            color: rowTap.pressed ? tone.tilePressed
                                : list.currentIndex === row.index ? tone.current
                                : rowHover.hovered ? tone.hover : "transparent"
                        }
                        SuiteIcon {
                            x: 16
                            anchors.verticalCenter: parent.verticalCenter
                            width: 20
                            height: 20
                            glyph: tiles.glyphFor(row.modelData.id)
                        }
                        Text {
                            id: rowTitle
                            x: 52
                            width: Math.min(implicitWidth, parent.width - x - 12)
                            anchors.verticalCenter: parent.verticalCenter
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: row.modelData.title
                            color: window.primaryText
                            font.pixelSize: Letters.size(15)
                        }
                        Text {
                            anchors.left: rowTitle.right
                            anchors.leftMargin: 10
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.baseline: rowTitle.baseline
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: row.modelData.sub || ""
                            color: window.secondaryText
                            font.pixelSize: Letters.size(13)
                        }
                        HoverHandler {
                            id: rowHover
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            id: rowTap
                            onTapped: window.openHelper(row.modelData.id)
                        }
                    }
                }
            }
        }
    }
}
