/* SPDX-License-Identifier: GPL-2.0-or-later */

import QtQuick
import QtTest
import "../applet" as Applet
import "../applet/IslandRoom.js" as IslandRoom

TestCase {
    id: testCase
    name: "AmbientIsland"
    when: windowShown
    width: 640
    height: 180
    visible: true

    readonly property var transfer: ({
        id: "transfer-1", generation: 3, kind: "transfer", state: "running",
        source: "Files", icon: "folder-download-symbolic", title: "Fedora.iso",
        progress: 0.68, processedBytes: 3200000000, totalBytes: 4700000000,
        capabilities: {cancel: true, suspend: true}
    })
    readonly property var secondTransfer: ({
        id: "transfer-2", generation: 4, kind: "transfer", state: "suspended",
        source: "Files", title: "Photos", progress: 0.2,
        capabilities: {cancel: true, resume: true}
    })
    readonly property var unknownFile: ({
        id: "file-1", generation: 1, kind: "transfer", state: "running",
        source: "Downloading", title: "archive.zip", progress: null,
        observedSizeBytes: 2048, evidence: "filesystem",
        capabilities: {showInFiles: true}
    })
    readonly property var arrived: ({
        id: "job:7", generation: 2, kind: "transfer", state: "finished",
        source: "KDE Connect", title: "photo.png", description: "Arrived in Downloads",
        progress: 1, evidence: "job", capabilities: {showInFiles: true}
    })
    readonly property var failed: ({
        id: "job:8", generation: 2, kind: "transfer", state: "failed",
        source: "KDE Connect", title: "Transfer failed", description: "The phone went out of reach",
        evidence: "job", capabilities: {}
    })
    readonly property var drive: ({
        id: "drive:/org/freedesktop/UDisks2/block_devices/sdz1", generation: 5, kind: "drive",
        state: "waiting", title: "STICK", icon: "drive-removable-media-usb-pendrive",
        sizeBytes: 32000000000, capabilities: {open: true}
    })
    readonly property var media: ({
        id: "media-1", generation: 8, kind: "media", state: "playing",
        source: "Spotify", icon: "spotify", title: "Houdini", artist: "Dua Lipa",
        positionUs: 10000000, sampledAtMonotonicUs: 1000000,
        durationUs: 180000000, rate: 1,
        capabilities: {play: true, pause: true, previous: true, next: true,
            seek: true, seekBack: true, seekTo: true, raise: true}
    })
    readonly property var otherMedia: ({
        id: "media-2", generation: 2, kind: "media", state: "paused",
        source: "Zen Browser", title: "A video",
        capabilities: {play: true, pause: true}
    })

    // Stand-ins for a dark and a light Plasma style, so the colours do not
    // depend on the style the test happens to run under.
    QtObject {
        id: darkStyle
        property color backgroundColor: "#141414"
        property color textColor: "#E0E0E0"
    }
    QtObject {
        id: lightStyle
        property color backgroundColor: "#F2F2F2"
        property color textColor: "#102729"
        property color neutralTextColor: "#B65C00"
    }
    Component {
        id: colorsComponent
        Applet.AmbientColors {}
    }
    // The colours a surface or an open island paints with.
    function colors(item) { return findChild(item, "ambientColors"); }

    Component {
        id: surfaceComponent
        Applet.AmbientSurface { height: 64; monotonicClock: () => 2000000 }
    }
    Component {
        id: islandComponent
        Applet.AmbientIsland { width: 900; height: 600 }
    }

    // A stand-in for the widget as keeper of saved layouts: what it lists,
    // what is open once asked, and every call made of it.
    Component {
        id: layoutsComponent
        QtObject {
            property bool keepsLayouts: true
            property var layouts: [
                {id: "1", name: "Coding", atSignIn: true, groups: [
                    {apps: ["ghostty", "claude"], names: ["Ghostty", "Claude"], stack: true},
                    {apps: ["zen"], names: ["Zen"], stack: false},
                    {apps: ["mail", "notes", "files"], names: ["Mail", "Notes", "Files"], stack: true}]},
                {id: "2", name: "Writing", atSignIn: false, groups: [
                    {apps: ["notes", "zen"], names: ["Notes", "Zen"], stack: true}]}]
            property var currentLayout: ({})
            property int layoutsAway: 0
            property var calls: []
            function readCurrentLayout() { calls.push(["read"]); currentLayout = {}; }
            function saveLayout(name, groups, atSignIn) { calls.push(["save", name, groups, atSignIn]); }
            function openLayout(id) { calls.push(["open", id]); }
            function removeLayout(id) { calls.push(["remove", id]); }
            function setLayoutAtSignIn(id, on) { calls.push(["atSignIn", id, on]); }
            function typeInSearch(words) { calls.push(["type", words]); }
            property bool dockPinsLayouts: false
            property var dockLayouts: []
            function pinLayoutToDock(id, pin) {
                calls.push(["pin", id, pin]);
                dockLayouts = pin ? dockLayouts.concat([id]) : dockLayouts.filter(kept => kept !== id);
            }
        }
    }
    // The notes application's quick note, as the applet hands it over.
    Component {
        id: quickNoteComponent
        QtObject {
            signal cardAnswered(bool opened)
            signal noteChanged()
            property bool available: true
            property bool open: false
            property bool readOnly: false
            property string text: ""
            property string noteId: "n7"
            property string colour: "yellow"
            property string colourHex: "#F2D98A"
            property var colours: ["yellow", "blue"]
            property var colourHexes: ["#F2D98A", "#A9C8F0"]
            property bool offersFolders: true
            property string folderLabel: "Inbox"
            property bool offersReminders: true
            property string remindLabel: ""
            property var remindChoices: [{kind: "later", label: "Later today", time: "2026-11-22T18:00:00"},
                                         {kind: "pick", label: "Pick a time"}]
            property bool checklist: false
            property var lines: []
            property var windows: [{window: "w1", app: "zen", label: "Zen Browser", chosen: false}]
            property bool stuck: false
            property string stuckWindow: ""
            property var calls: []
            function start() { calls.push(["start"]); open = true; text = "Milk"; noteChanged(); }
            function setText(t) { calls.push(["text", t]); text = t; }
            function flush() { calls.push(["flush"]); }
            function done() { calls.push(["done"]); open = false; }
            function setColour(c) { calls.push(["colour", c]); colour = c; colourHex = colourHexes[colours.indexOf(c)]; }
            function setChecklist(on) { calls.push(["checklist", on]); checklist = on; }
            function setReminder(when) { calls.push(["remind", when]); }
            function setStuck(w, a) { calls.push(["stuck", w, a]); }
            function setLineChecked(i, on) { calls.push(["line", i, on]); }
            function openOnCard(id, back) { calls.push(["card", id, back]); }
        }
    }
    Component {
        id: drawerHostComponent
        QtObject {
            property var calls: []
            function openDrawer(drawer) { calls.push(["drawer", drawer]); }
        }
    }
    function openNote(note, host) {
        const opened = createTemporaryObject(islandComponent, testCase,
            {surface: createSurface(460, []), layouts: host || null, quickNote: note, kind: "note",
             start: Qt.rect(300, 540, 40, 44), sideLeft: 0, sideRight: 460});
        verify(opened !== null);
        opened.show();
        tryVerify(() => opened.expanded);
        wait(360);
        return opened;
    }

    // The + grows the quick note's card: its title with where it's kept,
    // the paper in its colour holding the note Start resumed, its choices,
    // and Done then Open in Notes. Typing goes to the notes application.
    function test_the_quick_note_card() {
        const note = createTemporaryObject(quickNoteComponent, testCase);
        const opened = openNote(note);
        compare(note.calls[0][0], "start");
        compare(findChild(opened.contentItem, "ambient-island-note-title-name").text, "Quick note");
        compare(findChild(opened.contentItem, "ambient-island-note-title-after").text, " · Inbox");
        const pad = findChild(opened.contentItem, "ambient-island-note-pad");
        tryCompare(pad, "text", "Milk");
        compare(findChild(opened.contentItem, "ambient-island-note-paper").color, Qt.color("#F2D98A"));
        opened.requestActivate();
        tryVerify(() => opened.active);
        pad.forceActiveFocus();
        pad.cursorPosition = pad.length;
        keyClick(Qt.Key_S);
        compare(note.text, "Milks");
        // A colour, from the row under the note.
        tap(findChild(opened.contentItem, "ambient-island-note-colour"));
        const blue = findChild(opened.contentItem, "ambient-island-note-swatch-blue");
        tryVerify(() => blue.visible);
        wait(360);
        tap(blue);
        compare(note.colour, "blue");
        tryCompare(findChild(opened.contentItem, "ambient-island-note-paper"), "color", Qt.color("#A9C8F0"));
        // A reminder: the choices the application offers, Pick a time left
        // to the full note.
        tap(findChild(opened.contentItem, "ambient-island-note-remind"));
        verify(findChild(opened.contentItem, "ambient-island-note-remind-later").visible);
        wait(360);
        compare(findChild(opened.contentItem, "ambient-island-note-remind-pick"), null);
        tap(findChild(opened.contentItem, "ambient-island-note-remind-later"));
        compare(note.calls[note.calls.length - 1][0], "remind");
        // The buttons: Done, then Open in Notes.
        const done = findChild(opened.contentItem, "ambient-island-note-done");
        const full = findChild(opened.contentItem, "ambient-island-note-in-notes");
        wait(360);
        verify(done.filled);
        verify(done.mapToItem(null, 0, 0).x < full.mapToItem(null, 0, 0).x);
        tap(done);
        verify(note.calls.some(call => call[0] === "done"));
        tryVerify(() => !opened.expanded);
    }

    // The full note goes to the notes application's own card; where it
    // can't take it, to Search's Notes on that note.
    function test_the_quick_note_opens_in_notes() {
        const note = createTemporaryObject(quickNoteComponent, testCase);
        const host = createTemporaryObject(drawerHostComponent, testCase);
        const opened = openNote(note, host);
        tap(findChild(opened.contentItem, "ambient-island-note-in-notes"));
        const card = note.calls.filter(call => call[0] === "card");
        compare(card.length, 1);
        compare(card[0][1], "n7");
        note.cardAnswered(false);
        compare(host.calls.length, 1);
        compare(host.calls[0][1], "note:n7");
        tryVerify(() => !opened.expanded);
        // Esc keeps the note as written, to carry on later.
        const again = openNote(note, host);
        const flushes = note.calls.filter(call => call[0] === "flush").length;
        again.dismiss();
        compare(note.calls.filter(call => call[0] === "flush").length, flushes + 1);
        verify(note.calls[note.calls.length - 1][0] !== "done");
    }

    // Every card opens with the same line: its picture, its name and what it
    // holds, and ends with its own way out.
    function test_every_card_has_its_title_and_close() {
        const surface = createSurface(405, [media]);
        const music = openIsland(surface, "media");
        compare(findChild(music.contentItem, "ambient-island-media-title-name").text, "Music");
        verify(findChild(music.contentItem, "ambient-island-media-title-after").text.indexOf(media.source) > 0);
        const close = findChild(music.contentItem, "ambient-island-media-close");
        verify(close.visible);
        const raise = findChild(music.contentItem, "ambient-island-raise");
        verify(raise.filled);
        verify(raise.mapToItem(null, 0, 0).x < close.mapToItem(null, 0, 0).x);
        tap(close);
        tryVerify(() => !music.expanded);
    }

    // Layouts waiting for a display that isn't connected say so.
    function test_layouts_waiting_for_their_display() {
        const host = createTemporaryObject(layoutsComponent, testCase, {layouts: []});
        host.layoutsAway = 2;
        const opened = openLayouts(host);
        const none = findChild(opened.contentItem, "ambient-island-layouts-none");
        verify(none.visible);
        verify(none.text.indexOf("display") >= 0);
    }

    function openLayouts(host, surface) {
        const opened = createTemporaryObject(islandComponent, testCase,
            {surface: surface || createSurface(460, []), layouts: host, kind: "layouts",
             start: Qt.rect(40, 540, 44, 44), sideLeft: 0, sideRight: 460});
        verify(opened !== null);
        opened.show();
        tryVerify(() => opened.expanded);
        wait(360);
        return opened;
    }
    function tap(item) { mouseClick(item, item.width / 2, item.height / 2); }
    // What a tap shows in the open island is laid out on the next frame and
    // the card then grows to it, so a test taps it only once it rests.

    function createSurface(width, activities) {
        const surface = createTemporaryObject(surfaceComponent, testCase, {width: width});
        verify(surface !== null);
        surface.activities = activities;
        wait(0);
        return surface;
    }
    // An island as drawn, and the island that carries it.
    function island(surface, kind) { return findChild(surface, "ambient-band-" + kind); }
    function carrier(surface, kind) { return island(surface, kind).parent; }
    function bubble(surface) { return findChild(surface, "ambient-bubble"); }
    function shown(surface, kind) { return surface.plan.shown[kind] || []; }
    // Where an item sits across the band.
    function leftOf(surface, item) { return item.mapToItem(surface, 0, 0).x; }
    function rightOf(surface, item) { return item.mapToItem(surface, item.width, 0).x; }
    function spyOn(target, signalName) {
        const spy = createTemporaryQmlObject('import QtTest; SignalSpy {}', testCase);
        spy.target = target;
        spy.signalName = signalName;
        return spy;
    }
    function settle() { wait(420); }

    function test_empty_is_quiet() {
        const surface = createSurface(405, []);
        compare(surface.minimumUsefulWidth, 0);
        verify(!island(surface, "media").visible);
        verify(!island(surface, "transfer").visible);
        verify(!island(surface, "arrived").visible);
        verify(!bubble(surface).visible);
    }

    function test_music_alone_is_centred() {
        const surface = createSurface(405, [media]);
        settle();
        const shape = island(surface, "media");
        verify(shape.visible);
        compare(shape.height, 44);
        fuzzyCompare(leftOf(surface, shape) + shape.width / 2, surface.width / 2, 1);
        const transport = findChild(surface, "ambient-media-transport");
        const toggle = findChild(surface, "ambient-media-toggle");
        verify(toggle.width >= 44 && toggle.height >= 44);
        verify(findChild(surface, "ambient-media-previous").visible);
        verify(findChild(surface, "ambient-media-next").visible);
        verify(findChild(surface, "ambient-media-title").visible);
        verify(findChild(surface, "ambient-media-artist").visible);
        verify(findChild(surface, "ambient-media-time").visible);
        // The time and the player sit after the controls when music is alone.
        verify(leftOf(surface, findChild(surface, "ambient-media-time")) > rightOf(surface, transport));
        verify(leftOf(surface, shape) >= 0 && rightOf(surface, shape) <= surface.width);
    }

    // Music drops in its own order, the last first: play or pause stays longest,
    // then the title, the art, and the skips.
    function test_music_alone_drops_in_its_order() {
        const narrow = createSurface(200, [media]);
        settle();
        compare(shown(narrow, "media").slice(0, 2), ["toggle", "title"]);
        verify(findChild(narrow, "ambient-media-title").visible);
        verify(findChild(narrow, "ambient-media-toggle").visible);
        verify(!findChild(narrow, "ambient-media-previous").visible);
        verify(!findChild(narrow, "ambient-media-next").visible);
        verify(island(narrow, "media").width <= narrow.width);
        const tight = createSurface(100, [media]);
        settle();
        compare(shown(tight, "media"), ["toggle"]);
        verify(findChild(tight, "ambient-media-toggle").visible);
        verify(!findChild(tight, "ambient-media-title").visible);
        const wide = createSurface(640, [media]);
        settle();
        for (const piece of ["toggle", "title", "art", "skip", "artist", "time", "duration", "player"])
            verify(shown(wide, "media").indexOf(piece) >= 0, piece);
    }

    // Held and the wheel turned, the island shows less or more, a part a
    // notch, in the order it sheds; let go, it neither opens, plays nor goes
    // aside, and keeps its size as the room comes and goes.
    function test_the_wheel_sizes_music_while_it_is_held() {
        const long = Object.assign({}, media, {title: "Razor's Edge Collapse"});
        const surface = createSurface(900, []);
        surface.align = "end";
        surface.outward = true;
        surface.musicSized.connect(size => surface.musicSize = size);
        surface.activities = [long];
        settle();
        const opens = spyOn(surface, "openRequested"), invoked = spyOn(surface, "invokeRequested");
        const wide = island(surface, "media").width;
        const over = name => { const item = findChild(surface, name); return item.mapToItem(surface, item.width / 2, item.height / 2); };
        const last = () => { const all = ["toggle", "title", "art", "skip", "time", "duration", "player", "whole"];
            return all.filter(piece => shown(surface, "media").indexOf(piece) >= 0).pop(); };
        // Without the hold, nothing.
        let at = over("ambient-media-title");
        mouseWheel(surface, at.x, at.y, 0, -120);
        compare(surface.musicSize, "");
        for (const from of ["ambient-media-title", "ambient-media-toggle", "ambient-media-next"]) {
            surface.musicSize = "";
            settle();
            at = over(from);
            mousePress(surface, at.x, at.y);
            for (const piece of ["player", "duration", "time", "skip", "art", "title", "toggle", "toggle"]) {
                mouseWheel(surface, at.x, at.y, 0, -120, Qt.LeftButton);
                compare(last(), piece);
            }
            settle();
            // The pointer is off the island by now, and still sizes it.
            for (const piece of ["title", "art", "skip"]) {
                mouseWheel(surface, at.x, at.y, 0, 120, Qt.LeftButton);
                compare(last(), piece);
            }
            // A fine wheel's parts add up to a notch.
            mouseWheel(surface, at.x, at.y, 0, 60, Qt.LeftButton);
            compare(last(), "skip");
            mouseWheel(surface, at.x, at.y, 0, 60, Qt.LeftButton);
            compare(last(), "time");
            // A hand that slips while it turns carries nothing away.
            mouseMove(surface, at.x - 30, at.y);
            mouseMove(surface, at.x - 60, at.y);
            mouseRelease(surface, at.x - 60, at.y);
            settle();
            compare(carrier(surface, "media").peel, 0);
            verify(island(surface, "media").visible && island(surface, "media").width < wide);
            compare(opens.count, 0);
            compare(invoked.count, 0);
        }
        // Kept through a narrower band and back.
        surface.width = 200;
        settle();
        compare(last(), "art");
        surface.width = 900;
        settle();
        compare(last(), "time");
        // Turned all the way out, it is whole again and asks for no size.
        at = over("ambient-media-title");
        mousePress(surface, at.x, at.y);
        for (let notch = 0; notch < 4; ++notch) mouseWheel(surface, at.x, at.y, 0, 120, Qt.LeftButton);
        mouseRelease(surface, at.x, at.y);
        compare(surface.musicSize, "");
        settle();
        compare(island(surface, "media").width, wide);
        // The next plain press works as ever.
        at = over("ambient-media-toggle");
        mouseClick(surface, at.x, at.y);
        compare(invoked.count, 1);
        at = over("ambient-media-title");
        mouseClick(surface, at.x, at.y);
        compare(opens.count, 1);
    }

    // Carried, then turned: the hold sizes it, and it comes back whole.
    function test_the_wheel_takes_over_a_carry() {
        const surface = createSurface(405, [media]);
        settle();
        surface.musicSized.connect(size => surface.musicSize = size);
        const invoked = spyOn(surface, "invokeRequested");
        const at = slowDrag(surface, "media", -60);
        mouseWheel(surface, at.x - 60, at.y, 0, -120, Qt.LeftButton);
        tryCompare(carrier(surface, "media"), "peel", 0);
        verify(surface.musicSize !== "");
        for (let step = 1; step <= 10; ++step) mouseMove(surface, at.x - 60 - 20 * step, at.y);
        mouseRelease(surface, at.x - 260, at.y);
        settle();
        verify(island(surface, "media").visible);
        compare(invoked.count, 0);
    }

    // The island is as wide as what it holds: the words end, and the time
    // starts, the same small step from the controls, whatever the title, the
    // room or the neighbour, a quick note's + in the corner among them.
    function test_music_holds_no_empty_stretch() {
        const bare = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        const long = Object.assign({}, media, {title: "Razor's Edge Collapse"});
        for (const rows of [[bare, media], [bare, long], [bare, transfer, long]]) {
            const surface = createSurface(900, []);
            surface.doorless = true;
            surface.outward = true;
            surface.align = "end";
            surface.activities = rows;
            settle();
            const transport = findChild(surface, "ambient-media-transport");
            const words = findChild(surface, "ambient-media-title");
            const time = findChild(surface, "ambient-media-time");
            verify(time.visible && findChild(surface, "ambient-media-player").visible);
            const before = leftOf(surface, transport) - rightOf(surface, words);
            const after = leftOf(surface, time) - rightOf(surface, transport);
            verify(before >= 0 && before <= 10, "before " + before);
            verify(after >= 0 && after <= 10, "after " + after);
        }
    }

    // A long title is cut short until everything else has its room, then
    // shows whole, and is the first to give way.
    function test_a_long_title_shows_whole_with_room_to_spare() {
        const long = Object.assign({}, media, {title: "Razor's Edge of Night"});
        const surface = createSurface(700, [long]);
        settle();
        const title = findChild(surface, "ambient-media-title");
        verify(!title.truncated);
        verify(shown(surface, "media").indexOf("whole") >= 0);
        surface.width = Math.ceil(island(surface, "media").width) - 2;
        settle();
        verify(title.truncated);
        for (const piece of ["title", "artist", "art", "skip", "time", "duration", "player"])
            verify(shown(surface, "media").indexOf(piece) >= 0, piece);
        compare(shown(surface, "media").indexOf("whole"), -1);
        // A title that fits as it is asks for nothing more.
        verify(shown(createSurface(700, [media]), "media").indexOf("whole") < 0);
    }

    // Each kind is its own island, in the order they arrived, the whole group
    // centred; neither passes over the other or the band's edges.
    function test_neighbours_sit_side_by_side() {
        const surface = createSurface(405, [transfer]);
        surface.activities = [transfer, media];
        settle();
        const first = island(surface, "transfer"), second = island(surface, "media");
        verify(first.visible && second.visible);
        verify(rightOf(surface, first) <= leftOf(surface, second));
        fuzzyCompare(leftOf(surface, second) - rightOf(surface, first), surface.gap, 1);
        fuzzyCompare(leftOf(surface, first) + rightOf(surface, second), surface.width, 2);
        verify(leftOf(surface, first) >= 0 && rightOf(surface, second) <= surface.width);
        verify(!bubble(surface).visible);
        // When one island's activity ends, its neighbour takes the room back.
        const shared = second.width;
        surface.activities = [media];
        settle();
        verify(!first.visible);
        verify(second.width > shared);
        fuzzyCompare(leftOf(surface, second) + second.width / 2, surface.width / 2, 1);
    }

    // Beside a neighbour, an island reads what it is, then its words, then its
    // buttons; music keeps its controls between its words and its time.
    function test_music_keeps_its_order_beside_a_neighbour() {
        const surface = createSurface(700, [media, transfer]);
        settle();
        const transport = findChild(surface, "ambient-media-transport");
        const title = findChild(surface, "ambient-media-title");
        verify(findChild(surface, "ambient-media-toggle").visible && title.visible);
        verify(rightOf(surface, title) <= leftOf(surface, transport));
        const time = findChild(surface, "ambient-media-time");
        const player = findChild(surface, "ambient-media-player");
        verify(time.visible && player.visible);
        verify(leftOf(surface, time) >= rightOf(surface, transport));
        verify(leftOf(surface, player) >= rightOf(surface, time));
        const cancel = findChild(surface, "ambient-transfer-cancel");
        verify(cancel.visible);
        fuzzyCompare(rightOf(surface, cancel), rightOf(surface, island(surface, "transfer")) - surface.inset, 1);
    }

    // The newest island has the room: it takes its turn first. Once urgency
    // settles it, a transfer goes before music.
    function test_newest_has_the_room_then_urgency() {
        const surface = createSurface(300, [transfer]);
        surface.activities = [transfer, media];
        compare(surface.room, "media");
        tryCompare(surface, "room", "", 3000);
        // Across widths, the room never gives the newest less, and somewhere
        // it gives it more than urgency would.
        let more = 0;
        for (let width = 180; width <= 480; width += 4) {
            surface.width = width;
            surface.room = "media";
            const withRoom = shown(surface, "media").length;
            surface.room = "";
            const byUrgency = shown(surface, "media").length;
            verify(withRoom >= byUrgency, "width " + width);
            if (withRoom > byUrgency) ++more;
        }
        verify(more > 0);
    }

    // Names are the last to get room: they never take it from a transfer's
    // size and Cancel, or from music's skips and time. Each island shows
    // what it would with no names at all, and its names after, where they fit.
    function test_names_wait_for_the_rest() {
        const surface = createSurface(460, [media, transfer]);
        tryCompare(surface, "room", "", 3000);
        settle();
        const names = {media: ["player", "whole"], transfer: ["name", "source"]};
        const nameless = (kind, piece) => surface.available(kind, piece) && (names[kind] || []).indexOf(piece) < 0;
        for (let width = 160; width <= 520; width += 8) {
            surface.width = width;
            const without = IslandRoom.layout(surface.bandKinds, surface.room, Math.max(0, width - surface.margin),
                surface.measure, nameless, surface.gap, surface.pillHeight);
            for (const kind of ["media", "transfer"])
                compare(shown(surface, kind).filter(piece => names[kind].indexOf(piece) < 0),
                    without.shown[kind] || [], kind + " at " + width);
        }
    }

    // What cannot keep even its first piece folds into a counted bubble.
    function test_what_does_not_fit_folds_into_the_bubble() {
        const surface = createSurface(150, [media, transfer, secondTransfer]);
        surface.activities = [media, transfer, secondTransfer, arrived];
        settle();
        const mark = bubble(surface);
        verify(mark.visible);
        verify(surface.folded.length > 0);
        let visible = 0;
        for (const kind of ["media", "transfer", "arrived"]) {
            const shape = island(surface, kind);
            if (!shape.visible) continue;
            ++visible;
            verify(leftOf(surface, shape) >= 0 && rightOf(surface, shape) <= surface.width);
            verify(rightOf(surface, shape) <= leftOf(surface, mark) || leftOf(surface, shape) >= rightOf(surface, mark));
        }
        verify(visible >= 1);
        verify(rightOf(surface, mark) <= surface.width);
        if (surface.folded.indexOf("transfer") >= 0) {
            compare(surface.bubbleCount >= 2, true);
            verify(findChild(mark, "ambient-bubble-count").visible);
        }
        const opens = spyOn(surface, "openRequested");
        mouseClick(mark, mark.width / 2, mark.height / 2);
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], surface.bubbleKind === "media" ? "media" : "transfer");
    }

    function test_one_player_at_a_time() {
        const surface = createSurface(405, [media]);
        const later = Object.assign({}, otherMedia, {state: "playing"});
        surface.activities = [media, later];
        compare(surface.player.id, "media-2");
        compare(surface.otherPlayers.length, 1);
        compare(surface.otherPlayers[0].id, "media-1");
        compare(surface.kinds.length, 1);
        surface.chosenPlayer = "media-1";
        compare(surface.player.id, "media-1");
        // Several players are one island.
        settle();
        verify(!bubble(surface).visible);
        verify(!island(surface, "transfer").visible);
    }

    function test_clear_over_the_band_black_with_it() {
        const surface = createSurface(405, [media]);
        colors(surface).theme = darkStyle;
        const shape = island(surface, "media");
        verify(shape.color.a < 0.2);
        surface.opaque = true;
        // The band's own black, the suite's, not a darker one of its own.
        tryVerify(() => Qt.colorEqual(shape.color, "#141414"));
        compare(bubble(surface).color, shape.color);
        compare(island(surface, "transfer").color, shape.color);
    }

    // Outlined, each island is a pill and album art keeps to it. Without an
    // outline, art takes an application's place in Shuffle's dock, its words a
    // step away; islands stand apart by the suite's room between sections,
    // and the group keeps that room from the end it is gathered against.
    function test_without_an_outline_art_takes_an_applications_place() {
        const pill = createSurface(640, [media]);
        settle();
        const pillArt = findChild(pill, "ambient-media-art");
        compare(pillArt.width, 30);
        compare(pillArt.corner, 10);
        compare(pill.gap, 8);
        compare(pill.margin, 0);

        const open = createSurface(640, [media]);
        open.outlined = false;
        settle();
        const art = findChild(open, "ambient-media-art");
        // The dock's square in a 64 px band is 46; artwork fills 42 of 48.
        compare(art.width, 40);
        compare(art.height, 40);
        compare(art.corner, 6);
        verify(art.height <= open.pillHeight);
        const shape = island(open, "media");
        fuzzyCompare(leftOf(open, art), leftOf(open, shape), 1);
        fuzzyCompare(leftOf(open, findChild(open, "ambient-media-title")) - rightOf(open, art), 8, 1);
    }

    function test_without_an_outline_islands_stand_apart() {
        const surface = createSurface(640, [transfer, media]);
        surface.outlined = false;
        settle();
        const first = island(surface, "transfer"), second = island(surface, "media");
        compare(surface.gap, 24);
        fuzzyCompare(leftOf(surface, second) - rightOf(surface, first), 24, 1);
        fuzzyCompare(leftOf(surface, first) + rightOf(surface, second), surface.width, 2);
        surface.align = "start";
        settle();
        fuzzyCompare(leftOf(surface, first), 24, 1);
        surface.align = "end";
        settle();
        fuzzyCompare(rightOf(surface, second), surface.width - 24, 1);
        // The room it keeps is part of the least it needs.
        const least = surface.minimumUsefulWidth;
        surface.outlined = true;
        verify(surface.minimumUsefulWidth < least);
        settle();
        fuzzyCompare(rightOf(surface, second), surface.width, 1);
    }

    // With room to spare the islands stand whole, and that is their natural
    // width: a band given exactly it sheds nothing. What they occupy follows
    // them as they come and go, and with nothing going on both are nothing.
    function test_the_islands_natural_width_is_what_they_use_whole() {
        const surface = createSurface(2000, [transfer, media]);
        surface.align = "start";
        settle();
        const first = island(surface, "transfer"), second = island(surface, "media");
        fuzzyCompare(leftOf(surface, first), 0, 1);
        fuzzyCompare(surface.naturalWidth, rightOf(surface, second), 2);
        fuzzyCompare(surface.occupiedWidth, surface.naturalWidth, 2);
        const whole = shown(surface, "media").length;
        surface.width = surface.naturalWidth;
        settle();
        compare(shown(surface, "media").length, whole);
        fuzzyCompare(rightOf(surface, second), surface.width, 2);
        surface.activities = [];
        compare(surface.naturalWidth, 0);
        verify(surface.occupiedWidth > 0);
        settle();
        compare(surface.occupiedWidth, 0);
    }

    // Unset, each look keeps its own room. A host's spacing is the room in
    // both, and the margin without an outline, held to 4 to 32 px, and it
    // takes effect as it changes.
    function test_a_hosts_spacing_parts_the_islands() {
        const surface = createSurface(640, [transfer, media]);
        settle();
        const first = island(surface, "transfer"), second = island(surface, "media");
        compare(surface.spacing, 0);
        compare(surface.gap, 8);
        surface.spacing = 14;
        settle();
        compare(surface.gap, 14);
        fuzzyCompare(leftOf(surface, second) - rightOf(surface, first), 14, 1);
        surface.outlined = false;
        surface.align = "start";
        settle();
        compare(surface.gap, 14);
        compare(surface.margin, 14);
        fuzzyCompare(leftOf(surface, first), 14, 1);
        fuzzyCompare(leftOf(surface, second) - rightOf(surface, first), 14, 1);
        surface.spacing = 2;
        compare(surface.gap, 4);
        surface.spacing = 40;
        compare(surface.gap, 32);
        surface.spacing = -6;
        compare(surface.gap, 4);
        surface.spacing = 0;
        compare(surface.gap, 24);
        surface.outlined = true;
        compare(surface.gap, 8);
    }

    // A waiting application's icon and a drive's are drawn as the dock draws
    // an application without an outline, and as before inside a pill.
    function test_without_an_outline_icons_are_pictures() {
        const waiting = {id: "waiting:w3", generation: 1, kind: "waiting", state: "running",
            title: "Kate", icon: "kate", capabilities: {raise: true}};
        const surface = createSurface(640, [waiting, drive]);
        settle();
        compare(findChild(surface, "ambient-waiting-icon").width, 24);
        compare(findChild(surface, "ambient-drive-icon").width, 24);
        surface.outlined = false;
        settle();
        compare(findChild(surface, "ambient-waiting-icon").width, 46);
        compare(findChild(surface, "ambient-drive-icon").width, 46);
    }

    // On a dark style Ambient keeps the suite's values; on a light one its
    // ground and ink are the style's, and its washes are that ink.
    function test_colours_follow_the_style() {
        const dark = createTemporaryObject(colorsComponent, testCase, {theme: darkStyle});
        verify(dark.dark);
        verify(Qt.colorEqual(dark.text, "#F8F8FF"));
        verify(Qt.colorEqual(dark.surface, "#141414"));
        verify(Qt.colorEqual(dark.card, "#141414"));
        verify(Qt.colorEqual(dark.textOnInk, "#000000"));
        verify(Qt.colorEqual(dark.art, "#2A2A2F"));
        verify(Qt.colorEqual(dark.waitingText, "#F5B83D"));
        verify(Qt.colorEqual(dark.wash(0.07), Qt.rgba(248 / 255, 248 / 255, 1, 0.07)));

        const light = createTemporaryObject(colorsComponent, testCase, {theme: lightStyle});
        verify(!light.dark);
        verify(Qt.colorEqual(light.text, "#102729"));
        verify(Qt.colorEqual(light.surface, "#F2F2F2"));
        verify(Qt.colorEqual(light.card, "#F2F2F2"));
        verify(Qt.colorEqual(light.textOnInk, "#F2F2F2"));
        verify(Qt.colorEqual(light.waitingText, "#9A6700"));
        const wash = light.wash(0.12);
        verify(Qt.colorEqual(Qt.rgba(wash.r, wash.g, wash.b, 1), "#102729"));
        fuzzyCompare(wash.a, 0.12, 0.01);
        // The square behind a player's icon is a light grey the icon reads on.
        verify(light.art.hslLightness > 0.7 && light.art.hslLightness < light.surface.hslLightness);
    }

    // On a light style an island on an opaque band takes the style's ground,
    // and words in the band and the open island take its ink.
    function test_islands_on_a_light_style() {
        const surface = createSurface(405, [media]);
        colors(surface).theme = lightStyle;
        settle();
        const shape = island(surface, "media");
        verify(Qt.colorEqual(Qt.rgba(shape.color.r, shape.color.g, shape.color.b, 1), "#102729"));
        verify(shape.color.a < 0.2);
        surface.opaque = true;
        tryVerify(() => Qt.colorEqual(shape.color, "#F2F2F2"));
        verify(Qt.colorEqual(findChild(surface, "ambient-media-title").color, "#102729"));

        const open = createTemporaryObject(islandComponent, testCase, {surface: surface, kind: "media"});
        verify(open !== null);
        colors(open.contentItem).theme = lightStyle;
        const card = findChild(open.contentItem, "ambient-island-open");
        verify(Qt.colorEqual(card.color, "#F2F2F2"));
        verify(Qt.colorEqual(open.ink, "#102729"));
        colors(open.contentItem).theme = darkStyle;
        verify(Qt.colorEqual(card.color, "#141414"));
        verify(Qt.colorEqual(open.ink, "#F8F8FF"));
    }

    function test_controls_act_and_the_rest_opens() {
        const surface = createSurface(405, [media]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        const toggle = findChild(surface, "ambient-media-toggle");
        mouseClick(toggle, toggle.width / 2, toggle.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "media-1");
        compare(invoked.signalArguments[0][1], 8);
        compare(invoked.signalArguments[0][2], "pause");
        compare(opens.count, 0);
        const shape = island(surface, "media");
        mouseClick(shape, 8, shape.height / 2);
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], "media");
        compare(surface.islandFor("media"), shape);

        surface.activities = [media, transfer];
        settle();
        const moving = island(surface, "transfer");
        mouseClick(moving, 8, moving.height / 2);
        compare(opens.count, 2);
        compare(opens.signalArguments[1][0], "transfer");
        compare(surface.islandFor("transfer"), moving);
        // Opened elsewhere, the band's islands step aside.
        surface.opened = true;
        verify(!shape.visible);
        verify(!moving.visible);
    }

    function test_transfer_alone_keeps_its_cancel() {
        const surface = createSurface(405, [transfer]);
        settle();
        const cancel = findChild(surface, "ambient-transfer-cancel");
        verify(cancel.visible);
        verify(cancel.width >= 44);
        // The percentage rides inside the ring.
        const progress = findChild(surface, "ambient-transfer-progress");
        verify(progress.visible);
        compare(progress.text, "68");
        compare(findChild(surface, "ambient-transfer-title").text, "Fedora.iso");
        compare(findChild(surface, "ambient-transfer-detail").text, "3.2 GB of 4.7 GB · Files");
        const invoked = spyOn(surface, "invokeRequested");
        mouseClick(cancel, cancel.width / 2, cancel.height / 2);
        compare(invoked.signalArguments[0][2], "cancel");
    }

    function test_unknown_filesystem_evidence_stays_honest() {
        const surface = createSurface(405, [unknownFile]);
        settle();
        compare(surface.percentage(unknownFile), "—");
        compare(surface.transferBytes(unknownFile), "2.0 KB so far");
        compare(findChild(surface, "ambient-transfer-detail").text, "2.0 KB so far · Downloading");
        compare(findChild(surface, "ambient-transfer-title").text, "archive.zip");
        verify(!findChild(surface, "ambient-transfer-progress").visible);
        verify(!findChild(surface, "ambient-transfer-cancel").visible);
    }

    function test_paused_media_clock_stops() {
        const surface = createSurface(405, [media]);
        surface.clockNowUs = 2000000;
        compare(surface.mediaPositionUs(media), 11000000);
        const paused = Object.assign({}, media, {state: "paused"});
        compare(surface.mediaPositionUs(paused), 10000000);
    }

    // An ended transfer waiting out its minute is an island of its own: how
    // it ended, what it was, and Show in Files for an arrival.
    function test_an_arrival_waits_with_show_in_files() {
        const surface = createSurface(405, [arrived]);
        settle();
        const shape = island(surface, "arrived");
        verify(shape.visible);
        verify(!island(surface, "transfer").visible);
        compare(findChild(surface, "ambient-arrived-name").text, "photo.png");
        compare(findChild(surface, "ambient-arrived-words").text, "Arrived in Downloads");
        verify(!findChild(surface, "ambient-arrived-mark").failed);
        const show = findChild(surface, "ambient-arrived-show");
        verify(show.visible);
        verify(rightOf(surface, show) > rightOf(surface, findChild(surface, "ambient-arrived-name")));
        const invoked = spyOn(surface, "invokeRequested");
        mouseClick(show, show.width / 2, show.height / 2);
        compare(invoked.signalArguments[0][0], "job:7");
        compare(invoked.signalArguments[0][2], "showInFiles");
        const opens = spyOn(surface, "openRequested");
        mouseClick(shape, 8, shape.height / 2);
        compare(opens.signalArguments[0][0], "transfer");
        compare(surface.islandFor("transfer"), shape);

        surface.activities = [failed];
        settle();
        verify(findChild(surface, "ambient-arrived-mark").failed);
        compare(findChild(surface, "ambient-arrived-words").text, "The phone went out of reach");
        verify(!findChild(surface, "ambient-arrived-show").visible);
    }

    // Short of room, a finished file's name still shows, shortened in its
    // middle to what is left, once "Arrived in Downloads" no longer fits: in
    // the order set for it, the name goes before those words.
    function test_a_long_name_is_shortened_not_dropped() {
        const long = Object.assign({}, arrived, {title: "Shuffle-invoice-2026-12-31-final.pdf"});
        const surface = createSurface(800, [long]);
        settle();
        const least = surface.measure("arrived", ["mark", "show"]);
        const withWords = surface.measure("arrived", ["mark", "show", "words"]);
        const whole = surface.measure("arrived", ["mark", "show", "name"]);
        verify(whole > least + 12 + surface.nameLeast);
        // Room for a short name, not for the words.
        const room = Math.min(withWords, whole) - 4;
        verify(room >= least + 12 + surface.nameLeast);
        surface.width = room + surface.margin;
        settle();
        compare(shown(surface, "arrived"), ["mark", "show", "name"]);
        verify(surface.plan.shortBy.arrived > 0);
        const name = findChild(surface, "ambient-arrived-name");
        verify(name.visible);
        compare(name.elide, Text.ElideMiddle);
        verify(name.truncated);
        verify(name.width >= surface.nameLeast - 1);
        const shape = island(surface, "arrived");
        verify(rightOf(surface, shape) <= surface.width + 1);
        verify(!findChild(surface, "ambient-arrived-words").visible);

        // With no room even for a short name, it is the mark and Show alone.
        surface.width = least + 12 + surface.nameLeast - 6 + surface.margin;
        settle();
        compare(shown(surface, "arrived"), ["mark", "show"]);

        // With room to spare, the whole name and its words.
        surface.width = 800;
        settle();
        compare(shown(surface, "arrived").sort(), ["mark", "name", "show", "words"]);
        compare(surface.plan.shortBy.arrived, undefined);
    }

    // A drive plugged in that nothing mounted is one tap: the island or its
    // Open asks for the drive, never the open island.
    function test_a_drive_waits_with_open() {
        const surface = createSurface(405, [drive]);
        settle();
        const shape = island(surface, "drive");
        verify(shape.visible);
        compare(surface.kinds.length, 0);
        compare(findChild(surface, "ambient-drive-name").text, "STICK");
        compare(findChild(surface, "ambient-drive-size").text, "32.0 GB");
        const open = findChild(surface, "ambient-drive-open");
        verify(open.visible);
        verify(rightOf(surface, open) > rightOf(surface, findChild(surface, "ambient-drive-name")));
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(open, open.width / 2, open.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], drive.id);
        compare(invoked.signalArguments[0][1], 5);
        compare(invoked.signalArguments[0][2], "open");
        mouseClick(shape, 8, shape.height / 2);
        compare(invoked.count, 2);
        compare(invoked.signalArguments[1][2], "open");
        compare(opens.count, 0);
    }

    // Beside music, a drive goes first by urgency and keeps Open at its end.
    function test_a_drive_beside_music() {
        const surface = createSurface(300, [drive]);
        surface.activities = [drive, media];
        tryCompare(surface, "room", "", 3000);
        settle();
        verify(island(surface, "drive").visible && island(surface, "media").visible);
        verify(rightOf(surface, island(surface, "drive")) <= leftOf(surface, island(surface, "media")));
        verify(shown(surface, "drive").indexOf("open") >= 0);
        compare(surface.kinds, ["media"]);
    }

    // Flicked away, the drive is set aside: filed with Open in Files.
    function test_flicking_a_drive_sets_it_aside() {
        const surface = createSurface(405, [drive]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const at = centreOf(surface, "drive");
        const touch = touchEvent(surface);
        touch.press(0, surface, at.x, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x - 30, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x - 70, at.y).commit();
        wait(16);
        touch.release(0, surface, at.x - 70, at.y).commit();
        tryCompare(invoked, "count", 1);
        compare(invoked.signalArguments[0][0], drive.id);
        compare(invoked.signalArguments[0][2], "setAside");
    }

    // A kind the band draws no island for takes no room and opens nothing.
    function test_an_undrawn_kind_takes_no_room() {
        const unknown = {id: "other:x", generation: 1, kind: "other", state: "running",
            title: "Something", capabilities: {}};
        const surface = createSurface(405, [media, unknown]);
        settle();
        compare(surface.kinds, ["media"]);
        verify(!island(surface, "transfer").visible);
        fuzzyCompare(leftOf(surface, island(surface, "media")) + island(surface, "media").width / 2, surface.width / 2, 1);
    }

    // A shared screen says who receives it, beside a red dot, with Stop at
    // its end; a tap elsewhere on it opens nothing, and a flick sets it aside.
    function test_a_shared_screen_offers_stop() {
        const share = {id: "screen:x", generation: 4, kind: "screen", state: "running",
            title: "Sharing contents to Zen Browser", icon: "zen-browser", capabilities: {stop: true}};
        const beside = createSurface(460, [media, share]);
        compare(beside.kinds, ["media"]);
        const surface = createSurface(460, [share]);
        settle();
        const shape = island(surface, "screen");
        verify(shape.visible);
        compare(findChild(surface, "ambient-screen-who").text, "Sharing contents to Zen Browser");
        verify(findChild(surface, "ambient-screen-dot").visible);
        const stop = findChild(surface, "ambient-screen-stop");
        verify(stop.visible);
        verify(rightOf(surface, stop) > rightOf(surface, findChild(surface, "ambient-screen-who")));
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(stop, stop.width / 2, stop.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "screen:x");
        compare(invoked.signalArguments[0][2], "stop");
        mouseClick(shape, 10, shape.height / 2);
        compare(opens.count, 0);
        compare(invoked.count, 1);
        verify(!findChild(surface, "ambient-screen-quiet").visible);
        // Narrow, it keeps Stop longest.
        surface.width = 160;
        verify(shown(surface, "screen").indexOf("stop") >= 0);
    }

    // While notifications are quiet, the island says so between who receives
    // the screen and Stop; narrower, the name goes before it.
    function test_a_shared_screen_says_notifications_are_quiet() {
        const share = {id: "screen:x", generation: 4, kind: "screen", state: "running",
            title: "Sharing contents to Zen Browser", icon: "zen-browser", capabilities: {stop: true}, quiet: true};
        const surface = createSurface(700, [share]);
        settle();
        compare(shown(surface, "screen").indexOf("quiet") >= 0, true);
        const quiet = findChild(surface, "ambient-screen-quiet");
        verify(quiet.visible);
        verify(leftOf(surface, quiet) > rightOf(surface, findChild(surface, "ambient-screen-who")) - 1);
        verify(rightOf(surface, quiet) <= leftOf(surface, findChild(surface, "ambient-screen-stop")) + 1);
        surface.width = surface.measure("screen", ["stop", "dot", "quiet"]) + surface.margin + 20;
        settle();
        verify(shown(surface, "screen").indexOf("who") < 0);
        verify(shown(surface, "screen").indexOf("quiet") >= 0);
        verify(shown(surface, "screen").indexOf("stop") >= 0);
    }

    // A fact from Split Rock's Core shows its icon, what it is and how it
    // stands, and below, the detail and what can be done; a tap opens its card
    // through Core and opens no island, and setting it aside tells Core.
    function test_a_core_fact_opens_its_card() {
        const fact = {id: "core:storage", generation: 3, kind: "core", state: "running",
            title: "Storage", line: "91% full", detail: "45 GB free", actionText: "Free up space",
            icon: "drive-harddisk", capabilities: {open: true}};
        const surface = createSurface(460, [fact]);
        settle();
        const shape = island(surface, "core");
        verify(shape.visible);
        compare(shown(surface, "core"), ["icon", "name", "detail"]);
        compare(findChild(surface, "ambient-core-icon").source, "drive-harddisk");
        compare(findChild(surface, "ambient-core-name").text, "Storage · 91% full");
        compare(findChild(surface, "ambient-core-detail").text, "45 GB free · Free up space");
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(shape, shape.width - 12, shape.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "core:storage");
        compare(invoked.signalArguments[0][1], 3);
        compare(invoked.signalArguments[0][2], "open");
        compare(opens.count, 0);
        surface.setAside("core");
        compare(invoked.count, 2);
        compare(invoked.signalArguments[1][2], "setAside");
        surface.width = 60;
        settle();
        compare(shown(surface, "core"), ["icon"]);
    }

    // A Windows program's fact adds "Don't tell me again" after its words: a
    // tap on it tells Core never, a tap elsewhere still opens the card. Other
    // facts have no such pill.
    function test_a_windows_fact_offers_dont_tell_me_again() {
        const storage = {id: "core:storage", generation: 3, kind: "core", state: "running",
            title: "Storage", line: "91% full", icon: "drive-harddisk", capabilities: {open: true}};
        const plain = createSurface(640, [storage]);
        settle();
        verify(shown(plain, "core").indexOf("never") < 0);
        verify(!findChild(plain, "ambient-core-never").visible);

        const fact = {id: "core:windows", generation: 5, kind: "core", state: "running",
            title: "Windows program", line: "setup.exe", actionText: "Find the Linux version",
            icon: "application-x-ms-dos-executable", capabilities: {open: true, never: true}};
        const surface = createSurface(640, [fact]);
        settle();
        const shape = island(surface, "core");
        verify(shown(surface, "core").indexOf("never") >= 0);
        const never = findChild(surface, "ambient-core-never");
        verify(never.visible);
        compare(never.Accessible.name, "Don't tell me again: Windows program · setup.exe");
        verify(leftOf(surface, never) >= rightOf(surface, findChild(surface, "ambient-core-name")) + 12 - 1);
        const invoked = spyOn(surface, "invokeRequested");
        mouseClick(never, never.width / 2, never.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "core:windows");
        compare(invoked.signalArguments[0][1], 5);
        compare(invoked.signalArguments[0][2], "never");
        mouseClick(shape, 12, shape.height / 2);
        compare(invoked.count, 2);
        compare(invoked.signalArguments[1][2], "open");
    }

    // A fact that asks opens in place rather than acting on a tap: the card
    // shows the question, its tap's words first, the choices Core lists in
    // Core's order, and Not now last in Core's words where it gives them.
    // Each answer goes to Core and closes the card.
    function test_a_core_question_opens_with_its_answers() {
        const fact = {id: "core:memory", generation: 7, kind: "core", state: "running",
            title: "Workspace Memory", line: "Bring back 4 apps from yesterday?",
            detail: "Each one goes back to its place", actionText: "Bring back", icon: "window-restore",
            asks: true, choices: [{action: "always", text: "Always"}], dismissText: "",
            capabilities: {open: true, always: true, "not-now": true}};
        const surface = createSurface(640, [fact]);
        settle();
        const shape = island(surface, "core");
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(shape, shape.width - 12, shape.height / 2);
        compare(invoked.count, 0);
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], "core");

        const opened = openIsland(surface, "core");
        const card = findChild(opened.contentItem, "ambient-island-core");
        verify(card.visible);
        verify(!findChild(opened.contentItem, "ambient-island-kinds").visible);
        compare(findChild(opened.contentItem, "ambient-island-core-line").text, "Bring back 4 apps from yesterday?");
        compare(findChild(opened.contentItem, "ambient-island-core-detail").text, "Each one goes back to its place");
        const main = findChild(opened.contentItem, "ambient-island-core-open");
        const always = findChild(opened.contentItem, "ambient-island-core-choice-always");
        const notNow = findChild(opened.contentItem, "ambient-island-core-not-now");
        compare(main.label, "Bring back");
        verify(main.filled);
        compare(always.label, "Always");
        verify(!always.filled);
        compare(notNow.label, "Not now");
        // The island's pills: 40 tall, round, 8 apart, in reading order.
        for (const pill of [main, always, notNow]) {
            compare(pill.height, 40);
            compare(pill.radius, 20);
        }
        const along = item => item.mapToItem(card, 0, 0);
        fuzzyCompare(along(always).x, along(main).x + main.width + 8, 0.5);
        fuzzyCompare(along(notNow).x, along(always).x + always.width + 8, 0.5);

        const closed = spyOn(opened, "closed");
        mouseClick(always, always.width / 2, always.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "core:memory");
        compare(invoked.signalArguments[0][1], 7);
        compare(invoked.signalArguments[0][2], "always");
        tryCompare(closed, "count", 1);

        const again = openIsland(surface, "core");
        const later = findChild(again.contentItem, "ambient-island-core-not-now");
        mouseClick(later, later.width / 2, later.height / 2);
        compare(invoked.count, 2);
        compare(invoked.signalArguments[1][2], "not-now");
    }

    // Core's longest words, the end of a Shuffle trial, stand whole: the last
    // of them say how to come back.
    function test_a_core_question_shows_all_its_words() {
        const detail = "Shuffle stays on until you sign out. Then this PC opens plain KDE Plasma with all "
            + "your apps and files. Add a key any time to bring Shuffle back.";
        const fact = {id: "core:trial", generation: 1, kind: "core", state: "running",
            title: "Shuffle trial", line: "Your trial has ended", detail: detail, actionText: "Add key",
            asks: true, choices: [{action: "buy", text: "Buy Shuffle"}], dismissText: "Switch now",
            capabilities: {open: true, buy: true, "not-now": true}};
        const surface = createSurface(640, [fact]);
        settle();
        const opened = openIsland(surface, "core");
        const words = findChild(opened.contentItem, "ambient-island-core-detail");
        compare(words.text, detail);
        verify(!words.truncated);
        compare(findChild(opened.contentItem, "ambient-island-core-choice-buy").label, "Buy Shuffle");
    }

    // An offer with its own words for Not now and no choices has two pills;
    // Core's words are drawn as given, and the card closes when Core stops
    // asking.
    function test_a_core_offer_says_not_now_in_cores_words() {
        const fact = {id: "core:automations", generation: 2, kind: "core", state: "running",
            title: "Automations", line: "Open Firefox, Notes and Mail when you sign in?",
            detail: "You've started with these three times", actionText: "Yes, each time",
            asks: true, choices: [], dismissText: "No thanks", capabilities: {open: true, "not-now": true}};
        const surface = createSurface(640, [fact]);
        settle();
        const opened = openIsland(surface, "core");
        const answers = findChild(opened.contentItem, "ambient-island-core-answers");
        let pills = 0;
        for (let i = 0; i < answers.children.length; ++i)
            if (answers.children[i].visible && answers.children[i].label !== undefined) ++pills;
        compare(pills, 2);
        compare(findChild(opened.contentItem, "ambient-island-core-open").label, "Yes, each time");
        compare(findChild(opened.contentItem, "ambient-island-core-not-now").label, "No thanks");
        const invoked = spyOn(surface, "invokeRequested");
        const yes = findChild(opened.contentItem, "ambient-island-core-open");
        mouseClick(yes, yes.width / 2, yes.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][2], "open");

        const reopened = openIsland(surface, "core");
        const gone = spyOn(reopened, "closed");
        surface.activities = [];
        tryCompare(gone, "count", 1);
    }

    // Quick actions opens as Layouts does, an island from the band: each
    // action with what to type and a Try pill, those left out left out,
    // then Close. Try asks for Search with those words and closes it.
    function test_quick_actions_island() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = createTemporaryObject(islandComponent, testCase,
            {surface: createSurface(460, []), layouts: host, kind: "quickActions", quickLeftOut: ["bluetooth"],
             start: Qt.rect(40, 540, 44, 44), sideLeft: 0, sideRight: 460});
        verify(opened !== null);
        opened.show();
        tryVerify(() => opened.expanded);
        wait(360);
        verify(findChild(opened.contentItem, "ambient-island-quick-actions").visible);
        verify(!findChild(opened.contentItem, "ambient-island-layouts").visible);
        verify(!findChild(opened.contentItem, "ambient-island-kinds").visible);
        compare(findChild(opened.contentItem, "ambient-island-quick-actions-title-name").text, "Quick actions");
        for (const kind of ["reminder", "note", "keepAwake", "doNotDisturb"])
            verify(findChild(opened.contentItem, "ambient-island-quick-action-" + kind) !== null);
        verify(findChild(opened.contentItem, "ambient-island-quick-action-bluetooth") === null);
        compare(findChild(opened.contentItem, "ambient-island-quick-action-keepAwake-typed").text, "“keep awake 1h”");
        verify(!findChild(opened.contentItem, "ambient-island-quick-actions-none").visible);
        // It fits the room above the band, and scrolls where it does not.
        verify(opened.openHeight <= opened.openRoom);
        const closed = spyOn(opened, "closed");
        tap(findChild(opened.contentItem, "ambient-island-quick-action-keepAwake-try"));
        compare(host.calls[host.calls.length - 1], ["type", "keep awake 1h"]);
        tryCompare(closed, "count", 1);
    }

    // Layouts opens in place: its title and count, each saved layout drawn
    // small with its Open pill as a raised key, nothing about sign-in,
    // then Save what's open and Close. Open asks for that
    // layout and closes the island.
    function test_layouts_open_in_place() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = openLayouts(host);
        const list = findChild(opened.contentItem, "ambient-island-layouts");
        verify(list.visible);
        verify(!findChild(opened.contentItem, "ambient-island-layout-form").visible);
        verify(!findChild(opened.contentItem, "ambient-island-kinds").visible);
        compare(findChild(opened.contentItem, "ambient-island-layouts-title-name").text, "Layouts");
        compare(findChild(opened.contentItem, "ambient-island-layouts-title-after").text, " · 2 saved");
        verify(!findChild(opened.contentItem, "ambient-island-layouts-none").visible);
        verify(findChild(opened.contentItem, "ambient-island-layout-at-sign-in-1") === null);
        // One line each: its picture, its name, and its apps group by group,
        // a Stack named as one; the card stands above the band.
        verify(findChild(opened.contentItem, "ambient-island-layout-miniature-1").visible);
        compare(findChild(opened.contentItem, "ambient-island-layout-name-1").text, "Coding");
        compare(findChild(opened.contentItem, "ambient-island-layout-apps-1").text,
                "Stack of Ghostty, Claude · Zen · Stack of Mail, Notes, Files");
        verify(findChild(opened.contentItem, "ambient-island-layout-1").height <= 64);
        // The apps' names start under the layout's, with no icons before
        // them: the picture has those.
        const apps = findChild(opened.contentItem, "ambient-island-layout-apps-1");
        const named = findChild(opened.contentItem, "ambient-island-layout-name-1");
        compare(apps.mapToItem(null, 0, 0).x, named.mapToItem(null, 0, 0).x);
        compare(apps.width, named.width);
        // It stands 8 above the band, as the dock's sheets do.
        verify(Math.abs(opened.openY + opened.openHeight - (540 - 8)) < 1);
        const first = findChild(opened.contentItem, "ambient-island-layout-open-1");
        const second = findChild(opened.contentItem, "ambient-island-layout-open-2");
        compare(first.label, "Open");
        // One main button per sheet (Itasca 2.0): every row's Open is a
        // raised key, and Save what's open is the main one.
        verify(!first.filled);
        verify(!second.filled);
        for (const pill of [first, second]) {
            compare(pill.height, 32);
            compare(pill.radius, 16);
        }
        const save = findChild(opened.contentItem, "ambient-island-layouts-save");
        const close = findChild(opened.contentItem, "ambient-island-layouts-close");
        compare(save.label, "Save what's open");
        verify(save.filled);
        compare(close.label, "Close");
        compare(save.height, 40);

        const closed = spyOn(opened, "closed");
        tap(second);
        compare(host.calls.length, 1);
        compare(host.calls[0], ["open", "2"]);
        tryCompare(closed, "count", 1);
    }

    // A band reaching past the display's foot, as a panel tucked under
    // another surface does, still leaves the whole card on the display.
    function test_the_card_stays_on_the_display() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = createTemporaryObject(islandComponent, testCase,
            {surface: createSurface(460, []), layouts: host, kind: "layouts",
             start: Qt.rect(40, 700, 44, 44), sideLeft: 0, sideRight: 460, height: 600, width: 460});
        verify(opened !== null);
        opened.show();
        tryVerify(() => opened.expanded);
        verify(opened.openY + opened.openHeight <= opened.height - 8);
    }

    // A layout kept with its place is drawn as its displays, each window
    // where it sat as a share of its display.
    function test_a_layout_picture_draws_its_desk() {
        const host = createTemporaryObject(layoutsComponent, testCase, {layouts: [
            {id: "5", name: "Dev", atSignIn: false, groups: [
                {apps: ["settings"], names: ["Settings"], stack: false, display: "eDP-1", shown: true,
                 displayX: 0, displayY: 0, displayWidth: 1280, displayHeight: 800,
                 pictureX: 0, pictureY: 0, pictureWidth: 1, pictureHeight: 1},
                {apps: ["ferrite"], names: ["Ferrite"], icons: ["ferrite-icon"], stack: false, display: "DP-1", shown: true,
                 displayX: 1280, displayY: 0, displayWidth: 2194, displayHeight: 1463,
                 pictureX: 0.5, pictureY: 0, pictureWidth: 0.5, pictureHeight: 1}]}]});
        const opened = openLayouts(host);
        const picture = findChild(opened.contentItem, "ambient-island-layout-miniature-5");
        compare(picture.desk.length, 2);
        compare(picture.desk[0].name, "eDP-1");
        compare(picture.desk[1].windows.length, 1);
        compare(picture.desk[1].windows[0].icon, "ferrite-icon");
        compare(findChild(opened.contentItem, "ambient-island-layout-apps-5").text, "Settings · Ferrite");
    }

    // A row of windows that runs past a display is drawn as far as its edge;
    // with none in view, the display has a column for each group.
    function test_a_layout_picture_stays_on_its_displays() {
        const kept = (icon, x, shown) => ({apps: [icon], names: [icon], icons: [icon], stack: false,
            display: "DP-1", shown: shown, displayX: 0, displayY: 0, displayWidth: 2194, displayHeight: 1463,
            pictureX: x, pictureY: 0, pictureWidth: 0.5, pictureHeight: 1});
        const host = createTemporaryObject(layoutsComponent, testCase, {layouts: [
            {id: "6", name: "Row", atSignIn: false,
             groups: [kept("zen", 0, true), kept("mail", 0.7, true), kept("notes", 2.8, true)]},
            {id: "7", name: "Calls", atSignIn: false, groups: [kept("ghostty", 0, false), kept("kcalc", 2.8, true)]}]});
        const opened = openLayouts(host);
        const row = findChild(opened.contentItem, "ambient-island-layout-miniature-6").desk[0].windows;
        compare(row.map(w => w.icon), ["zen", "mail"]);
        fuzzyCompare(row[1].x + row[1].w, 1, 0.001);
        const calls = findChild(opened.contentItem, "ambient-island-layout-miniature-7").desk[0].windows;
        compare(calls.map(w => w.icon), ["ghostty", "kcalc"]);
        compare(calls.map(w => w.x), [0, 0.5]);
    }

    // With none saved, the island says how to make one.
    function test_layouts_with_none_saved() {
        const host = createTemporaryObject(layoutsComponent, testCase, {layouts: []});
        const opened = openLayouts(host);
        verify(findChild(opened.contentItem, "ambient-island-layouts-none").visible);
        verify(!findChild(opened.contentItem, "ambient-island-layouts-title-after").visible);
        verify(findChild(opened.contentItem, "ambient-island-layouts-save").visible);
    }

    // An island shown but not yet grown open still closes when sent away,
    // so none is left holding the widget's place and a card asked for next
    // can open; one never shown is left alone.
    function test_an_island_closes_before_it_grows() {
        const surface = createSurface(460, [media]);
        const unseen = createTemporaryObject(islandComponent, testCase,
            {surface: surface, kind: "layouts", start: Qt.rect(40, 540, 44, 44), sideLeft: 0, sideRight: 460});
        const quiet = spyOn(unseen, "closed");
        unseen.dismiss();
        wait(400);
        compare(quiet.count, 0);
        const shown = createTemporaryObject(islandComponent, testCase,
            {surface: surface, kind: "layouts", start: Qt.rect(40, 540, 44, 44), sideLeft: 0, sideRight: 460});
        const closed = spyOn(shown, "closed");
        shown.show();
        shown.dismiss();
        tryCompare(closed, "count", 1);
        verify(!shown.expanded);
        const gone = createTemporaryObject(islandComponent, testCase,
            {surface: surface, kind: "layouts", start: Qt.rect(40, 540, 44, 44), sideLeft: 0, sideRight: 460});
        const letGo = spyOn(gone, "closed");
        gone.show();
        tryVerify(() => gone.expanded);
        gone.letGo();
        compare(letGo.count, 1);
        verify(!gone.visible);
    }

    // A tap on a saved layout's row shows its own Remove, which goes to
    // Core; no layout has a sign-in switch.
    function test_a_saved_layouts_remove() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = openLayouts(host);
        const row = findChild(opened.contentItem, "ambient-island-layout-1");
        const remove = findChild(opened.contentItem, "ambient-island-layout-remove-1");
        verify(!remove.visible);
        verify(findChild(opened.contentItem, "ambient-island-layout-switch-1") === null);
        mouseClick(row, 20, 20);
        settle();
        verify(remove.visible);
        compare(remove.label, "Remove");
        tap(remove);
        compare(host.calls[0], ["remove", "1"]);
        verify(opened.expanded);
    }

    // With Shuffle's dock there, the chosen row offers Pin to dock before
    // Remove, then Unpin from dock once pinned; without it, no pin.
    function test_a_saved_layout_pins_to_the_dock() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        let opened = openLayouts(host);
        mouseClick(findChild(opened.contentItem, "ambient-island-layout-1"), 20, 20);
        settle();
        verify(!findChild(opened.contentItem, "ambient-island-layout-pin-1").visible);
        verify(findChild(opened.contentItem, "ambient-island-layout-remove-1").visible);

        host.dockPinsLayouts = true;
        settle();
        const pin = findChild(opened.contentItem, "ambient-island-layout-pin-1");
        verify(pin.visible);
        compare(pin.label, "Pin to dock");
        const remove = findChild(opened.contentItem, "ambient-island-layout-remove-1");
        verify(pin.x < remove.x || pin.y < remove.y);
        tap(pin);
        compare(host.calls[host.calls.length - 1], ["pin", "1", true]);
        compare(pin.label, "Unpin from dock");
        verify(opened.expanded);
        tap(pin);
        compare(host.calls[host.calls.length - 1], ["pin", "1", false]);
        compare(pin.label, "Pin to dock");
    }

    // Save what's open turns the island into the form: a name, what Core
    // reads as open, group by group with Remove, then Save and Not now; it
    // saves no layout to open at sign-in. Save needs a name and a group, and closes the island.
    function test_saving_whats_open() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = openLayouts(host);
        tap(findChild(opened.contentItem, "ambient-island-layouts-save"));
        settle();
        const form = findChild(opened.contentItem, "ambient-island-layout-form");
        verify(form.visible);
        verify(!findChild(opened.contentItem, "ambient-island-layouts").visible);
        compare(host.calls[0], ["read"]);
        compare(findChild(opened.contentItem, "ambient-island-layout-form-empty").text, "Looking at what's open…");

        host.currentLayout = {available: true, workspace: "d-1", workspaceName: "Work", groups: [
            {apps: ["ghostty", "claude"], names: ["Ghostty", "Claude"], stack: true},
            {apps: ["zen"], names: ["Zen"], stack: false},
            {apps: ["mail", "notes", "files"], names: ["Mail", "Notes", "Files"], stack: true},
            {apps: ["haruna"], names: ["Haruna"], stack: false, pane: true}]};
        settle();
        verify(!findChild(opened.contentItem, "ambient-island-layout-form-empty").visible);
        compare(findChild(opened.contentItem, "ambient-island-layout-form-where").text, " · what's open on Work");
        compare(findChild(opened.contentItem, "ambient-island-layout-group-title-0").text, "Stack");
        compare(findChild(opened.contentItem, "ambient-island-layout-group-line-0").text, "Ghostty, Claude");
        compare(findChild(opened.contentItem, "ambient-island-layout-group-title-1").text, "Zen");
        compare(findChild(opened.contentItem, "ambient-island-layout-group-line-1").text, "On its own");
        compare(findChild(opened.contentItem, "ambient-island-layout-group-line-3").text, "Side by side");
        verify(findChild(opened.contentItem, "ambient-island-layout-form-switch") === null);
        const save = findChild(opened.contentItem, "ambient-island-layout-form-save");
        compare(save.label, "Save");
        compare(findChild(opened.contentItem, "ambient-island-layout-form-not-now").label, "Not now");

        // Without a name, Save does nothing.
        tap(save);
        compare(host.calls.length, 1);
        verify(opened.expanded);

        tap(findChild(opened.contentItem, "ambient-island-layout-group-remove-2"));
        settle();
        verify(findChild(opened.contentItem, "ambient-island-layout-group-1").visible);
        verify(findChild(opened.contentItem, "ambient-island-layout-group-3") === null);
        const name = findChild(opened.contentItem, "ambient-island-layout-name");
        name.text = "Coding";
        const closed = spyOn(opened, "closed");
        tap(save);
        compare(host.calls.length, 2);
        compare(host.calls[1][0], "save");
        compare(host.calls[1][1], "Coding");
        compare(host.calls[1][2].length, 3);
        compare(host.calls[1][2][1].apps, ["zen"]);
        compare(host.calls[1][2][2].apps, ["haruna"]);
        compare(host.calls[1][3], false);
        tryCompare(closed, "count", 1);
    }

    // Not now leaves without saving; with nothing open, Save stays idle.
    function test_not_now_saves_nothing() {
        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = openLayouts(host);
        tap(findChild(opened.contentItem, "ambient-island-layouts-save"));
        settle();
        host.currentLayout = {available: false};
        settle();
        compare(findChild(opened.contentItem, "ambient-island-layout-form-empty").text,
            "Nothing open here to save. Arrange your apps, then come back.");
        findChild(opened.contentItem, "ambient-island-layout-name").text = "Coding";
        tap(findChild(opened.contentItem, "ambient-island-layout-form-save"));
        compare(host.calls.length, 1);
        verify(opened.expanded);
        const closed = spyOn(opened, "closed");
        tap(findChild(opened.contentItem, "ambient-island-layout-form-not-now"));
        compare(host.calls.length, 1);
        tryCompare(closed, "count", 1);
    }

    // A layout that opened without some of its apps says so once on Core's
    // island; a tap takes it away and opens Layouts.
    function test_a_layout_that_missed_says_which_app() {
        const missed = {id: "core:layout-missed", generation: 4, kind: "core", state: "running",
            icon: "view-grid", missed: ["Mail"], layout: "Coding", capabilities: {open: true}};
        const surface = createSurface(640, [missed]);
        settle();
        compare(findChild(surface, "ambient-core-name").text, "Mail didn't open");
        compare(findChild(surface, "ambient-core-detail").text, "The rest of Coding is in place");
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        const shape = island(surface, "core");
        mouseClick(shape, shape.width - 12, shape.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "core:layout-missed");
        compare(invoked.signalArguments[0][2], "open");
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], "layouts");

        surface.activities = [Object.assign({}, missed, {missed: ["Mail", "Notes"], layout: ""})];
        compare(findChild(surface, "ambient-core-name").text, "Mail and Notes didn't open");
        compare(findChild(surface, "ambient-core-detail").text, "The rest is in place");
        surface.activities = [Object.assign({}, missed, {missed: ["Mail", "Notes", "Files"]})];
        compare(findChild(surface, "ambient-core-name").text, "Mail and 2 more didn't open");
    }

    // What a layout brought from other workspaces: how many, for which layout,
    // and Put back, the one thing on it that acts.
    function test_what_a_layout_moved_can_be_put_back() {
        const moved = {id: "moved:t1", generation: 6, kind: "moved", state: "running", count: 3, name: "",
            layout: "Work", capabilities: {back: true}};
        const surface = createSurface(640, [moved]);
        settle();
        const shape = island(surface, "moved");
        verify(shape.visible);
        compare(findChild(surface, "ambient-moved-name").text, "Moved 3 windows here");
        compare(findChild(surface, "ambient-moved-detail").text, "For the Work layout");
        const back = findChild(surface, "ambient-moved-back");
        verify(back.visible);
        compare(back.Accessible.name, "Put back 3 windows");
        compare(back.Accessible.description, "Returns them to where they were. The Work layout stays open.");
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(shape, 14, shape.height / 2);
        compare(invoked.count, 0);
        compare(opens.count, 0);
        mouseClick(back, back.width / 2, back.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "moved:t1");
        compare(invoked.signalArguments[0][1], 6);
        compare(invoked.signalArguments[0][2], "back");

        surface.activities = [Object.assign({}, moved, {count: 1, name: "Claude"})];
        compare(findChild(surface, "ambient-moved-name").text, "Moved Claude here");
        compare(back.Accessible.name, "Put back Claude");
        compare(back.Accessible.description, "Returns it to where it was. The Work layout stays open.");
        // A name that does not fit whole gives way to the count, and only a
        // layout's name is cut; both are spoken whole.
        const app = "Good Input Office Presentation Designer Professional";
        const layout = "Monday morning invoices and the quarterly report";
        surface.activities = [Object.assign({}, moved, {count: 1, name: app, layout: layout})];
        settle();
        compare(findChild(surface, "ambient-moved-name").text, "Moved 1 window here");
        verify(!findChild(surface, "ambient-moved-name").truncated);
        const detail = findChild(surface, "ambient-moved-detail");
        verify(/^For the Mon.*… layout$/.test(detail.text), detail.text);
        verify(!detail.truncated);
        compare(back.Accessible.name, "Put back " + app);
        verify(back.Accessible.description.indexOf(layout) > 0);
        surface.activities = [Object.assign({}, moved, {layout: ""})];
        verify(!findChild(surface, "ambient-moved-detail").visible);
        compare(back.Accessible.description, "Returns them to where they were.");
    }

    // With no room for it, what a layout moved folds to a count. Pointed at,
    // it says what it is, and the Layouts card it opens leads with the
    // message and Put back until they can no longer go back.
    function test_what_a_layout_moved_leads_the_layouts_card() {
        const moved = {id: "moved:t1", generation: 6, kind: "moved", state: "running", count: 4, name: "",
            layout: "Work", capabilities: {back: true}};
        const surface = createSurface(48, [moved]);
        settle();
        const fold = bubble(surface);
        verify(fold.visible);
        verify(!island(surface, "moved").visible);
        verify(!surface.movedHinted);
        mouseMove(fold, fold.width / 2, fold.height / 2);
        tryVerify(() => surface.movedHinted);
        compare(surface.movedWhole, "Moved 4 windows here");
        compare(surface.movedDetailWhole, "For the Work layout");
        const opens = spyOn(surface, "openRequested");
        mouseClick(fold, fold.width / 2, fold.height / 2);
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], "layouts");

        const host = createTemporaryObject(layoutsComponent, testCase);
        const opened = openLayouts(host, surface);
        const lead = findChild(opened.contentItem, "ambient-island-moved");
        const title = findChild(opened.contentItem, "ambient-island-layouts-title");
        verify(lead.visible);
        verify(lead.mapToItem(null, 0, 0).y < title.mapToItem(null, 0, 0).y);
        compare(findChild(opened.contentItem, "ambient-island-moved-name").text, "Moved 4 windows here");
        compare(findChild(opened.contentItem, "ambient-island-moved-detail").text, "For the Work layout");
        const back = findChild(opened.contentItem, "ambient-island-moved-back");
        compare(back.label, "Put back");
        compare(back.Accessible.name, "Put back 4 windows");
        // Gone from what there is, it goes from the card, and Layouts stays.
        surface.activities = [];
        tryVerify(() => !lead.visible);
        verify(title.visible);
        verify(opened.expanded);
        // Not shown in this band, it still leads the card.
        surface.everything = [moved];
        tryVerify(() => lead.visible);
        wait(360);
        const invoked = spyOn(surface, "invokeRequested");
        tap(back);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "moved:t1");
        compare(invoked.signalArguments[0][1], 6);
        compare(invoked.signalArguments[0][2], "back");
        tryVerify(() => !opened.expanded);
    }

    // The quick note's island: a dot with a plus that opens the quick note,
    // and the pinned note beside it, its colour's bead and first words, which
    // opens that note. Narrow, the pinned note goes first.
    function test_the_quick_note_island() {
        const door = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        const pinned = {id: "note", generation: 2, kind: "note", state: "running", capabilities: {},
            noteId: "n1", title: "Milk, eggs, bread", colourHex: "#F5C542"};
        const surface = createSurface(460, [door]);
        settle();
        const shape = island(surface, "note");
        verify(shape.visible);
        compare(shown(surface, "note"), ["dot"]);
        compare(shape.Accessible.name, "New quick note");
        const dot = findChild(surface, "ambient-note-dot");
        verify(dot.visible);
        verify(shape.height >= 44 && carrier(surface, "note").width >= 44);
        const drawers = spyOn(surface, "drawerRequested");
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(dot, dot.width / 2, dot.height / 2);
        compare(drawers.count, 1);
        compare(drawers.signalArguments[0][0], "note");
        compare(opens.count, 0);
        // Where the notes application offers its quick note too, the +
        // opens the application's own large card, not one grown in place.
        surface.noteCard = true;
        mouseClick(dot, dot.width / 2, dot.height / 2);
        compare(drawers.count, 2);
        compare(drawers.signalArguments[1][0], "note");
        compare(opens.count, 0);
        surface.noteCard = false;

        surface.activities = [pinned];
        settle();
        compare(shown(surface, "note"), ["dot", "pinned"]);
        const note = findChild(surface, "ambient-note-pinned");
        verify(note.visible);
        verify(note.width >= 44 && note.height >= 44);
        verify(leftOf(surface, note) >= rightOf(surface, dot));
        verify(Qt.colorEqual(findChild(surface, "ambient-note-bead").color, "#F5C542"));
        compare(findChild(surface, "ambient-note-title").text, "Milk, eggs, bread");
        compare(note.Accessible.name, "Pinned note: Milk, eggs, bread");
        mouseClick(note, note.width / 2, note.height / 2);
        compare(drawers.count, 3);
        compare(drawers.signalArguments[2][0], "note:n1");
        mouseClick(dot, dot.width / 2, dot.height / 2);
        compare(drawers.count, 4);
        compare(drawers.signalArguments[3][0], "note");

        // It stays: a drag does not carry it, and nothing sets it aside.
        const at = slowDrag(surface, "note", -120);
        compare(carrier(surface, "note").peel, 0);
        verify(!carrier(surface, "note").peeling);
        mouseRelease(surface, at.x - 120, at.y);
        settle();
        verify(island(surface, "note").visible);
        surface.setAside("note");
        compare(invoked.count, 0);

        // It stands first, and beside other islands, narrow, it keeps its dot
        // and lets the pinned note go.
        surface.activities = [media, pinned];
        settle();
        verify(rightOf(surface, island(surface, "note")) <= leftOf(surface, island(surface, "media")));
        surface.width = 300;
        settle();
        compare(shown(surface, "note"), ["dot"]);
        verify(shown(surface, "media").length > 1);
    }

    // Layouts' island: a disc that opens Layouts in place, where each saved
    // layout is one tap; no layout's name stands beside it. It stays, after
    // the quick note's island, where its disc joins the note's buttons.
    function test_the_layouts_island() {
        const door = {id: "layouts", generation: 1, kind: "layouts", state: "running", capabilities: {}};
        const surface = createSurface(460, [door]);
        settle();
        const shape = island(surface, "layouts");
        verify(shape.visible);
        compare(shown(surface, "layouts"), ["disc"]);
        compare(shape.Accessible.name, "Layouts, open");
        compare(findChild(surface, "ambient-layouts-last"), null);
        const disc = findChild(surface, "ambient-layouts-disc");
        verify(disc.visible);
        verify(shape.height >= 44 && carrier(surface, "layouts").width >= 44);
        const opens = spyOn(surface, "openRequested");
        mouseClick(disc, disc.width / 2, disc.height / 2);
        compare(opens.count, 1);
        compare(opens.signalArguments[0][0], "layouts");

        // A door still carrying a layout's name, as an older Search sends,
        // shows the disc alone.
        surface.activities = [{id: "layouts", generation: 2, kind: "layouts", state: "running", capabilities: {},
            layoutId: "3", title: "Coding"}];
        settle();
        compare(shown(surface, "layouts"), ["disc"]);

        // It stays: a drag does not carry it, and nothing sets it aside.
        const at = slowDrag(surface, "layouts", -120);
        compare(carrier(surface, "layouts").peel, 0);
        mouseRelease(surface, at.x - 120, at.y);
        settle();
        verify(island(surface, "layouts").visible);

        // Beside the quick note's island, its disc joins the note's button as
        // one row of actions, and has no island of its own.
        const note = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        surface.activities = [media, door, note];
        settle();
        compare(shown(surface, "note"), ["dot", "door"]);
        compare(shown(surface, "layouts") || [], []);
        const beside = findChild(surface, "ambient-note-layouts");
        verify(beside.visible);
        verify(beside.height >= 44);
        // The two discs island-sized, a dock's step apart.
        const plus = findChild(surface, "ambient-note-dot");
        const panels = beside.children[0];
        compare(panels.width, plus.width);
        // Layouts' disc first, then the +.
        compare(Math.round(leftOf(surface, plus) - rightOf(surface, panels)), 8);
        // As Shuffle's bar sets the islands: from the start of the band.
        surface.align = "start";
        settle();
        const panelsAt = leftOf(surface, panels);
        // The note's own window dot comes after both, so Layouts' disc stays
        // where it was.
        surface.activities = [media, door, {id: "note", generation: 3, kind: "note", state: "running",
            capabilities: {windowNotes: true}, windowCount: 1, windowColourHex: "#F2D98A", windowShown: false}];
        settle();
        const own = findChild(surface, "ambient-note-window");
        verify(own.visible);
        compare(Math.round(leftOf(surface, plus) - rightOf(surface, panels)), 8);
        verify(leftOf(surface, own) >= rightOf(surface, plus.parent) - 0.5);
        compare(leftOf(surface, panels), panelsAt);
        surface.activities = [media, door, note];
        settle();
        verify(rightOf(surface, island(surface, "note")) <= leftOf(surface, island(surface, "media")));
        const fromNote = spyOn(surface, "openRequested");
        mouseClick(beside, beside.width / 2, beside.height / 2);
        compare(fromNote.count, 1);
        compare(fromNote.signalArguments[0][0], "layouts");
        // Short of room, the buttons stay together whatever goes.
        surface.width = 300;
        settle();
        compare(shown(surface, "note"), ["dot", "door"]);
    }

    // Show desktop's island: a disc that shows the desktop and, lit while it
    // does, brings the windows back. It stands after the doors at their own
    // step, never moves for what comes and goes, and stays.
    function test_the_show_desktop_island() {
        const hidden = {id: "desktop", generation: 1, kind: "desktop", state: "hidden", capabilities: {toggle: true}};
        const surface = createSurface(460, [hidden]);
        settle();
        const shape = island(surface, "desktop");
        verify(shape.visible);
        compare(shown(surface, "desktop"), ["disc"]);
        compare(shape.Accessible.name, "Show desktop");
        const disc = findChild(surface, "ambient-desktop-disc");
        verify(disc.visible);
        verify(shape.height >= 44 && carrier(surface, "desktop").width >= 44);
        const face = findChild(surface, "ambient-desktop-face");
        const unlit = String(face.fill);
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(disc, disc.width / 2, disc.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "desktop");
        compare(invoked.signalArguments[0][2], "toggle");
        compare(opens.count, 0);

        // While the desktop shows, the disc is lit and says what a tap does.
        surface.activities = [{id: "desktop", generation: 2, kind: "desktop", state: "showing", capabilities: {toggle: true}}];
        settle();
        verify(String(face.fill) !== unlit);
        compare(island(surface, "desktop").Accessible.name, "Bring the windows back");

        // It stays: a drag does not carry it, and nothing sets it aside.
        const at = slowDrag(surface, "desktop", -120);
        compare(carrier(surface, "desktop").peel, 0);
        mouseRelease(surface, at.x - 120, at.y);
        settle();
        verify(island(surface, "desktop").visible);

        // Beside the quick note's island its disc joins the note's buttons,
        // before the + at the dock's step, and has no island of its own; the
        // window's notes and what comes and goes never move it.
        const note = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        surface.align = "start";
        surface.activities = [note, hidden];
        settle();
        compare(shown(surface, "note"), ["dot", "desktop"]);
        compare(shown(surface, "desktop") || [], []);
        const plus = findChild(surface, "ambient-note-dot");
        const beside = findChild(surface, "ambient-note-desktop-disc");
        verify(beside.visible);
        verify(findChild(surface, "ambient-note-desktop").height >= 44);
        compare(beside.width, plus.width);
        compare(Math.round(leftOf(surface, plus) - rightOf(surface, beside)), 8);
        const besideAt = leftOf(surface, beside);
        surface.activities = [{id: "note", generation: 2, kind: "note", state: "running",
            capabilities: {windowNotes: true}, windowCount: 1, windowColourHex: "#F2D98A", windowShown: false}, hidden, media];
        settle();
        compare(leftOf(surface, beside), besideAt);
        verify(leftOf(surface, findChild(surface, "ambient-note-window")) >= rightOf(surface, plus) - 0.5);
        const fromNote = spyOn(surface, "invokeRequested");
        mouseClick(beside, beside.width / 2, beside.height / 2);
        compare(fromNote.count, 1);
        compare(fromNote.signalArguments[0][2], "toggle");
        // Short of room, the buttons stay together whatever goes.
        surface.width = 300;
        settle();
        verify(shown(surface, "note").indexOf("desktop") >= 0);
    }

    function test_the_doors_follow_the_order_set() {
        const layouts = {id: "layouts", generation: 1, kind: "layouts", state: "running", capabilities: {}};
        const desktop = {id: "desktop", generation: 1, kind: "desktop", state: "hidden", capabilities: {toggle: true}};
        const note = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        const surface = createSurface(460, [layouts, desktop, note]);
        surface.align = "start";
        settle();
        const panels = findChild(surface, "ambient-note-layouts");
        const shows = findChild(surface, "ambient-note-desktop");
        const plus = findChild(surface, "ambient-note-dot");
        // Layouts first by default, Show desktop next, the note's + last.
        verify(rightOf(surface, panels) <= leftOf(surface, shows) + 0.5);
        verify(rightOf(surface, shows) <= leftOf(surface, plus) + 0.5);
        // Set the other way round, Show desktop leads; the + stays last.
        surface.doorOrder = "desktop,layouts";
        settle();
        verify(rightOf(surface, shows) <= leftOf(surface, panels) + 0.5);
        verify(rightOf(surface, panels) <= leftOf(surface, plus) + 0.5);
        // Apart from the note, their own islands follow the same order.
        surface.activities = [layouts, desktop];
        settle();
        verify(rightOf(surface, island(surface, "desktop")) <= leftOf(surface, island(surface, "layouts")) + 0.5);
    }

    // The window in use's notes join the island as Gooseberry's dot, with
    // their count, among its buttons before the pinned note; ringed while they are up, and a
    // tap asks for them either way. Narrow, the pinned note goes first.
    function test_the_window_notes_on_the_quick_note_island() {
        const pinned = {id: "note", generation: 2, kind: "note", state: "running", capabilities: {},
            noteId: "n1", title: "Milk", colourHex: "#F5C542"};
        const away = {id: "note", generation: 3, kind: "note", state: "running",
            capabilities: {windowNotes: true}, noteId: "n1", title: "Milk", colourHex: "#F5C542",
            windowCount: 2, windowColourHex: "#7FB8F0", windowShown: false};
        const surface = createSurface(460, [pinned]);
        settle();
        compare(shown(surface, "note"), ["dot", "pinned"]);
        verify(!findChild(surface, "ambient-note-window").visible);

        surface.activities = [away];
        settle();
        compare(shown(surface, "note"), ["dot", "window", "pinned"]);
        const button = findChild(surface, "ambient-note-window");
        verify(button.visible);
        verify(button.width >= 32 && button.height >= 44);
        // A button, it stands with the + before the pinned note's words.
        verify(rightOf(surface, button) <= leftOf(surface, findChild(surface, "ambient-note-pinned")));
        const dot = findChild(surface, "ambient-note-window-dot");
        compare(dot.width, 18);
        verify(Qt.colorEqual(dot.color, "#7FB8F0"));
        compare(findChild(surface, "ambient-note-window-ring").opacity, 0);
        compare(button.Accessible.name, "Show the 2 notes");
        const invoked = spyOn(surface, "invokeRequested");
        mouseClick(button, button.width / 2, button.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][2], "windowNotes");

        surface.activities = [Object.assign({}, away, {windowShown: true})];
        settle();
        tryCompare(findChild(surface, "ambient-note-window-ring"), "opacity", 1);
        compare(findChild(surface, "ambient-note-window").Accessible.name, "Put away the 2 notes");

        surface.width = 130;
        settle();
        compare(shown(surface, "note"), ["dot", "window"]);
    }

    // The quick note's island on a light style takes the style's ink.
    function test_the_quick_note_island_on_a_light_style() {
        const pinned = {id: "note", generation: 2, kind: "note", state: "running", capabilities: {},
            noteId: "n1", title: "Milk", colourHex: "#F5C542"};
        const surface = createSurface(460, [pinned]);
        settle();
        colors(surface).theme = darkStyle;
        // Itasca 2.0: the dot is a raised key, the style's own key colour.
        const dot = findChild(surface, "ambient-note-dot-face");
        tryVerify(() => Qt.colorEqual(dot.fill, "#2A2A2A"));
        colors(surface).theme = lightStyle;
        tryVerify(() => Qt.colorEqual(dot.fill, "#FFFFFF"));
        verify(Qt.colorEqual(findChild(surface, "ambient-note-title").color, "#102729"));
        verify(Qt.colorEqual(findChild(surface, "ambient-note-bead").color, "#F5C542"));
    }

    // An application waiting on the person shows its icon, its name and its
    // dialog's question; a tap anywhere on it brings it forward and opens
    // nothing, and narrow, it keeps its icon longest, then its name.
    function test_a_waiting_application_comes_forward() {
        const waiting = {id: "waiting:w1", generation: 6, kind: "waiting", state: "running",
            title: "Kate", icon: "kate", question: "Save changes to the letter?", capabilities: {raise: true}};
        const surface = createSurface(460, [waiting]);
        settle();
        const shape = island(surface, "waiting");
        verify(shape.visible);
        compare(shown(surface, "waiting"), ["icon", "name", "question"]);
        compare(findChild(surface, "ambient-waiting-icon").source, "kate");
        compare(findChild(surface, "ambient-waiting-name").text, "Kate");
        compare(findChild(surface, "ambient-waiting-question").text, "Save changes to the letter?");
        verify(rightOf(surface, findChild(surface, "ambient-waiting-icon"))
            <= leftOf(surface, findChild(surface, "ambient-waiting-name")) + 1);
        const invoked = spyOn(surface, "invokeRequested");
        const opens = spyOn(surface, "openRequested");
        mouseClick(shape, shape.width - 12, shape.height / 2);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "waiting:w1");
        compare(invoked.signalArguments[0][1], 6);
        compare(invoked.signalArguments[0][2], "raise");
        compare(opens.count, 0);
        // Its question goes first, then its name; the icon stays.
        surface.width = 120;
        settle();
        compare(shown(surface, "waiting"), ["icon", "name"]);
        surface.width = 60;
        settle();
        compare(shown(surface, "waiting"), ["icon"]);
        // With no question to read, it says that the application waits, so
        // it never reads as a second copy of the application's icon.
        const plain = createSurface(460, [Object.assign({}, waiting, {question: ""})]);
        settle();
        compare(shown(plain, "waiting"), ["icon", "name", "question"]);
        compare(findChild(plain, "ambient-waiting-question").text, "Waiting for you");
    }

    // Beside music, a waiting application has the room first, and what does
    // not fit folds into the bubble, whose tap brings the newest waiting
    // application forward.
    function test_a_waiting_application_beside_media() {
        const waiting = {id: "waiting:w2", generation: 7, kind: "waiting", state: "running",
            title: "Firefox", icon: "firefox", question: "Leave page?", capabilities: {raise: true}};
        const surface = createSurface(460, [media, waiting]);
        settle();
        compare(surface.bandKinds, ["media", "waiting"]);
        verify(shown(surface, "waiting").indexOf("name") >= 0);
        const narrow = createSurface(100, [media, waiting]);
        settle();
        compare(narrow.folded, ["media"]);
        compare(shown(narrow, "waiting"), ["icon"]);
        const second = Object.assign({}, waiting, {id: "waiting:w3", generation: 9, title: "Kate", icon: "kate"});
        const folded = createSurface(48, [media, waiting, second]);
        settle();
        verify(folded.folded.indexOf("waiting") >= 0);
        const invoked = spyOn(folded, "invokeRequested");
        mouseClick(bubble(folded));
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "waiting:w3");
        compare(invoked.signalArguments[0][2], "raise");
    }

    // A transfer that ends keeps its place in the band.
    function test_an_ended_transfer_keeps_its_place() {
        const surface = createSurface(460, [transfer]);
        surface.activities = [transfer, media];
        settle();
        const done = Object.assign({}, transfer, {state: "finished", description: "Arrived in Downloads",
            capabilities: {showInFiles: true}});
        surface.activities = [done, media];
        settle();
        verify(!island(surface, "transfer").visible);
        verify(rightOf(surface, island(surface, "arrived")) <= leftOf(surface, island(surface, "media")));
    }

    function openIsland(surface, kind) {
        const opened = createTemporaryObject(islandComponent, testCase,
            {surface: surface, kind: kind, start: Qt.rect(40, 540, 392, 44), sideLeft: 0, sideRight: 460});
        verify(opened !== null);
        opened.show();
        tryVerify(() => opened.expanded);
        wait(360);
        return opened;
    }

    function test_open_island_grows_from_its_place() {
        const surface = createSurface(405, [media, otherMedia]);
        const opened = openIsland(surface, "media");
        const card = findChild(opened.contentItem, "ambient-island-open");
        fuzzyCompare(card.y + card.height, 584, 0.5);
        verify(card.height > 200);
        verify(card.x >= 0 && card.x + card.width <= 460);
        const closed = spyOn(opened, "closed");
        opened.dismiss();
        tryCompare(closed, "count", 1);
        fuzzyCompare(card.height, 44, 0.5);
    }

    function test_open_music_moves_and_raises() {
        const surface = createSurface(405, [media, otherMedia]);
        const opened = openIsland(surface, "media");
        const invoked = spyOn(surface, "invokeRequested");
        const seek = findChild(opened.contentItem, "ambient-island-seek");
        verify(seek.visible && seek.movable);
        mousePress(seek, seek.width / 2, 14);
        mouseMove(seek, seek.width * 0.75, 14);
        mouseRelease(seek, seek.width * 0.75, 14);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][2], "seekTo");
        fuzzyCompare(invoked.signalArguments[0][3], 135000000, 1000000);
        // Focused, the track moves five seconds with the arrows.
        opened.requestActivate();
        tryVerify(() => opened.active);
        seek.forceActiveFocus();
        verify(seek.activeFocus);
        const before = seek.positionUs;
        keyClick(Qt.Key_Right);
        compare(invoked.count, 2);
        compare(invoked.signalArguments[1][2], "seekTo");
        fuzzyCompare(invoked.signalArguments[1][3], before + 5000000, 1000000);
        // Back and forward ten seconds have left the island.
        compare(findChild(opened.contentItem, "ambient-island-seek-back"), null);
        compare(findChild(opened.contentItem, "ambient-island-seek-forward"), null);
        // The other player waits here, and plays from its own row.
        compare(surface.otherPlayers.length, 1);
        const otherToggle = findChild(opened.contentItem, "ambient-island-other-toggle-media-2");
        verify(otherToggle.visible);
        mouseClick(otherToggle, otherToggle.width / 2, otherToggle.height / 2);
        compare(invoked.signalArguments[2][0], "media-2");
        compare(invoked.signalArguments[2][2], "play");
        verify(opened.expanded);
        const raise = findChild(opened.contentItem, "ambient-island-raise");
        verify(raise.visible);
        mouseClick(raise, raise.width / 2, raise.height / 2);
        compare(invoked.signalArguments[3][2], "raise");
        tryVerify(() => !opened.expanded);
    }

    function test_open_music_without_capabilities_offers_none() {
        const plain = Object.assign({}, media, {capabilities: {play: true, pause: true}});
        const surface = createSurface(405, [plain]);
        const opened = openIsland(surface, "media");
        verify(!findChild(opened.contentItem, "ambient-island-seek").movable);
        verify(!findChild(opened.contentItem, "ambient-island-raise").visible);
    }

    function test_open_transfers_list_each_with_its_own_actions() {
        const surface = createSurface(405, [transfer, secondTransfer, unknownFile]);
        const opened = openIsland(surface, "transfer");
        verify(findChild(opened.contentItem, "ambient-island-transfer-transfer-1").visible);
        verify(findChild(opened.contentItem, "ambient-island-transfer-transfer-2").visible);
        verify(findChild(opened.contentItem, "ambient-island-transfer-file-1").visible);
        verify(!findChild(opened.contentItem, "ambient-island-cancel-file-1").visible);
        const invoked = spyOn(surface, "invokeRequested");
        const cancel = findChild(opened.contentItem, "ambient-island-cancel-transfer-2");
        mouseClick(cancel, cancel.width / 2, cancel.height / 2);
        compare(invoked.signalArguments[0][0], "transfer-2");
        compare(invoked.signalArguments[0][2], "cancel");
        const show = findChild(opened.contentItem, "ambient-island-show-file-1");
        verify(show.visible);
        mouseClick(show, show.width / 2, show.height / 2);
        compare(invoked.signalArguments[1][0], "file-1");
        compare(invoked.signalArguments[1][2], "showInFiles");
    }

    // A list longer than the room above the band scrolls inside the card,
    // which stays on the display.
    function test_open_transfers_scroll_when_long() {
        const many = [];
        for (let i = 0; i < 20; ++i)
            many.push(Object.assign({}, transfer, {id: "transfer-many-" + i, title: "File " + i}));
        const surface = createSurface(405, many);
        const opened = openIsland(surface, "transfer");
        const card = findChild(opened.contentItem, "ambient-island-open");
        const scroller = findChild(opened.contentItem, "ambient-island-scroll");
        verify(card.y >= 0);
        fuzzyCompare(card.y + card.height, 584, 0.5);
        verify(scroller.interactive);
        scroller.contentY = scroller.contentHeight - scroller.height;
        const last = findChild(opened.contentItem, "ambient-island-transfer-transfer-many-19");
        const bottom = last.mapToItem(card, 0, last.height).y;
        verify(bottom <= card.height + 0.5);
        verify(bottom > 0);
    }

    // A transfer keeps its row in the open island as its progress moves: a
    // row made again for each update draws its ring from blank, and strobes.
    function test_open_transfer_keeps_its_row_as_progress_moves() {
        const surface = createSurface(405, [transfer, secondTransfer]);
        const opened = openIsland(surface, "transfer");
        const row = findChild(opened.contentItem, "ambient-island-transfer-transfer-1");
        verify(row !== null);
        for (let step = 1; step <= 3; ++step) {
            surface.activities = [Object.assign({}, transfer, {progress: 0.68 + step * 0.05}), secondTransfer];
            wait(0);
            verify(findChild(opened.contentItem, "ambient-island-transfer-transfer-1") === row);
        }
        fuzzyCompare(row.modelData.progress, 0.83, 0.001);
    }

    // The open island lists ended transfers with the rest, arrivals keeping
    // Show in Files.
    function test_open_island_lists_what_ended() {
        const surface = createSurface(405, [arrived]);
        const opened = openIsland(surface, "transfer");
        const show = findChild(opened.contentItem, "ambient-island-show-job:7");
        verify(show !== null && show.visible);
        verify(!findChild(opened.contentItem, "ambient-island-cancel-job:7").visible);
    }

    // A sideways drag, measured against the band, which does not move.
    function centreOf(surface, kind) {
        const shape = island(surface, kind);
        return {x: leftOf(surface, shape) + shape.width / 2, y: shape.mapToItem(surface, 0, shape.height / 2).y};
    }
    function slowDrag(surface, kind, dx) {
        const at = centreOf(surface, kind);
        mousePress(surface, at.x, at.y);
        const steps = Math.ceil(Math.abs(dx) / 16);
        for (let step = 1; step <= steps; ++step) {
            mouseMove(surface, at.x + dx * step / steps, at.y);
            wait(40);
        }
        return at;
    }

    // A slow sideways drag sheds the island's details as a narrower band
    // would, keeping play or pause; let go early and it springs back whole,
    // with nothing set aside.
    function test_slow_drag_sheds_then_springs_back() {
        const surface = createSurface(405, [media]);
        settle();
        verify(findChild(surface, "ambient-media-title").visible);
        const invoked = spyOn(surface, "invokeRequested");
        const at = slowDrag(surface, "media", -160);
        verify(surface.clip); // leaves through its own edge, not over its neighbours
        // It sheds in its own order: the skips before the title.
        verify(!findChild(surface, "ambient-media-previous").visible);
        verify(findChild(surface, "ambient-media-title").visible);
        for (let step = 1; step <= 5; ++step) { mouseMove(surface, at.x - 160 - step * 16, at.y); wait(40); }
        verify(!findChild(surface, "ambient-media-title").visible);
        verify(findChild(surface, "ambient-media-toggle").visible);
        verify(Math.abs(carrier(surface, "media").peel) < carrier(surface, "media").peelAll);
        mouseRelease(surface, at.x - 240, at.y);
        tryCompare(carrier(surface, "media"), "peel", 0);
        compare(invoked.count, 0);
        settle();
        verify(findChild(surface, "ambient-media-title").visible);
        tryVerify(() => !surface.clip); // at rest, its focus ring and press may reach past
    }

    // An island pops up into its place, a touch past its size and back, and
    // pops down where it stands before its neighbour moves over.
    function test_island_pops_up_and_down() {
        const surface = createSurface(460, [transfer]);
        settle();
        surface.activities = [transfer, media];
        const music = island(surface, "media");
        tryVerify(() => music.scale > 1.001, 1000);
        settle();
        compare(music.scale, 1);
        surface.activities = [transfer];
        // While it pops down, it keeps its room in the band.
        wait(60);
        compare(carrier(surface, "media").presence, 1);
        tryVerify(() => !music.visible, 1000);
        settle();
        fuzzyCompare(centreOf(surface, "transfer").x, surface.width / 2, 1);
    }

    // Let go past its least, the island fades where it was let go rather than
    // travelling on.
    function test_set_aside_fades_where_let_go() {
        const surface = createSurface(460, [media, transfer]);
        settle();
        const music = carrier(surface, "media");
        const at = slowDrag(surface, "media", -(music.peelAll + 20));
        const held = music.peel;
        mouseRelease(surface, at.x - music.peelAll - 20, at.y);
        tryVerify(() => music.fade < 1, 1000);
        fuzzyCompare(music.peel, held, 1);
        tryCompare(music, "peel", 0);
        verify(!island(surface, "media").visible);
    }

    // Peeled past its least, the island goes aside: the player it shows, and
    // only that; its neighbour holds its place while it is carried.
    function test_drag_past_its_least_sets_it_aside() {
        const surface = createSurface(460, [media, transfer]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const neighbour = island(surface, "transfer");
        const standing = leftOf(surface, neighbour);
        const music = carrier(surface, "media");
        const at = slowDrag(surface, "media", -(music.peelAll + 20));
        fuzzyCompare(leftOf(surface, neighbour), standing, 0.5);
        mouseRelease(surface, at.x - music.peelAll - 20, at.y);
        tryCompare(invoked, "count", 1);
        compare(invoked.signalArguments[0][0], "media-1");
        compare(invoked.signalArguments[0][2], "setAside");
        tryCompare(music, "peel", 0);
        // Gone aside, it does not come back while its activity leaves, and
        // its neighbour takes the room.
        verify(!island(surface, "media").visible);
        surface.activities = [transfer];
        settle();
        verify(!island(surface, "media").visible);
        fuzzyCompare(centreOf(surface, "transfer").x, surface.width / 2, 1);
    }

    // A quick flick by touch sets aside what the island shows: every transfer.
    function test_flick_by_touch_sets_it_aside() {
        const surface = createSurface(405, [transfer, secondTransfer]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const at = centreOf(surface, "transfer");
        const touch = touchEvent(surface);
        touch.press(0, surface, at.x, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x + 30, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x + 70, at.y).commit();
        wait(16);
        touch.release(0, surface, at.x + 70, at.y).commit();
        tryCompare(invoked, "count", 2);
        compare(invoked.signalArguments[0][2], "setAside");
        compare(invoked.signalArguments[1][2], "setAside");
        compare([invoked.signalArguments[0][0], invoked.signalArguments[1][0]].sort(), ["transfer-1", "transfer-2"]);
    }

    // Flicking an arrival away files it now.
    function test_flicking_an_arrival_files_it() {
        const surface = createSurface(405, [media, arrived]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const at = centreOf(surface, "arrived");
        const touch = touchEvent(surface);
        touch.press(0, surface, at.x, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x + 30, at.y).commit();
        wait(16);
        touch.move(0, surface, at.x + 70, at.y).commit();
        wait(16);
        touch.release(0, surface, at.x + 70, at.y).commit();
        tryCompare(invoked, "count", 1);
        compare(invoked.signalArguments[0][0], "job:7");
        compare(invoked.signalArguments[0][2], "setAside");
    }

    // A drag that starts on play or pause is the island's: it does not press.
    function test_drag_from_a_control_does_not_press_it() {
        const surface = createSurface(405, [media]);
        settle();
        const invoked = spyOn(surface, "invokeRequested");
        const toggle = findChild(surface, "ambient-media-toggle");
        const at = toggle.mapToItem(surface, toggle.width / 2, toggle.height / 2);
        mousePress(surface, at.x, at.y);
        for (let step = 1; step <= 4; ++step) { mouseMove(surface, at.x + step * 12, at.y); wait(40); }
        mouseRelease(surface, at.x + 48, at.y);
        tryCompare(carrier(surface, "media"), "peel", 0);
        compare(invoked.count, 0);
    }

    function test_open_island_moves_between_kinds_and_closes_outside() {
        const surface = createSurface(405, [media, transfer]);
        const opened = openIsland(surface, "media");
        verify(findChild(opened.contentItem, "ambient-island-kinds").visible);
        verify(findChild(opened.contentItem, "ambient-island-media").visible);
        opened.kind = "transfer";
        verify(findChild(opened.contentItem, "ambient-island-transfers").visible);
        verify(!findChild(opened.contentItem, "ambient-island-media").visible);
        const closed = spyOn(opened, "closed");
        mouseClick(opened.contentItem, 800, 40);
        tryCompare(closed, "count", 1);
    }

    readonly property var cornerDoors: [
        {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}},
        {id: "layouts", generation: 1, kind: "layouts", state: "running", capabilities: {}},
        {id: "desktop", generation: 1, kind: "desktop", state: "hidden", capabilities: {toggle: true}}]

    Component {
        id: cornerComponent
        Applet.AmbientSurface { width: 400; height: 52; outlined: false; cornered: true; align: "start" }
    }
    function createCorner() {
        const surface = createTemporaryObject(cornerComponent, testCase);
        surface.activities = cornerDoors;
        // Away from the corner, so the pointer opens nothing by itself.
        mouseMove(testCase, 500, 150);
        wait(320);
        return surface;
    }

    // Tucked in the screen's corner, the doors are a chevron alone, and no
    // island of theirs shows beside it.
    function test_the_corner_at_rest() {
        const surface = createCorner();
        verify(!surface.corner.open);
        compare(surface.corner.doors, ["desktop", "layouts", "note"]);
        compare(surface.minimumUsefulWidth, 121);
        compare(surface.plan.shown, {});
        for (const kind of ["note", "layouts", "desktop"]) verify(!island(surface, kind).visible);
        const hint = findChild(surface, "ambient-corner-hint");
        compare(rightOf(surface, hint), 400);
        compare(hint.Accessible.name, "Show desktop, Layouts, open, New quick note");
        const chevron = findChild(surface, "ambient-corner-chevron");
        verify(chevron.opacity < 0.7);
        // Lit while the desktop shows.
        surface.activities = [cornerDoors[0], cornerDoors[1],
            {id: "desktop", generation: 2, kind: "desktop", state: "showing", capabilities: {toggle: true}}];
        tryCompare(chevron, "opacity", 1);
        // Settings may leave any of them out; with none, there is no chevron.
        surface.activities = [cornerDoors[1]];
        compare(surface.corner.doors, ["layouts"]);
        compare(surface.minimumUsefulWidth, 45);
        surface.activities = [];
        verify(!surface.corner.visible);
    }

    // The pointer in the corner slides them out, Show desktop under it; gone,
    // they slide back.
    function test_the_corner_under_a_pointer() {
        const surface = createCorner();
        const invoked = spyOn(surface, "invokeRequested");
        mouseMove(surface, 398, 50);
        tryCompare(surface.corner, "open", true);
        // Flung into the very corner and pressed at once, it is meant.
        mouseClick(surface, 398, 50);
        compare(invoked.count, 1);
        compare(invoked.signalArguments[0][0], "desktop");
        verify(surface.corner.open);
        const plus = findChild(surface, "ambient-corner-note");
        tryVerify(() => Math.abs(rightOf(surface, plus) - (400 - 83)) < 1);
        mouseMove(surface, 300, 26);
        wait(150);
        verify(surface.corner.open);
        const drawers = spyOn(surface, "drawerRequested");
        mouseClick(surface, 298, 26);
        compare(drawers.count, 1);
        compare(drawers.signalArguments[0][0], "note");
        mouseMove(surface, 100, 26);
        tryCompare(surface.corner, "open", false);
        // The second time as the first.
        mouseMove(surface, 390, 26);
        tryCompare(surface.corner, "open", true);
        mouseMove(surface, 100, 26);
        tryCompare(surface.corner, "open", false);
    }

    // The dock's own end opens and closes beside them: the band's near end
    // moves, its far end stays on the screen's edge, and so do the doors.
    function test_the_doors_stay_while_the_dock_makes_room() {
        const surface = createCorner();
        surface.doorsOut = true;
        const doors = ["desktop", "layouts", "note"].map(kind => findChild(surface, "ambient-corner-" + kind));
        tryVerify(() => Math.abs(rightOf(surface, doors[2]) - (400 - 83)) < 0.01);
        const fromEdge = () => doors.map(door => surface.width - rightOf(surface, door));
        const rest = fromEdge();
        const stayed = () => fromEdge().every((at, i) => Math.abs(at - rest[i]) < 0.01);
        for (const width of [380, 345, 330, 360, 400]) {
            surface.width = width;
            verify(stayed());
            wait(30);
            verify(stayed());
        }
    }

    // A click on the chevron as the doors slide out from under it brings
    // them, and does not land on the one that arrives there.
    function test_a_click_on_the_chevron_only_brings_the_doors() {
        const surface = createCorner();
        const invoked = spyOn(surface, "invokeRequested");
        mouseMove(surface, 382, 26);
        mouseClick(surface, 382, 26);
        wait(50);
        compare(invoked.count, 0);
        verify(surface.corner.open);
    }

    function terminals(sessions) {
        return {id: "terminal", generation: 1, kind: "terminal", state: sessions.length > 0 ? "open" : "none",
            icon: "utilities-terminal", sessions: sessions, capabilities: {}};
    }
    readonly property var terminalAway: ({id: "a", away: true, runs: "", finished: "", folder: "Projects", workspace: ""})

    // The button for a new terminal stands between Layouts and the note's +,
    // or where the order in Settings has it, and only opens another.
    function test_the_corner_opens_terminals() {
        const surface = createCorner();
        surface.activities = cornerDoors.concat([terminals([])]);
        compare(surface.corner.doors, ["desktop", "layouts", "note"]);
        surface.terminalDoor = true;
        compare(surface.corner.doors, ["desktop", "layouts", "newterminal", "note"]);
        surface.doorOrder = "layouts,terminal,desktop";
        compare(surface.corner.doors, ["desktop", "newterminal", "layouts", "note"]);
        surface.doorOrder = "layouts,desktop";
        compare(surface.corner.doors, ["desktop", "layouts", "newterminal", "note"]);
        surface.doorsOut = true;
        const door = findChild(surface, "ambient-corner-newterminal");
        tryVerify(() => Math.abs(rightOf(surface, door) - (400 - 83)) < 1);
        const asked = spyOn(surface, "terminalRequested");
        mouseMove(surface, 300, 26);
        mouseClick(surface, 300, 26);
        compare(asked.count, 1);
        compare(asked.signalArguments[0][0], "new");
    }

    // One put away stands beside the corner's doors, and one island stands for
    // them all. A press brings the last one back, and its × ends it.
    function test_terminals_put_away() {
        const surface = createCorner();
        surface.terminalDoor = true;
        surface.activities = cornerDoors.concat([terminals([terminalAway])]);
        verify(!island(surface, "terminal").visible);
        surface.terminalHere = true;
        tryVerify(() => island(surface, "terminal").visible);
        compare(surface.terminalName, "Projects");
        compare(surface.terminalDetail, "Terminal");
        surface.activities = cornerDoors.concat([terminals([Object.assign({}, terminalAway, {runs: "make"}), terminalAway])]);
        compare(surface.terminalName, "make");
        compare(surface.terminalDetail, "Running · +1");
        surface.activities = cornerDoors.concat([terminals([Object.assign({}, terminalAway, {finished: "make"})])]);
        compare(surface.terminalDetail, "Finished");
        surface.activities = cornerDoors.concat([terminals([Object.assign({}, terminalAway, {workspace: "Desktop 1"})])]);
        compare(surface.terminalName, "Projects");
        compare(surface.terminalDetail, "On Desktop 1");
        // Clear of the doors slid out.
        verify(rightOf(surface, island(surface, "terminal")) <= surface.width - surface.cornerTaken);
        wait(400);
        const asked = spyOn(surface, "terminalRequested");
        mouseClick(findChild(surface, "ambient-terminal-icon"));
        compare(asked.count, 1);
        compare(asked.signalArguments[0][0], "show");
        compare(asked.signalArguments[0][1], "a");
        mouseClick(findChild(surface, "ambient-terminal-end"));
        compare(asked.count, 2);
        compare(asked.signalArguments[1][0], "end");
        surface.activities = cornerDoors.concat([terminals([])]);
        tryVerify(() => !island(surface, "terminal").visible);
    }

    // With less room than a short name beside the doors, another widget is to
    // show it.
    function test_terminals_need_room_beside_the_corner() {
        const surface = createCorner();
        surface.terminalDoor = true;
        surface.activities = cornerDoors.concat([terminals([terminalAway])]);
        verify(surface.terminalFits);
        surface.width = surface.cornerTaken + 130;
        verify(!surface.terminalFits);
    }

    // One finger's press: out from the chevron, along the doors, and up.
    function slideFinger(surface, dx, dy) {
        const touch = touchEvent(surface);
        touch.press(0, surface, 385, 26).commit();
        for (let step = 1; step <= 6; ++step) {
            touch.move(0, surface, 385 + dx * step / 6, 26 + (dy || 0) * step / 6).commit();
            wait(16);
        }
        return touch;
    }
    function test_the_corner_under_one_drag_data() {
        return [
            {tag: "short, Show desktop", dx: -20, dy: 0, door: "desktop", name: "Show desktop"},
            {tag: "further, Layouts", dx: -50, dy: 0, door: "layouts", name: "Layouts, open"},
            {tag: "furthest, quick note", dx: -90, dy: 0, door: "note", name: "New quick note"},
            {tag: "up and away, nothing", dx: -50, dy: -120, door: "", name: ""},
            {tag: "past the last, nothing", dx: -260, dy: 0, door: "", name: ""},
        ];
    }
    function test_the_corner_under_one_drag(data) {
        const surface = createCorner();
        const invoked = spyOn(surface, "invokeRequested");
        const drawers = spyOn(surface, "drawerRequested");
        const opened = spyOn(surface, "openRequested");
        const touch = slideFinger(surface, data.dx, data.dy);
        verify(surface.corner.sliding);
        compare(surface.corner.choice, data.door);
        compare(surface.corner.choiceName, data.name);
        if (data.door) tryCompare(findChild(surface, "ambient-corner-face-" + data.door), "opacity", 1);
        touch.release(0, surface, 385 + data.dx, 26 + data.dy).commit();
        compare(invoked.count, data.door === "desktop" ? 1 : 0);
        compare(opened.count, data.door === "layouts" ? 1 : 0);
        compare(drawers.count, data.door === "note" ? 1 : 0);
        verify(!surface.corner.sliding);
        verify(!surface.corner.open);
    }

    // A tap or a hold brings them to look at; a tap on one opens it, and a
    // finger that only looked leaves them to slide back.
    function test_the_corner_under_a_tap() {
        const surface = createCorner();
        const opened = spyOn(surface, "openRequested");
        const touch = touchEvent(surface);
        touch.press(0, surface, 385, 26).commit();
        touch.release(0, surface, 385, 26).commit();
        verify(surface.corner.open);
        compare(opened.count, 0);
        wait(300);
        touch.press(0, surface, 336, 26).commit();
        touch.release(0, surface, 336, 26).commit();
        compare(opened.count, 1);
        compare(opened.signalArguments[0][0], "layouts");
        verify(!surface.corner.open);
        touch.press(0, surface, 385, 26).commit();
        tryCompare(surface.corner, "open", true);
        touch.release(0, surface, 385, 26).commit();
        verify(surface.corner.open);
        compare(opened.count, 1);
        tryCompare(surface.corner, "open", false, 5000);
    }

    // A finger down for as long as a real tap leaves a pointer behind, which
    // then goes; the doors stay all the same, long enough to tap one.
    function test_the_corner_stays_after_a_tap_data() {
        return [
            {tag: "a touch", touch: true},
            {tag: "a touch passed on as the mouse", touch: false},
        ];
    }
    function test_the_corner_stays_after_a_tap(data) {
        const surface = createCorner();
        const invoked = spyOn(surface, "invokeRequested");
        const drawers = spyOn(surface, "drawerRequested");
        const touch = touchEvent(surface);
        const tap = x => {
            if (data.touch) touch.press(0, surface, x, 26).commit();
            else mousePress(surface, x, 26);
            wait(70);
            if (data.touch) touch.release(0, surface, x, 26).commit();
            else mouseRelease(surface, x, 26);
            // The pointer it left goes.
            if (!data.touch) mouseMove(testCase, 500, 150);
        };
        tap(385);
        for (let i = 0; i < 12; ++i) {
            wait(100);
            verify(surface.corner.open, "still out after " + (i + 1) * 100 + " ms");
        }
        compare(invoked.count + drawers.count, 0);
        tap(298);
        compare(drawers.count, 1);
        compare(drawers.signalArguments[0][0], "note");
        if (data.touch) verify(!surface.corner.open);
        else tryCompare(surface.corner, "open", false, 5000);
        wait(400);
        verify(!surface.corner.open);
        tap(385);
        wait(3000);
        verify(surface.corner.open);
        tryCompare(surface.corner, "open", false, 2000);
    }

    // Kept out, they have no chevron at the edge, and one tap opens what it lands on.
    function test_the_corner_kept_out() {
        const surface = createCorner();
        surface.doorsOut = true;
        verify(surface.corner.open);
        tryCompare(findChild(surface, "ambient-corner-hint"), "opacity", 0);
        mouseMove(surface, 380, 26);
        mouseMove(surface, 100, 26);
        wait(700);
        verify(surface.corner.open);
        const opened = spyOn(surface, "openRequested");
        const invoked = spyOn(surface, "invokeRequested");
        const touch = touchEvent(surface);
        touch.press(0, surface, 385, 26).commit();
        wait(60);
        touch.release(0, surface, 385, 26).commit();
        compare(invoked.count + opened.count, 1);
        verify(surface.corner.open);
        surface.doorsOut = false;
        verify(!surface.corner.open);
    }

    // Beside the doors, once the mouse rests on them, a chevron keeps them
    // out; beside doors kept out, it tucks them away.
    function test_the_chevron_beside_the_doors() {
        const surface = createCorner();
        surface.doorsKept.connect(out => surface.doorsOut = out);
        const kept = spyOn(surface, "doorsKept");
        const aside = findChild(surface, "ambient-corner-aside");
        verify(!aside.visible);
        mouseMove(surface, 385, 26);
        mouseMove(surface, 380, 26);
        tryCompare(aside, "opacity", 1);
        compare(rightOf(surface, aside), 400 - 121);
        verify(findChild(aside, "suiteIcon-chevron-left"));
        mouseMove(surface, 262, 26);
        wait(500);
        verify(surface.corner.open);
        verify(aside.shown);
        mouseClick(surface, 262, 26);
        compare(kept.count, 1);
        compare(kept.signalArguments[0][0], true);
        verify(surface.corner.open);
        mouseMove(surface, 100, 26);
        wait(700);
        verify(surface.corner.open);
        verify(!aside.visible);
        mouseMove(surface, 380, 26);
        mouseMove(surface, 370, 26);
        tryCompare(aside, "opacity", 1);
        verify(findChild(aside, "suiteIcon-chevron-right"));
        mouseClick(surface, 262, 26);
        compare(kept.signalArguments[1][0], false);
        verify(!surface.corner.open);
        // They come back for a pointer that comes back.
        mouseMove(surface, 100, 26);
        wait(700);
        mouseMove(surface, 385, 26);
        tryCompare(surface.corner, "open", true);
    }

    // The same with a finger, which rests on nothing: the chevron comes with
    // the tap, and goes with the doors.
    function test_the_chevron_beside_the_doors_by_finger() {
        const surface = createCorner();
        surface.doorsKept.connect(out => surface.doorsOut = out);
        const kept = spyOn(surface, "doorsKept");
        const aside = findChild(surface, "ambient-corner-aside");
        const touch = touchEvent(surface);
        const tap = x => {
            touch.press(0, surface, x, 26).commit();
            wait(70);
            touch.release(0, surface, x, 26).commit();
        };
        tap(385);
        tryCompare(aside, "opacity", 1);
        tryCompare(aside, "visible", false, 6000);
        verify(!surface.corner.open);
        tap(385);
        tryCompare(aside, "opacity", 1);
        tap(262);
        compare(kept.count, 1);
        verify(surface.doorsOut);
        const opened = spyOn(surface, "openRequested");
        wait(300);
        tap(336);
        compare(opened.count, 1);
        tryCompare(aside, "opacity", 1);
        tap(262);
        compare(kept.count, 2);
        verify(!surface.corner.open);
    }

    // Off the screen's edge, the doors are tucked away; a slide that comes
    // back from another door to the corner's own still chooses it.
    function test_the_doors_slide_off_the_edge() {
        const surface = createCorner();
        surface.doorsKept.connect(out => surface.doorsOut = out);
        surface.doorsOut = true;
        const invoked = spyOn(surface, "invokeRequested");
        const touch = touchEvent(surface);
        const slide = points => {
            touch.press(0, surface, points[0], 26).commit();
            for (const x of points.slice(1)) {
                wait(16);
                touch.move(0, surface, x, 26).commit();
            }
            touch.release(0, surface, points[points.length - 1], 26).commit();
        };
        slide([336, 350, 380, 396]);
        compare(invoked.count, 1);
        verify(surface.doorsOut);
        slide([375, 385, 396]);
        compare(invoked.count, 1);
        verify(!surface.doorsOut);
        verify(!surface.corner.open);
    }

    // Where the band has no room beside the doors, no chevron stands there.
    function test_no_chevron_without_room() {
        const surface = createCorner();
        surface.width = 140;
        mouseMove(surface, 130, 26);
        mouseMove(surface, 120, 26);
        tryCompare(surface.corner, "open", true);
        wait(400);
        verify(!findChild(surface, "ambient-corner-aside").visible);
    }

    // The mouse taking over from a finger is a pointer again.
    function test_the_mouse_after_a_tap_in_the_corner() {
        const surface = createCorner();
        const touch = touchEvent(surface);
        touch.press(0, surface, 385, 26).commit();
        wait(70);
        touch.release(0, surface, 385, 26).commit();
        wait(400);
        verify(surface.corner.open);
        mouseMove(surface, 360, 30);
        mouseMove(surface, 340, 30);
        verify(surface.corner.pointed);
        mouseMove(surface, 100, 26);
        tryCompare(surface.corner, "open", false, 1000);
    }

    function test_the_corner_from_the_keys() {
        const surface = createCorner();
        const invoked = spyOn(surface, "invokeRequested");
        const opened = spyOn(surface, "openRequested");
        const hint = findChild(surface, "ambient-corner-hint");
        hint.forceActiveFocus(Qt.TabFocusReason);
        keyClick(Qt.Key_Return);
        verify(surface.corner.open);
        verify(findChild(surface, "ambient-corner-desktop").activeFocus);
        keyClick(Qt.Key_Left);
        verify(findChild(surface, "ambient-corner-layouts").activeFocus);
        wait(400);
        verify(surface.corner.open);
        keyClick(Qt.Key_Return);
        compare(opened.count, 1);
        keyClick(Qt.Key_Escape);
        verify(!surface.corner.open);
        verify(hint.activeFocus);
        compare(invoked.count, 0);
    }

    // The side across the dock keeps what comes and goes: music nearest the
    // end it gathers against, later ones beyond it, and of the quick note's
    // island only the notes themselves.
    function test_the_islands_gather_outward_without_the_doors() {
        const surface = createSurface(900, []);
        surface.outlined = false;
        surface.align = "end";
        surface.outward = true;
        surface.doorless = true;
        const bare = {id: "note", generation: 1, kind: "note", state: "running", capabilities: {}};
        surface.activities = [bare];
        settle();
        verify(!island(surface, "note").visible);
        compare(surface.naturalWidth, 0);
        const pinned = {id: "note", generation: 2, kind: "note", state: "running", capabilities: {},
            noteId: "n1", title: "Call the vet", colourHex: "#F2D98A"};
        surface.activities = [pinned, transfer, media];
        settle();
        compare(shown(surface, "note"), ["pinned"]);
        verify(leftOf(surface, island(surface, "media")) >= rightOf(surface, island(surface, "transfer")));
        verify(leftOf(surface, island(surface, "transfer")) >= rightOf(surface, island(surface, "note")));
        const at = rightOf(surface, island(surface, "media"));
        verify(at <= 900 && at > 860);
        surface.activities = [pinned, transfer, media, drive];
        settle();
        compare(rightOf(surface, island(surface, "media")), at);
        verify(rightOf(surface, island(surface, "drive")) <= leftOf(surface, island(surface, "transfer")));
        verify(rightOf(surface, island(surface, "note")) <= leftOf(surface, island(surface, "drive")));
        const drawers = spyOn(surface, "drawerRequested");
        tap(findChild(surface, "ambient-note-pinned"));
        compare(drawers.signalArguments[0][0], "note:n1");
        // Short of room, the fold stands farthest out.
        surface.width = 190;
        settle();
        verify(surface.folded.length > 0);
        verify(rightOf(surface, bubble(surface)) <= leftOf(surface, island(surface, "media")) + 1
            || !island(surface, "media").visible);
    }
}
