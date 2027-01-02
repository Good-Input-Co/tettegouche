/* SPDX-License-Identifier: GPL-2.0-or-later */

import QtQuick
import org.kde.ki18n

// The doors a host keeps in the screen's corner: Show desktop in the very
// corner, Layouts, a new terminal where that is on, then the quick note's +, tucked behind a chevron at the
// edge. Pointing at the chevron or into the corner slides them out, and so
// does a tap or a hold. A press that slides chooses the one under it, named
// above the band, and lets go to open it, as a slide from the dot does;
// sliding up out of the band, or on past the last, opens nothing. A chevron
// beside the doors keeps them out, or tucks them away again, and so does a
// slide off the screen's edge.
Item {
    id: corner
    required property Item surface
    required property QtObject tone

    KI18nContext {
        id: words
        translationDomain: "plasma_applet_co.goodinput.tettegouche"
    }

    // From the corner outward, those there is something to open behind.
    readonly property var doors: {
        // The order reads toward the corner; one it leaves out stands first.
        const known = ["newterminal", "layouts", "desktop"];
        const set = String(surface.doorOrder).split(",").map(each => each.trim() === "terminal" ? "newterminal" : each.trim())
            .filter((each, at, all) => known.indexOf(each) >= 0 && all.indexOf(each) === at);
        return known.filter(each => set.indexOf(each) < 0).concat(set).reverse().concat(["note"])
            .filter(door => door === "desktop" ? surface.desktopDoor !== null
            : door === "newterminal" ? surface.terminalDoor && surface.terminalRow !== null
            : door === "layouts" ? surface.layoutsDoor !== null : surface.noteShown !== null);
    }
    // The corner's own door reaches the screen's edge, so it is a little wider.
    readonly property int edgeSlot: 45
    readonly property int slot: 38
    readonly property int doorsWidth: doors.length > 0 ? edgeSlot + (doors.length - 1) * slot : 0
    readonly property int hintWidth: 34
    readonly property real disc: Math.max(16, Math.min(34, height - 12))

    // Out all the time, where the person keeps them so.
    readonly property bool kept: surface.doorsOut
    onKeptChanged: shut()
    Component.onCompleted: open = kept
    property bool open: false
    property double openedAt: 0
    // While a press slides: the door under it, or none.
    property bool sliding: false
    property string choice: ""
    readonly property string choiceName: choice ? surface.spoken(choice) : ""
    // A touch leaves a pointer behind where it was, for a moment or until the
    // mouse moves: it is no pointer over the doors, and its going hides nothing.
    property bool touched: false
    property point touchedAt
    readonly property bool pointed: (pointing.hovered || aside.containsMouse) && !touched
    // The mouse has come to rest on the doors, which brings their chevron.
    property bool rested: false
    property double putAt: 0

    visible: surface.cornered && doors.length > 0
    onDoorsChanged: {
        if (choice && doors.indexOf(choice) < 0) choice = "";
        if (doors.length === 0) shut();
    }

    function show() {
        if (open) return;
        open = true;
        openedAt = Date.now();
    }
    function shut() {
        leaving.stop();
        resting.stop();
        settling.stop();
        parting.stop();
        hold.stop();
        rested = false;
        open = kept;
        sliding = false;
        choice = "";
    }
    function keep(out) {
        shut();
        putAt = Date.now();
        surface.doorsKept(out);
    }
    // How far a door's middle stands from the screen's edge.
    function middle(index) {
        return index === 0 ? edgeSlot / 2 : edgeSlot + (index - 0.5) * slot;
    }
    // The door at a point: the nearest, but none above the band or well past
    // the last.
    function doorAt(x, y) {
        const from = width - x;
        if (y < -height * 0.7 || from > doorsWidth + slot || doors.length === 0) return "";
        let nearest = 0;
        for (let i = 1; i < doors.length; ++i)
            if (Math.abs(middle(i) - from) < Math.abs(middle(nearest) - from)) nearest = i;
        return doors[nearest];
    }
    function itemFor(door) {
        const at = doors.indexOf(door);
        return open && at >= 0 && repeater.count > at ? repeater.itemAt(at) : hint;
    }
    function enterFromKeys() {
        show();
        const first = repeater.itemAt(0);
        if (first) first.forceActiveFocus(Qt.TabFocusReason);
    }

    // The pointer gone, the doors wait a moment before they slide back.
    Timer {
        id: leaving
        interval: 280
        onTriggered: if (!resting.running && !press.pressed && !corner.pointed && !corner.keysInside()) corner.shut()
    }
    // A finger leaves nothing behind to say it is done looking.
    Timer {
        id: resting
        interval: 4000
        onTriggered: if (!press.pressed && !corner.pointed && !corner.keysInside()) corner.shut()
    }
    Timer {
        id: settling
        interval: 120
        onTriggered: corner.rested = corner.pointed
    }
    // On its way to the chevron the pointer may leave the band for a moment.
    Timer {
        id: parting
        interval: 400
        onTriggered: if (!corner.pointed) corner.rested = false
    }
    function keysInside() {
        for (let i = 0; i < repeater.count; ++i)
            if (repeater.itemAt(i) && repeater.itemAt(i).activeFocus) return true;
        return false;
    }

    Item {
        id: hint
        objectName: "ambient-corner-hint"
        anchors.right: parent.right
        width: corner.hintWidth
        height: parent.height
        opacity: corner.open ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: corner.surface.ms(140) } }
        activeFocusOnTab: corner.visible && !corner.open
        Accessible.role: Accessible.Button
        Accessible.name: corner.doors.map(door => corner.surface.spoken(door)).join(", ")
        Accessible.onPressAction: corner.enterFromKeys()
        Keys.onReturnPressed: corner.enterFromKeys()
        Keys.onEnterPressed: corner.enterFromKeys()
        Keys.onSpacePressed: corner.enterFromKeys()
        SuiteIcon {
            objectName: "ambient-corner-chevron"
            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            width: 18
            height: 18
            glyph: "chevron-left"
            // Lit while the desktop shows: the windows are only set aside.
            opacity: corner.surface.desktopShowing || hint.activeFocus ? 1 : 0.62
            Behavior on opacity { NumberAnimation { duration: corner.surface.ms(120) } }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: 8
            color: "transparent"
            border.width: 1
            border.color: corner.tone.text
            opacity: 0.6
            visible: hint.activeFocus
        }
    }

    Repeater {
        id: repeater
        model: corner.doors
        delegate: Item {
            id: door
            required property string modelData
            required property int index
            objectName: "ambient-corner-" + modelData
            readonly property bool chosen: corner.choice === modelData
            readonly property bool lit: modelData === "desktop" && corner.surface.desktopShowing
            readonly property bool under: corner.pointed && !corner.sliding
                && corner.doorAt(pointing.point.position.x + press.x, corner.height / 2) === modelData
            readonly property bool main: chosen || (lit && corner.choice === "")
            width: index === 0 ? corner.edgeSlot : corner.slot
            height: corner.height
            // Out of the edge when they come, back past it when they go. Only
            // that travels: the band's near end moves whenever the dock makes
            // room, and a door still gliding after it would leave its place.
            property real travelled: corner.middle(index) + width / 2
                - (corner.open || corner.surface.reducedMotion ? 0 : corner.doorsWidth)
            x: corner.width - travelled
            opacity: corner.open ? 1 : 0
            visible: opacity > 0
            enabled: corner.open
            Behavior on travelled {
                enabled: corner.visible
                NumberAnimation {
                    duration: corner.surface.ms(260)
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: [0.22, 0.08, 0.26, 0.92, 1, 1]
                }
            }
            Behavior on opacity { NumberAnimation { duration: corner.surface.ms(140) } }

            activeFocusOnTab: corner.open
            onActiveFocusChanged: if (!activeFocus) leaving.restart()
            Accessible.role: Accessible.Button
            Accessible.name: corner.surface.spoken(modelData)
            Accessible.onPressAction: corner.surface.open(modelData)
            Keys.onReturnPressed: corner.surface.open(modelData)
            Keys.onEnterPressed: corner.surface.open(modelData)
            Keys.onSpacePressed: corner.surface.open(modelData)
            Keys.onLeftPressed: if (index + 1 < repeater.count) repeater.itemAt(index + 1).forceActiveFocus(Qt.TabFocusReason)
            Keys.onRightPressed: if (index > 0) repeater.itemAt(index - 1).forceActiveFocus(Qt.TabFocusReason)
            Keys.onEscapePressed: {
                corner.shut();
                if (!corner.kept) hint.forceActiveFocus(Qt.TabFocusReason);
            }

            Rectangle {
                anchors.centerIn: parent
                width: corner.disc
                height: width
                radius: width / 2
                color: corner.tone.hoverWash
                opacity: door.under && !door.main ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: corner.surface.ms(90) } }
            }
            KeyFace {
                objectName: "ambient-corner-face-" + door.modelData
                anchors.centerIn: parent
                width: corner.disc
                height: width
                colors: corner.tone
                kind: "main"
                opacity: door.main ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: corner.surface.ms(90) } }
            }
            SuiteIcon {
                anchors.centerIn: parent
                width: 18
                height: 18
                glyph: door.modelData === "desktop" ? "show-desktop"
                    : door.modelData === "layouts" ? "panels-top-left"
                    : door.modelData === "newterminal" ? "terminal" : "plus"
                ink: door.main ? corner.tone.textOnInk : corner.tone.text
            }
            Rectangle {
                anchors.centerIn: parent
                width: corner.disc + 4
                height: width
                radius: width / 2
                color: "transparent"
                border.width: 1
                border.color: corner.tone.text
                opacity: 0.6
                visible: door.activeFocus
            }
        }
    }

    // One press for all of it, so a slide that starts on the chevron can end
    // on any door. As wide as what shows.
    MouseArea {
        id: press
        objectName: "ambient-corner-press"
        anchors.right: parent.right
        width: corner.open || pressed ? Math.max(corner.hintWidth, corner.doorsWidth) : corner.hintWidth
        height: parent.height
        preventStealing: true

        property real pressX: 0
        // Open before this press, long enough to have been seen; a press that
        // lands as the doors come out only brings them.
        property bool seen: false
        // A finger's press, which leaves no pointer over the doors.
        property bool finger: false
        // Slid off the screen's edge from the corner's own door.
        property bool off: false
        property bool wandered: false

        HoverHandler {
            id: pointing
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            property double since: 0
            // The mouse itself, moved off where the touch was.
            onPointChanged: {
                if (!corner.touched || !hovered || press.pressed) return;
                const at = point.scenePosition;
                if (Math.abs(at.x - corner.touchedAt.x) + Math.abs(at.y - corner.touchedAt.y) < 3) return;
                corner.touched = false;
                resting.stop();
                leaving.stop();
                settling.restart();
                corner.show();
            }
            onHoveredChanged: {
                if (hovered) since = Date.now();
                if (corner.touched) return;
                if (hovered) {
                    // Just tucked away, they stay so until the pointer comes back.
                    if (Date.now() - corner.putAt < 600) return;
                    leaving.stop();
                    parting.stop();
                    settling.restart();
                    corner.show();
                } else {
                    parting.restart();
                    leaving.restart();
                }
            }
        }

        function cornerX(x) { return x + press.x; }
        function mark(mouse) { corner.touchedAt = mapToItem(null, mouse.x, mouse.y); }
        onPressed: mouse => {
            // In the very corner nothing but Show desktop can be meant.
            const flung = width - mouse.x <= 4 && height - mouse.y <= 4;
            finger = mouse.source !== Qt.MouseEventNotSynthesized;
            // A touch passed on as a mouse's press says nothing of the finger,
            // but no pointer was over the doors before it.
            corner.touched = finger || !pointing.hovered || Date.now() - pointing.since < 60;
            mark(mouse);
            seen = corner.open && (flung || Date.now() - corner.openedAt > 250);
            pressX = cornerX(mouse.x);
            corner.sliding = false;
            corner.choice = "";
            off = false;
            wandered = false;
            leaving.stop();
            resting.stop();
            if (!corner.open) hold.restart();
        }
        onPositionChanged: mouse => {
            const x = cornerX(mouse.x);
            mark(mouse);
            if (!corner.sliding && Math.abs(x - pressX) > Qt.styleHints.startDragDistance) {
                hold.stop();
                corner.sliding = true;
                corner.show();
            }
            const from = corner.width - x;
            if (from > corner.edgeSlot) wandered = true;
            off = !wandered && from <= 13 && x - pressX >= 4 && mouse.y > -height * 0.7;
            if (off) {
                hold.stop();
                corner.sliding = true;
            }
            if (corner.sliding) corner.choice = off ? "" : corner.doorAt(x, mouse.y);
        }
        onReleased: mouse => {
            mark(mouse);
            const held = corner.open && !seen && !hold.running;
            hold.stop();
            const slid = corner.sliding;
            const picked = slid ? corner.choice
                : seen && !held && containsPress(mouse) ? corner.doorAt(cornerX(mouse.x), mouse.y) : "";
            corner.sliding = false;
            corner.choice = "";
            if (off) {
                corner.keep(false);
                return;
            }
            if (picked) corner.surface.open(picked);
            if (picked && finger || slid) {
                corner.shut();
                // Out for good, a finger's tap still brings their chevron.
                if (corner.kept && finger && !slid) resting.restart();
            } else {
                corner.show();
                if (corner.touched) resting.restart();
                else leaving.restart();
            }
        }
        onCanceled: corner.shut()
        function containsPress(mouse) {
            return mouse.x >= 0 && mouse.x <= width && mouse.y >= 0 && mouse.y <= height;
        }
        Timer {
            id: hold
            interval: 300
            onTriggered: corner.show()
        }
    }

    // Beside the last door: keeps them out, or tucks them away. It stands
    // there for a mouse at rest on them and after a finger's tap, where the
    // band has the room.
    MouseArea {
        id: aside
        objectName: "ambient-corner-aside"
        readonly property bool shown: corner.open && !corner.sliding && (corner.rested || resting.running)
            && corner.width >= corner.doorsWidth + width
        x: corner.width - corner.doorsWidth - width
        width: 34
        height: corner.height
        opacity: shown ? 1 : 0
        visible: opacity > 0
        enabled: shown
        hoverEnabled: true
        Behavior on opacity { NumberAnimation { duration: corner.surface.ms(140) } }
        Accessible.role: Accessible.Button
        Accessible.name: corner.kept ? words.i18nc("@action:button the buttons in the screen's corner go behind a chevron", "Tuck the buttons away")
                                     : words.i18nc("@action:button the buttons stand in the screen's corner all the time", "Keep the buttons out")
        Accessible.onPressAction: corner.keep(!corner.kept)
        onContainsMouseChanged: {
            if (containsMouse) return;
            parting.restart();
            leaving.restart();
        }
        onClicked: corner.keep(!corner.kept)
        SuiteIcon {
            anchors.centerIn: parent
            width: 18
            height: 18
            glyph: corner.kept ? "chevron-right" : "chevron-left"
            opacity: aside.containsMouse ? 1 : 0.62
        }
    }
}
