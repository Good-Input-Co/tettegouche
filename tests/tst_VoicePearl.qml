/* SPDX-License-Identifier: GPL-2.0-or-later */

import QtQuick
import QtTest
import "../applet" as Applet

// The microphone beside the dot and its island, with a stand-in for the
// listening.
TestCase {
    id: testCase
    name: "VoicePearl"
    when: windowShown
    width: 640
    height: 180
    visible: true

    // The panel gives a widget its catalog; here the words are as written.
    function i18n(text, name) { return name === undefined ? text : text.replace("%1", name) }

    QtObject {
        id: heard
        property bool listening: false
        property bool hearing: false
        property bool finishing: false
        property real level: 0
        property string words: ""
    }
    QtObject {
        id: voiceStub
        property var client: heard
        property string outcome: ""
        property string name: ""
        property string icon: ""
        property int forgets: 0
        property int sounds: 0
        function forget() { ++forgets; heard.listening = false; outcome = "" }
        function openSoundSettings() { ++sounds }
    }
    Applet.AmbientColors {
        id: tone
        theme: null
    }
    Component {
        id: pearlComponent
        Applet.VoicePearl {
            colors: tone
            voice: voiceStub
            atEnd: true
            x: 500 - width
            y: 20
            height: 52
            room: 456
        }
    }
    Item { id: seat; x: 540; y: 20; width: 40; height: 52 }
    SignalSpy { id: taps; signalName: "tapped" }

    function init() {
        heard.listening = heard.hearing = heard.finishing = false;
        heard.words = "";
        voiceStub.outcome = voiceStub.name = "";
        taps.clear();
        voiceStub.forgets = voiceStub.sounds = 0;
    }
    function middle(item, of) { return item.mapToItem(of, item.width / 2, item.height / 2) }

    // At rest it is 44 wide with its mark filling the dot's own 20.
    function test_rest() {
        const pearl = createTemporaryObject(pearlComponent, testCase);
        taps.target = pearl;
        compare(pearl.width, 44);
        verify(!findChild(pearl, "voice-island").visible);
        const lit = findChild(pearl, "voice-pearl-lit");
        compare([lit.x, lit.y, lit.width, lit.height], [7, 2, 10, 15]);
        const key = findChild(pearl, "voice-pearl-key");
        compare(middle(findChild(pearl, "voice-pearl-mark"), key), Qt.point(22, 26));
        compare(key.Accessible.name, "Search by voice");
        mouseClick(pearl, 2, 2);
        compare(taps.count, 1);
        taps.target = null;
    }
    // Listening, the island comes out away from the dot and the pearl stays.
    function test_listens() {
        const pearl = createTemporaryObject(pearlComponent, testCase);
        const key = findChild(pearl, "voice-pearl-key"), island = findChild(pearl, "voice-island");
        const line = findChild(pearl, "voice-island-line"), words = findChild(pearl, "voice-island-words");
        const stood = middle(key, testCase);
        heard.listening = true;
        compare(line.text, "Getting ready…");
        heard.hearing = true;
        compare(line.text, "Listening…");
        tryCompare(pearl, "width", 324);
        compare(middle(key, testCase), stood);
        compare([island.x, island.width, island.height, island.y], [0, 320, 36, 8]);
        // The key it grew into sits 4 in from the island's end, all round.
        const lit = findChild(pearl, "voice-pearl-lit");
        tryCompare(lit, "width", 28);
        compare(lit.mapToItem(island, 0, 0), Qt.point(288, 4));
        const water = findChild(pearl, "voice-island-water");
        tryCompare(water, "opacity", 1);
        verify(water.x + water.width <= lit.mapToItem(island, 0, 0).x);
        verify(words.x + words.width <= water.x);
        heard.words = "remind me to call Megan about the ferries tomorrow afternoon";
        const row = line.parent;
        tryVerify(() => row.width > words.width);
        compare(row.x + row.width, words.width);
        heard.listening = heard.hearing = false;
        heard.words = "";
        tryCompare(pearl, "width", 44);
        tryCompare(island, "visible", false);
    }
    function test_outcomes() {
        const pearl = createTemporaryObject(pearlComponent, testCase);
        const line = findChild(pearl, "voice-island-line"), icon = findChild(pearl, "voice-island-icon");
        const sound = findChild(pearl, "voice-island-sound"), words = findChild(pearl, "voice-island-words");
        voiceStub.name = "Krita";
        for (const [outcome, text] of [["opening", "Opening Krita"], ["open", "Krita is already open"],
                ["stayed", "Krita didn't come forward"], ["nothing", "Didn't catch that"],
                ["stopped", "Listening stopped. Try again."], ["mic", "No microphone"]]) {
            voiceStub.outcome = outcome;
            compare(line.text, text);
            tryCompare(icon, "visible", ["opening", "open", "stayed"].indexOf(outcome) >= 0);
            tryCompare(sound, "visible", outcome === "mic");
            tryCompare(pearl, "width", 324);
            verify(line.width >= line.implicitWidth, text + " fits");
            verify(words.x + words.width <= (sound.visible ? sound.x : 276));
        }
        mouseClick(sound);
        compare(voiceStub.sounds, 1);
        // A long name ends in dots rather than under the pearl.
        voiceStub.name = "Visual Studio Code for people who write very long names";
        voiceStub.outcome = "open";
        verify(line.truncated);
    }
    function test_keys() {
        const pearl = createTemporaryObject(pearlComponent, testCase);
        taps.target = pearl;
        const key = findChild(pearl, "voice-pearl-key");
        key.forceActiveFocus();
        keyClick(Qt.Key_Return);
        keyClick(Qt.Key_Space);
        compare(taps.count, 2);
        heard.listening = true;
        compare(key.Accessible.name, "Stop listening");
        keyClick(Qt.Key_Escape);
        compare(voiceStub.forgets, 1);
        taps.target = null;
    }
    // On a panel with the dot first it comes out to the right, and where the
    // widget has less room it is as long as that room.
    function test_otherSide() {
        const pearl = createTemporaryObject(pearlComponent, testCase, {atEnd: false, x: 44, room: 250});
        const key = findChild(pearl, "voice-pearl-key"), island = findChild(pearl, "voice-island");
        heard.listening = heard.hearing = true;
        tryCompare(pearl, "width", 250);
        compare(key.x, 0);
        compare([island.x, island.width], [4, 246]);
        tryCompare(findChild(pearl, "voice-pearl-lit"), "width", 28);
        compare(findChild(pearl, "voice-pearl-lit").mapToItem(island, 0, 0), Qt.point(4, 4));
        const words = findChild(pearl, "voice-island-words"), water = findChild(pearl, "voice-island-water");
        verify(words.x >= water.x + water.width);
        verify(words.x + words.width <= island.width - 16);
        pearl.room = 60;
        tryCompare(pearl, "width", 60);
        verify(words.width >= 0);
    }
    // In a place of the host's own, the island comes out where it always does,
    // with nothing kept clear for a pearl that isn't there.
    function test_hostsPlace() {
        const pearl = createTemporaryObject(pearlComponent, testCase);
        const key = findChild(pearl, "voice-pearl-key"), island = findChild(pearl, "voice-island");
        const water = findChild(pearl, "voice-island-water"), sound = findChild(pearl, "voice-island-sound");
        taps.target = pearl;
        pearl.place = seat;
        compare(pearl.width, 0);
        compare(middle(key, seat), Qt.point(20, 26));
        mouseClick(seat);
        compare(taps.count, 1);
        heard.listening = heard.hearing = true;
        tryCompare(pearl, "width", 324);
        compare(water.x + water.width, island.width - 12);
        heard.listening = heard.hearing = false;
        voiceStub.outcome = "mic";
        tryCompare(sound, "visible", true);
        compare(sound.x + sound.width, island.width - 8);
        voiceStub.outcome = "";
        pearl.room = 104;
        // No empty island by itself while it gets ready beside a full dock.
        heard.listening = true;
        compare(pearl.reach, 0);
        heard.hearing = true;
        tryCompare(pearl, "width", 82);
        verify(water.x >= 16 && water.x + water.width <= island.width - 12);
        heard.listening = heard.hearing = false;
        pearl.place = null;
        tryCompare(pearl, "width", 44);
        compare(key.x, 0);
        compare(key.parent, pearl);
        taps.target = null;
    }
    // Beside a full dock no word is cut: the wave or the app's picture stands
    // in the island, and the whole words go above the band.
    function test_fullDock() {
        const pearl = createTemporaryObject(pearlComponent, testCase, {room: 104});
        const line = findChild(pearl, "voice-island-line"), water = findChild(pearl, "voice-island-water");
        const icon = findChild(pearl, "voice-island-icon"), island = findChild(pearl, "voice-island");
        compare(pearl.above, "");
        heard.listening = heard.hearing = true;
        compare(pearl.above, "Listening…");
        verify(!line.visible);
        tryCompare(pearl, "width", 104);
        tryCompare(water, "opacity", 1);
        verify(water.width > 20 && water.x >= 16);
        verify(water.x + water.width <= island.width - 40);
        heard.words = "open the weather";
        compare(pearl.above, "open the weather");
        heard.words = "";
        heard.listening = heard.hearing = false;
        voiceStub.name = "Krita";
        voiceStub.outcome = "opening";
        compare(pearl.above, "Opening Krita");
        verify(icon.visible && !line.visible);
        tryCompare(pearl, "width", 104);
        voiceStub.outcome = "nothing";
        compare(pearl.above, "Didn't catch that");
        tryCompare(pearl, "width", 44);
        voiceStub.outcome = "";
        compare(pearl.above, "");
    }
}
