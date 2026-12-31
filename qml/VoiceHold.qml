/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n

// Talking to Search (docs/VOICE.md): the field's own microphone, or the panel's
// under it, starts it, and it ends by itself once what is said has ended. Or
// Space is held with nothing typed, for as long as it is held. What was said is
// then in the field as if typed there. "Open" and an application's name opens
// it, or brings it forward where it is open; anything else waits for Enter or a
// tap. Esc, or Search closing or losing the keys, forgets it.
Item {
    id: hold
    required property Item launcher
    required property KI18nContext words
    required property TextInput query
    // The listening itself, or null where the package is not installed.
    property var voice: null

    readonly property bool offered: !!voice && voice.available && !launcher.picking
    readonly property bool listening: !!voice && voice.listening
    readonly property bool finishing: !!voice && voice.finishing
    readonly property bool busy: listening || finishing
    // "space" for as long as that is held, "itself" where it ends by itself.
    property string by: ""
    // Said in the field's place for a moment, when there is nothing to show.
    property string note: ""
    property bool noMicrophone: false
    // An open application on its way forward, by the name it shows.
    property string brings: ""
    // An application asked for by name, once the results are in.
    property string opens: ""
    // Heard clearly enough to open by itself, or else only asked about.
    property bool sure: false

    // What the field reads while it listens and just after.
    readonly property string line: brings !== "" ? words.i18n("%1 is already open", brings)
        : listening && !voice.hearing ? words.i18n("Getting ready…")
        : listening && voice.words === "" ? words.i18n("Listening…")
        : busy ? "" : note
    readonly property bool shows: busy || brings !== "" || note !== ""

    function begin(from) {
        if (!offered || launcher.applicationLaunchPending || brings !== "") return false
        if (!voice.listening) {
            if (busy) return false
            voice.begin(from !== "space")
        }
        by = from
        opens = ""
        note = ""
        noMicrophone = false
        launcher.showFirstScreen()
        return true
    }
    function end() {
        by = ""
        if (listening) voice.end()
    }
    function drop() {
        spaceWait.stop()
        by = ""
        opens = ""
        if (busy) voice.drop()
    }
    // Everything put away, as Search opens or closes.
    function reset() {
        if (by !== "") drop()
        opens = ""
        note = ""
        brings = ""
        bringing.stop()
        noMicrophone = false
        noteRest.stop()
    }
    function say(text, mic) {
        note = text
        noMicrophone = !!mic
        if (mic) noteRest.stop()
        else noteRest.restart()
        launcher.say(text, true)
    }
    // The field's microphone: a tap listens, and one more ends it at once.
    // Held while talking, letting go ends it too.
    property real pressedAt: 0
    property bool pressBegan: false
    function keyPressed() {
        pressBegan = !listening && begin("itself")
        pressedAt = Date.now()
    }
    function keyReleased() {
        if (!listening) return
        if (!pressBegan || (Date.now() - pressedAt > 500 && voice.words !== "")) end()
    }

    // Space with nothing typed: held it listens, and tapped it types a space
    // as it always did.
    readonly property bool spaceTalks: offered && query.text === "" && query.preeditText === ""
        && launcher.destination === "" && !launcher.applicationLaunchPending
    function pressed(event) {
        // It is about to come forward; nothing typed now has a place.
        if (brings !== "" && event.key !== Qt.Key_Escape) return true
        if (brings !== "") {
            bringing.stop()
            brings = ""
            return true
        }
        if (event.key === Qt.Key_Space && !(event.modifiers & ~Qt.KeypadModifier)) {
            if (by === "space" || spaceWait.running) return true
            if (busy) return true
            if (!spaceTalks || event.isAutoRepeat) return false
            spaceWait.restart()
            return true
        }
        if (spaceWait.running) typeSpace()
        if (busy) {
            if (event.key === Qt.Key_Escape) {
                drop()
                return true
            }
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                end()
                return true
            }
            // Typing takes over from talking.
            if (event.text.length > 0 && event.text.charCodeAt(0) >= 32) drop()
        }
        return false
    }
    function released(event) {
        if (event.key !== Qt.Key_Space || event.isAutoRepeat) return false
        if (spaceWait.running) {
            typeSpace()
            return true
        }
        if (by !== "space") return false
        end()
        return true
    }
    function typeSpace() {
        spaceWait.stop()
        launcher.searchEngaged = true
        query.forceActiveFocus()
        query.insert(query.cursorPosition, " ")
    }
    Timer {
        id: spaceWait
        interval: 300
        onTriggered: hold.begin("space")
    }
    Timer {
        id: noteRest
        interval: 3500
        onTriggered: hold.note = ""
    }

    // One tap listens, and one more ends it.
    function toggle() {
        if (listening) end()
        else begin("itself")
    }
    // Said to the panel's microphone: the first screen, whatever was shown,
    // and the words in its field.
    function receive(meant) {
        drop()
        reset()
        launcher.showFirstScreen()
        enter(meant)
    }
    function take(text) {
        by = ""
        enter(voice.meaning(text))
    }
    // What was meant goes in the field, and opens where that was asked for.
    function enter(meant) {
        const typed = meant.typed
        if (typed === "") {
            say(words.i18n("Didn't catch that. Tap to try again."))
            return
        }
        note = ""
        launcher.searchEngaged = true
        // What it sounded like stands first in the results.
        launcher.searchResults.expect(meant.id, typed)
        query.text = typed
        query.cursorPosition = typed.length
        opens = meant.opens || meant.asked ? typed : ""
        sure = meant.opens
        if (opens !== "") {
            openWait.restart()
            openNow(false)
        }
    }
    // Asked to open what is not clearly one application here: said, never
    // passed over.
    function unsure(name, row) {
        const results = launcher.searchResults
        say(row >= 0 ? words.i18n("Did you mean %1?", results.data(results.index(row, 0), Qt.DisplayRole))
            : results.rowCount() > 0 || results.querying ? words.i18n("Not sure which you mean. Pick one below.")
            : words.i18n("No app called “%1”", name))
    }
    // Opens the application named, once Search has it: the one of that name,
    // and none where two could be meant.
    function openNow(last) {
        if (opens === "" || query.text !== opens) {
            opens = ""
            openWait.stop()
            return
        }
        const name = opens
        const row = launcher.searchResults.applicationNamed(opens)
        // The rows may still change until every search has answered.
        if (row < 0 ? !last : launcher.searchResults.querying && !last) return
        opens = ""
        openWait.stop()
        if (row < 0 || !sure) {
            unsure(name, row)
        } else if (launcher.launcherController.isOpen(row)) {
            brings = launcher.searchResults.data(launcher.searchResults.index(row, 0), Qt.DisplayRole)
            launcher.say(line, true)
            bringing.restart()
        } else {
            launcher.runResult(row)
        }
    }
    // Long enough to read that it was open already.
    Timer {
        id: bringing
        interval: 1200
        onTriggered: {
            const name = hold.brings
            hold.brings = ""
            const row = hold.launcher.searchResults.applicationNamed(hold.query.text)
            if (row < 0 || !hold.launcher.runResult(row))
                hold.say(hold.words.i18n("%1 is open, but it didn't come forward", name))
        }
    }
    // Applications answer well within this; a slow search of files is not
    // waited for.
    Timer {
        id: openWait
        interval: 900
        onTriggered: hold.openNow(true)
    }
    Connections {
        target: hold.opens !== "" ? hold.launcher.searchResults : null
        ignoreUnknownSignals: true
        function onQueryingChanged() { if (!hold.launcher.searchResults.querying) hold.openNow(true) }
    }
    Connections {
        target: hold.voice
        ignoreUnknownSignals: true
        function onSaid(text) {
            hold.take(text)
        }
        function onProblem(what) {
            hold.by = ""
            if (what === "mic") hold.say(hold.words.i18n("No microphone found"), true)
            else hold.say(hold.words.i18n("Listening stopped. Try again."))
        }
    }
    // The keys gone to another window: whoever talks there isn't talking to
    // Search, and letting go of Space would never be heard.
    Connections {
        target: hold.Window.window
        ignoreUnknownSignals: true
        function onActiveChanged() {
            if (hold.Window.window.active) return
            spaceWait.stop()
            if (hold.by !== "") hold.drop()
        }
    }
    Connections {
        target: hold.query
        function onTextChanged() {
            if (hold.query.text === "") return
            hold.note = ""
            hold.noMicrophone = false
        }
    }
}
