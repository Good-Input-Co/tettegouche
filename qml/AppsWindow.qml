/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// Apps in a window of its own, as Pop out leaves it: the same tiles and
// folders as in Search, under Search's field, less the row of modes, whose
// work the window's own title bar does. Starting an application leaves the
// window open, as a window stays; Search closes when you choose.
Rectangle {
    id: window
    objectName: "apps-window"
    required property var applicationCatalog
    required property var launcherController
    // Esc with nothing left to clear; the window closes, as its title bar's
    // close does.
    signal dismissed()
    // A duration at Plasma's animation speed: 1 ms when it is instant.
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    readonly property int contentInset: 22
    color: tone.surface
    focus: true

    // What the tiles ask of the Search they were drawn for, answered for a
    // window: always open, never leaving, nothing being chosen or renamed.
    readonly property real drawerProgress: 1
    readonly property real drawerLeaving: 1
    readonly property bool filesMode: false
    readonly property bool applicationLaunchPending: false
    readonly property bool choosingFolder: false
    readonly property var folderPicks: []
    readonly property string renamingFolder: ""
    property bool guestDragged: false
    readonly property color primaryText: tone.primaryText
    readonly property color secondaryText: tone.secondaryText
    readonly property color surfaceOutline: tone.outline
    readonly property color controlColor: tone.control
    readonly property int paperRadius: 10

    SearchColors {
        id: tone
        theme: window.Kirigami.Theme
    }
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }

    // The window narrows the shared list while it is in front, as Search's
    // Apps does while open.
    // Search hands over what was typed in it when Apps pops out.
    function narrow() { if (window.applicationCatalog) window.applicationCatalog.filterText = filter.text }
    readonly property bool inFront: !!window.Window.window && window.Window.window.active
    onInFrontChanged: if (inFront) narrow()
    readonly property bool shown: !!window.Window.window && window.Window.window.visible
    onShownChanged: if (shown) filter.text = window.applicationCatalog ? window.applicationCatalog.filterText : ""
    Component.onCompleted: filter.text = window.applicationCatalog ? window.applicationCatalog.filterText : ""
    Connections {
        target: window.applicationCatalog
        function onFilterTextChanged() {
            if (window.inFront && window.applicationCatalog.filterText !== filter.text) window.narrow()
        }
    }

    // A tap opens a folder in place, one at a time, or starts the
    // application, the window staying open.
    property string openFolder: ""
    function runCatalogApplication(row, name) {
        const catalog = window.applicationCatalog
        if (catalog.isFolder(row)) {
            const folder = catalog.folderId(row)
            const opening = !catalog.isOpen(row)
            if (window.openFolder && window.openFolder !== folder) catalog.setFolderOpen(window.openFolder, false)
            catalog.setFolderOpen(folder, opening)
            window.openFolder = opening ? folder : ""
            return true
        }
        return catalog.launch(row)
    }
    function carryApplication(row) {
        window.launcherController.carryApplication(row, Qt.rect(0, 0, window.width, window.height))
    }
    function carryFolder(row) {
        window.launcherController.carryFolder(row, Qt.rect(0, 0, window.width, window.height))
    }
    // An application's and a folder's sheets live in Search; in the window
    // a hold or right click does nothing yet.
    function showApplicationSheet(row, tile, point) {}
    function showFolderSheet(row, tile, point) {}

    // Anything typed that nothing else takes goes into search. Esc clears
    // search, and with nothing typed closes the window.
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

    // Search's own field, the width of the window.
    Rectangle {
        id: field
        objectName: "apps-window-search"
        readonly property bool lit: filter.activeFocus || filter.text.length > 0
        x: window.contentInset
        y: 14
        width: window.width - 2 * window.contentInset
        height: 44
        radius: height / 2
        color: "transparent"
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
        }
        TextInput {
            id: filter
            objectName: "apps-window-query"
            anchors.left: filterGlyph.right
            anchors.leftMargin: 12
            anchors.right: clear.left
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            color: tone.primaryText
            selectionColor: tone.selection
            selectedTextColor: tone.selectedText
            font.pixelSize: 17
            font.weight: Font.Medium
            clip: true
            inputMethodHints: Qt.ImhNoPredictiveText
            Accessible.name: words.i18n("Find an app")
            onTextChanged: window.narrow()
            Keys.onReturnPressed: {
                if (window.applicationCatalog.rowCount() > 0) window.runCatalogApplication(0, "")
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: filter.text.length === 0
                text: words.i18n("Find an app")
                color: tone.placeholderText
                font.pixelSize: 17
                font.weight: Font.Medium
            }
        }
        Item {
            id: clear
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

    // The parts of Search's sheet the tiles line up with.
    Item { id: gap; readonly property real sectionGap: 16 }
    Item { id: noChoosing; visible: false; height: 0 }
    SheetMenu {
        id: noApplicationSheet
        property int row: -1
        property string applicationId: ""
    }
    SheetMenu {
        id: noFolderSheet
        property string folder: ""
    }

    Item {
        id: body
        x: window.contentInset
        width: window.width - 2 * window.contentInset
        height: window.height
        AppsGrid {
            id: grid
            launcher: window
            tone: tone
            words: words
            applicationSheet: noApplicationSheet
            folderSheet: noFolderSheet
            drawerHandle: gap
            searchField: field
            sheet: window
            choosingRow: noChoosing
        }
    }
}
