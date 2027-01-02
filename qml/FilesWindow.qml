/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// Files in a window of its own, as Pop out leaves it: the same Files, with
// its tabs and folder as they were, under the window's own bar, which holds
// the search Files has in Search, less Back and the corner.
Rectangle {
    id: window
    required property var fileBrowser
    required property var launcherController
    // Esc with nothing left to clear; the window closes, as its close button
    // does.
    signal dismissed()
    // A duration at Plasma's animation speed: 1 ms when it is instant.
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    readonly property int contentInset: 22
    color: tone.surface
    focus: true

    SearchColors {
        id: tone
        theme: window.Kirigami.Theme
    }
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }

    // The window is named for the place it shows, last in its path: a
    // drive's name at its top, as the task switcher and Shuffle's panel show
    // it.
    readonly property string placeName: {
        const crumbs = window.fileBrowser ? window.fileBrowser.crumbs : []
        return crumbs && crumbs.length > 0 ? String(crumbs[crumbs.length - 1].label || "") : ""
    }
    Binding {
        target: window.Window.window
        when: window.Window.window !== null
        property: "title"
        value: window.placeName.length > 0 ? words.i18n("%1 · Files", window.placeName) : words.i18n("Files")
    }

    // Search narrows the folder, as it does in Search; what was typed there
    // comes along, to a window kept from before as to a new one, so the
    // field always shows what narrows the folder.
    Component.onCompleted: filter.text = window.fileBrowser ? window.fileBrowser.filter : ""
    Connections {
        target: window.fileBrowser
        ignoreUnknownSignals: true
        function onChanged() {
            if (filter.text !== window.fileBrowser.filter) filter.text = window.fileBrowser.filter
        }
        function onFolderCreated() { filter.text = "" }
        function onFilterCleared() { filter.text = "" }
    }

    // Anything typed that nothing else takes goes into search. Esc clears
    // search, and with nothing typed closes the window, as it closes Files in
    // Search; a key that writes no character never goes in.
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape) {
            if (filter.text.length > 0) filter.text = ""
            else window.dismissed()
            event.accepted = true
            return
        }
        if (!filter.activeFocus && event.text.length > 0
                && event.text.charCodeAt(0) >= 32 && event.text !== "\x7f"
                && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
            filter.forceActiveFocus()
            filter.insert(filter.cursorPosition, event.text)
            event.accepted = true
        }
    }

    // Search centred, with the actions button inside it, where Search's
    // Files has it.
    WindowBar {
        id: bar
        page: window
        tone: tone
        icon: "../assets/co.goodinput.tettegouche-files.svg"
    }
    Item {
        id: header
        objectName: "files-window-header"
        x: bar.fieldX
        width: bar.fieldWidth
        height: bar.tall

        // The folder's actions, where the eye was inside search, as in
        // Search's Files: New folder, the order, the size and Show hidden on
        // a sheet. A fine ring says hidden files are showing.
        Item {
            id: actionsButton
            objectName: "files-window-actions"
            readonly property bool showing: !!window.fileBrowser && window.fileBrowser.hidden
            // At the field's right end, as in Search; the clear button,
            // while there is text, comes before it.
            x: field.x + field.width - 4 - width
            z: 1
            anchors.verticalCenter: parent.verticalCenter
            width: 42
            height: 42
            Accessible.role: Accessible.ButtonMenu
            Accessible.name: words.i18n("Files actions")
            Accessible.onPressAction: pane.openActions(actionsButton)
            Rectangle {
                anchors.centerIn: parent
                width: 30
                height: 30
                radius: height / 2
                color: actionsPress.pressed || pane.actionsOpen ? tone.controlPressed
                    : actionsHover.hovered ? tone.control : "transparent"
                border.width: actionsButton.showing ? 1.5 : 0
                border.color: tone.focusRing
                Behavior on color { ColorAnimation { duration: window.ms(90) } }
            }
            SuiteIcon {
                anchors.centerIn: parent
                glyph: "list-filter"
                width: 18
                height: 18
            }
            HoverHandler {
                id: actionsHover
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            }
            MouseArea {
                id: actionsPress
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: pane.openActions(actionsButton)
            }
        }

        // Search's own field: the same pill, glyph, inset and words as in
        // Search, so moving between them nothing shifts.
        Rectangle {
            id: field
            objectName: "files-window-search"
            readonly property bool lit: filter.activeFocus || filter.text.length > 0
            x: (parent.width - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 36
            radius: height / 2
            color: "transparent"
            // Search's own field face: the sunk well.
            FieldWell {
                anchors.fill: parent
                colors: tone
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
                Behavior on opacity { NumberAnimation { duration: window.ms(150) } }
            }

            TextInput {
                id: filter
                objectName: "files-window-query"
                anchors.left: filterGlyph.right
                anchors.leftMargin: 12
                anchors.right: parent.right
                anchors.rightMargin: 12 + 42 + (clear.visible ? clear.width : 0)
                anchors.verticalCenter: parent.verticalCenter
                color: tone.primaryText
                selectionColor: tone.selection
                selectedTextColor: tone.selectedText
                font.pixelSize: Letters.size(15)
                font.weight: Font.Medium
                clip: true
                inputMethodHints: Qt.ImhNoPredictiveText
                Accessible.name: words.i18n("Find a file")
                onTextChanged: if (window.fileBrowser) window.fileBrowser.filter = text
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: filter.text.length === 0
                    textFormat: Text.PlainText
                    text: words.i18n("Find a file")
                    color: tone.placeholderText
                    font.pixelSize: Letters.size(15)
                    font.weight: Font.Medium
                }
            }
            Item {
                id: clear
                anchors.right: parent.right
                anchors.rightMargin: 4 + 42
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
                    color: clearHover.hovered ? tone.controlHover : "transparent"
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
    }

    FilesPane {
        id: pane
        objectName: "files-window-pane"
        browser: window.fileBrowser
        // A smaller window has the tiles of a card, and a narrow one starts
        // with the places folded.
        card: window.width < 900
        narrow: window.width < 560
        // Fold is its glyph, named under a resting pointer.
        foldWorded: false
        carryArea: window
        x: window.contentInset
        y: header.y + header.height + 12
        width: window.width - 2 * window.contentInset
        height: Math.max(0, window.height - y - window.contentInset)
        onCarryOut: paths => window.launcherController.carryOut(paths, Qt.rect(0, 0, window.width, window.height), window.fileBrowser)
    }
}
