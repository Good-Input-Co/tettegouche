/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// People in a window of its own, as Pop out leaves it: Search's field and
// everyone under it, or those the words typed find; a person's page opens in
// the window, and Back or Esc returns to the list. Texting, calling or
// writing hands on to that application and the window stays.
Rectangle {
    id: window
    objectName: "people-window"
    required property var peopleClient
    required property var launcherController
    signal dismissed()
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    readonly property int contentInset: 22
    color: tone.surface
    focus: true

    // What the pane asks of the Search it was drawn for, answered for a window.
    readonly property bool peopleShown: true
    readonly property bool applicationLaunchPending: false
    readonly property bool guestDragged: false
    readonly property var query: field.input
    readonly property color primaryText: tone.primaryText
    readonly property color secondaryText: tone.secondaryText
    readonly property color surfaceColor: tone.surface
    readonly property int paperRadius: 10

    SearchColors {
        id: tone
        theme: window.Kirigami.Theme
    }
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }

    function find() { if (window.peopleClient) window.peopleClient.find(field.text) }
    readonly property bool shown: !!window.Window.window && window.Window.window.visible
    onShownChanged: if (shown) { field.text = window.launcherController.typedForWindow; find() }
    Component.onCompleted: { field.text = window.launcherController.typedForWindow; find() }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape) {
            if (pane.back()) {}
            else if (field.text.length > 0) field.text = ""
            else window.dismissed()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
            pane.move(event.key === Qt.Key_Down ? 1 : -1)
            event.accepted = true
            return
        }
        if (!pane.personOpen && !field.input.activeFocus && event.text.length > 0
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
        icon: "../assets/co.goodinput.tettegouche-people.svg"
    }
    Item {
        x: window.contentInset
        width: window.width - 2 * window.contentInset
        height: window.height - window.contentInset

        WindowField {
            id: field
            objectName: "people-window-search"
            tone: tone
            placeholder: words.i18n("Find a person")
            x: bar.fieldX - window.contentInset
            y: 4
            width: bar.fieldWidth
            onTextChanged: window.find()
            onAccepted: pane.submit()
        }

        PeoplePane {
            id: pane
            launcher: window
            tone: tone
            words: words
            searchField: field
        }
    }
}
