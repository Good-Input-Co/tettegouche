/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n
import QtQuick.Controls as QQC2
import QtQuick.Window
import org.kde.kirigami as Kirigami

pragma ComponentBehavior: Bound

Rectangle {
    id: searchField
    objectName: "search-field"
    // The launcher whose state this draws, and the parts of its sheet it
    // lines up with.
    required property Item launcher
    required property SearchColors tone
    required property KI18nContext words
    required property Item applicationGrid
    required property Loader filesLoader
    required property Item firstRow
    required property ListView resultList
    readonly property alias query: query
    readonly property alias trailingAction: trailingAction

    // Nothing typed and nothing found: the first screen.
    readonly property bool idle:
        query.text.length === 0
        && resultList.count === 0
        && !launcher.searchResults.querying
        && !launcher.applicationLaunchPending
    // Lit while it holds the keys or what was typed.
    // Opened to type, the ring is up from the first frame, before the window
    // is given the keys.
    readonly property bool lit: query.activeFocus || query.text.length > 0 || launcher.typingAwaitsWindow
        || voiceHold.busy
    readonly property VoiceHold voiceHold: launcher.voiceHold
    // The voice as the strands show it, evened out.
    readonly property alias voiceCalm: water.calm
    // The microphone waits at the field's end while nothing is typed on the
    // first screen, and stays while it listens.
    readonly property bool talks: voiceHold.offered && query.text.length === 0 && launcher.destination === ""
    // One field, in one place, on every screen: under the modes,
    // on the same edges as they are, 44 tall. Only what is under
    // it changes. In a room
    // taller than it needs, with nothing under it, it rests in
    // the middle, and rises as a drawer or a mode opens. The
    // Helpers' row sits under it, so it stays at the top for them.
    // Floating, the sheet fits the field, so it keeps to the top: centring
    // it in a sheet still growing into a drawer dipped it on the way.
    readonly property real restY: launcher.launcherController.guestMode
        && idle && !firstRow.fits && !launcher.helpersShown && !launcher.peopleShown
        ? Math.max(0, Math.round((parent.height - height) / 2)) : 0
    x: 0
    // Whichever of a drawer and a mode is further open holds it up, so
    // passing from one to the other (Files to Notes) never dips it.
    y: Math.round(restY * (1 - Math.max(launcher.drawerProgress, launcher.modeProgress)))
    Behavior on y {
        enabled: (launcher.drawerProgress <= 0 || launcher.drawerProgress >= 1)
            && (launcher.modeProgress <= 0 || launcher.modeProgress >= 1)
        // In step with the sheet as it grows or shrinks about its centre, so
        // the field travels on screen in one even motion.
        NumberAnimation { duration: launcher.ms(220); easing.type: Easing.OutCubic }
    }
    // As the sheet grows or shrinks the field spans what shows of it, so its
    // ends stay in view; only the field moves with the sheet's edge.
    width: Math.min(parent.width, launcher.sheetInnerWidth)
    height: launcher.fieldHeight
    radius: height / 2
    // The face below draws it.
    color: "transparent"
    opacity: (launcher.applicationLaunchPending ? 0 : 1)
        * Math.max(0, 1 - launcher.modeProgress * 2)
        * launcher.openingControls
    enabled: !launcher.applicationLaunchPending && (!launcher.modeOpen || launcher.keysHandOver)

    // A sunk well (Itasca 2.0): somewhere to put something. One shade a step
    // below the sheet, dark along its top edge and catching the light along
    // its bottom. It stays the same well while it holds the keys; the glyph
    // and the words brighten instead.
    FieldWell {
        id: fieldFace
        objectName: "search-field-face"
        anchors.fill: parent
        colors: tone
        radius: searchField.radius
        lit: searchField.lit
        // No shadow, and nothing drawn as Search opens.
    }

    Behavior on opacity {
        // Notes' own field takes this one's place; the mode's
        // motion carries the fade.
        enabled: launcher.modeProgress <= 0 || launcher.modeProgress >= 1
        NumberAnimation { duration: launcher.ms(140); easing.type: Easing.OutCubic }
    }

    SuiteIcon {
        id: searchGlyph
        glyph: "search"
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        // As quiet as a mode not chosen until the pointer comes, and full
        // while it is lit.
        opacity: (searchField.lit ? 1 : fieldFace.hovered ? 0.9 : 0.62) * launcher.openingIcon
        Behavior on opacity { NumberAnimation { duration: launcher.ms(180) } }
    }

    // Clears what was typed; with nothing typed, a hint of what
    // Enter does takes its place.
    Item {
        id: trailingAction
        objectName: "search-clear"
        Accessible.role: Accessible.Button
        Accessible.name: words.i18n("Clear search")
        Accessible.onPressAction: { launcher.searchEngaged = true; query.text = ""; query.forceActiveFocus() }
        QQC2.ToolTip.visible: clearHover.hovered && visible
        QQC2.ToolTip.text: words.i18n("Clear search")
        QQC2.ToolTip.delay: 600
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 40
        visible: query.text.length > 0
        // A faint wash under the pointer and a small squeeze when pressed,
        // as on a mode.
        Rectangle {
            anchors.centerIn: parent
            width: 30
            height: 30
            radius: 15
            scale: clearTap.pressed ? 0.96 : 1
            color: clearTap.pressed ? tone.modePressed : clearHover.hovered ? tone.modeHover : "transparent"
            Behavior on color { ColorAnimation { duration: launcher.ms(120) } }
            Behavior on scale { NumberAnimation { duration: launcher.ms(140); easing.type: Easing.OutCubic } }
        }
        SuiteIcon {
            anchors.centerIn: parent
            glyph: "shuffle-close"
            width: 18
            height: 18
            opacity: clearHover.hovered || clearTap.pressed ? 0.9 : 0.62
            Behavior on opacity { NumberAnimation { duration: launcher.ms(180) } }
        }
        HoverHandler {
            id: clearHover
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        }
        TapHandler {
            id: clearTap
            onTapped: {
                launcher.searchEngaged = true
                query.text = ""
                query.forceActiveFocus()
                launcher.launcherController.showInputMethod()
            }
        }
    }

    // The words as they are heard, the newest still settling; or, with none,
    // what the field has to say.
    Item {
        id: heard
        objectName: "voice-words"
        anchors.left: query.left
        anchors.right: soundSettings.visible ? soundSettings.left : searchField.voiceHold.busy ? water.left : query.right
        anchors.rightMargin: 12
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        clip: true
        visible: searchField.voiceHold.shows
        readonly property string said: searchField.voiceHold.busy
            ? launcher.voice.words : ""
        readonly property int newest: said.lastIndexOf(" ") + 1
        Row {
            // Past the field's room, the newest words stay in view.
            x: Math.min(0, heard.width - width)
            anchors.verticalCenter: parent.verticalCenter
            Text {
                objectName: "voice-line"
                textFormat: Text.PlainText
                text: heard.said !== "" ? heard.said.slice(0, heard.newest) : searchField.voiceHold.line
                color: heard.said !== "" ? launcher.primaryText : tone.modeText
                font: query.font
            }
            Text {
                objectName: "voice-newest"
                textFormat: Text.PlainText
                text: heard.said.slice(heard.newest)
                color: searchField.voiceHold.finishing ? launcher.primaryText : tone.modeText
                font: query.font
                Behavior on color { ColorAnimation { duration: launcher.ms(120) } }
            }
        }
    }

    VoiceWater {
        id: water
        objectName: "voice-water"
        anchors.right: talkKey.left
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        level: searchField.voiceHold.listening ? launcher.voice.level : 0
        flowing: searchField.voiceHold.listening && launcher.voice.hearing
        drifts: !launcher.reducedMotion
        ink: tone.text
        Behavior on opacity { NumberAnimation { duration: launcher.ms(300); easing.type: Easing.OutCubic } }
    }

    // A tap listens until what is said has ended, or until one more tap.
    Item {
        id: talkKey
        objectName: "voice-key"
        readonly property bool held: searchField.voiceHold.listening
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 40
        visible: (searchField.talks || searchField.voiceHold.busy) && !soundSettings.visible
        Accessible.role: Accessible.Button
        Accessible.name: talkKey.held ? words.i18n("Stop listening") : words.i18n("Talk")
        Accessible.onPressAction: { searchField.voiceHold.keyPressed(); searchField.voiceHold.keyReleased() }
        Accessible.description: words.i18n("Hold Space to talk")
        QQC2.ToolTip.visible: talkHover.hovered && visible && !searchField.voiceHold.busy
        QQC2.ToolTip.text: words.i18n("Tap and talk, or hold Space")
        QQC2.ToolTip.delay: 600
        Rectangle {
            anchors.centerIn: parent
            width: 30
            height: 30
            radius: 15
            color: talkKey.held ? tone.mainFill : talkHover.hovered ? tone.modeHover : "transparent"
            Behavior on color { ColorAnimation { duration: launcher.ms(120) } }
        }
        SuiteIcon {
            anchors.centerIn: parent
            glyph: "mic"
            width: 18
            height: 18
            visible: !talkKey.held
            opacity: searchField.voiceHold.finishing ? 0 : (talkHover.hovered ? 0.9 : 0.62) * launcher.openingIcon
            Behavior on opacity { NumberAnimation { duration: launcher.ms(180) } }
        }
        // On the lit key the glyph is the ground's: dark on Ghost White, and
        // Ghost White where a light scheme's key is dark.
        Image {
            anchors.centerIn: parent
            width: 18
            height: 18
            sourceSize: Qt.size(Math.ceil(18 * Screen.devicePixelRatio), Math.ceil(18 * Screen.devicePixelRatio))
            source: Qt.resolvedUrl("../assets/icons/lucide/" + (tone.dark ? "mic-ink" : "mic") + ".svg")
            visible: talkKey.held
        }
        HoverHandler {
            id: talkHover
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        }
        MouseArea {
            anchors.fill: parent
            enabled: searchField.talks || searchField.voiceHold.listening
            preventStealing: true
            onPressed: searchField.voiceHold.keyPressed()
            onReleased: searchField.voiceHold.keyReleased()
        }
    }
    // No microphone to hear with: the way to where one is chosen.
    ModePill {
        id: soundSettings
        objectName: "voice-sound-settings"
        label: words.i18n("Sound settings")
        anchors.right: parent.right
        anchors.rightMargin: 7
        anchors.verticalCenter: parent.verticalCenter
        visible: searchField.voiceHold.noMicrophone && !!launcher.quickSwitches
        onActivated: if (launcher.quickSwitches.openPage("sound")) launcher.launcherController.finishLaunch()
    }

    TextInput {
        id: query
        objectName: "search-query"
        anchors.left: searchGlyph.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        // Clear, and an open drawer's eye, sit at its end.
        anchors.rightMargin: 20 + (trailingAction.visible || talkKey.visible ? 36 : 0) + 42 * launcher.drawerProgress
        opacity: searchField.voiceHold.shows ? 0 : 1
        anchors.verticalCenter: parent.verticalCenter
        color: launcher.primaryText
        selectionColor: tone.selection
        selectedTextColor: tone.selectedText
        font.pixelSize: Letters.size(17)
        font.weight: Font.Medium
        clip: true
        inputMethodHints: Qt.ImhNoPredictiveText
        Accessible.name: launcher.drawerOpen || launcher.peopleShown || launcher.helpersShown || launcher.askShown
            ? placeholder.text : words.i18n("Search")

        onTextChanged: {
            launcher.selectedChildKey = ""
            launcher.childLaunchFailed = false
            if (text.length > 0) {
                launcher.searchEngaged = true
            }
            launcher.pendingLaunch = false
            launcher.applicationCatalog.filterText = launcher.drawerOpen && !launcher.filesMode
                ? text : ""
            if (launcher.fileBrowser && launcher.drawerOpen && launcher.filesMode) launcher.fileBrowser.filter = text
            launcher.searchResults.queryString = launcher.drawerOpen
                ? "" : text
            resultList.currentIndex = resultList.count > 0 ? 0 : -1
            resultList.settleAtBeginning()
            applicationGrid.reset()
            if (text.length > 0) launcher.sayChoice(true)
        }

        onActiveFocusChanged: {
            if (activeFocus) {
                launcher.searchEngaged = true
            } else {
                launcher.keysHandOver = false
            }
        }

        Keys.onReleased: event => { if (searchField.voiceHold.released(event)) event.accepted = true }
        Keys.onPressed: event => {
            if (searchField.voiceHold.pressed(event)) {
                event.accepted = true
                return
            }
            if (launcher.quickActionKey(event)) {
                event.accepted = true
                return
            }
            if (launcher.drawerOpen && !launcher.filesMode && event.key === Qt.Key_Down
                    && applicationGrid.choices.length > 0) {
                applicationGrid.step(0, 1)
                event.accepted = true
            } else if (launcher.drawerOpen && !launcher.filesMode && event.key === Qt.Key_Up
                       && applicationGrid.choices.length > 0) {
                applicationGrid.step(0, -1)
                event.accepted = true
            } else if (launcher.drawerOpen && launcher.filesMode && event.key === Qt.Key_Down
                       && filesLoader.item) {
                // From the filter into the files: the keys move there.
                filesLoader.item.focusFiles()
                event.accepted = true
            } else if (launcher.peopleShown && (event.key === Qt.Key_Down || event.key === Qt.Key_Up)) {
                launcher.movePerson(event.key === Qt.Key_Down ? 1 : -1)
                event.accepted = true
            } else if (event.key === Qt.Key_Down
                       && resultList.count > 0) {
                launcher.moveResultSelection(1)
                event.accepted = true
            } else if (event.key === Qt.Key_Up
                       && resultList.count > 0) {
                launcher.moveResultSelection(-1)
                event.accepted = true
            } else if (event.key === Qt.Key_Right && !launcher.drawerOpen && !launcher.arrowModified(event)
                       && resultList.count > 0 && query.selectedText.length === 0
                       && query.cursorPosition === query.text.length
                       && launcher.enterResultChildren()) {
                event.accepted = true
            } else if (event.key === Qt.Key_Left && !launcher.drawerOpen && !launcher.arrowModified(event)
                       && launcher.leaveResultChildren()) {
                event.accepted = true
            } else if (event.key === Qt.Key_Return
                       || event.key === Qt.Key_Enter) {
                launcher.submit()
                event.accepted = true
            }
        }

        Text {
            id: placeholder
            objectName: "just-type-placeholder"
            anchors.fill: parent
            verticalAlignment: Text.AlignVCenter
            visible: query.text.length === 0 && !searchField.voiceHold.shows
            textFormat: Text.PlainText
            text: launcher.drawerOpen
                ? (launcher.filesMode ? words.i18n("Find a file") : words.i18n("Find an app"))
                : launcher.askShown ? words.i18n("Find a Helper or Ask a question")
                : launcher.helpersShown ? words.i18n("Look over the computer, free up space…")
                : launcher.peopleShown ? words.i18n("Find a person")
                : words.i18n("Just type")
            // As large as what is typed, so typing changes nothing but
            // the words.
            color: tone.modeText
            font.pixelSize: Letters.size(17)
            font.weight: Font.Medium
            opacity: launcher.openingText
            transform: Translate { y: (1 - launcher.openingText) * 3 }

            // A single soft light pass, clipped to copies of the
            // glyphs rather than a rectangle crossing the field.
            Repeater {
                model: 7
                delegate: Item {
                    required property int index
                    x: launcher.openingShine * (placeholder.implicitWidth + 35)
                        - 35 + index * 5
                    width: 5
                    height: placeholder.height
                    clip: true
                    visible: launcher.openingShine > 0 && launcher.openingShine < 1
                    opacity: [0.08, 0.18, 0.34, 0.5, 0.34, 0.18, 0.08][index]
                    Text {
                        x: -parent.x
                        height: parent.height
                        verticalAlignment: Text.AlignVCenter
                        textFormat: Text.PlainText
                        text: placeholder.text
                        font: placeholder.font
                        color: tone.shine
                    }
                }
            }
        }
    }

    TapHandler {
        enabled: !launcher.guestDragged
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: {
            launcher.searchEngaged = true
            query.forceActiveFocus()
            launcher.launcherController.showInputMethod()
        }
    }
}
