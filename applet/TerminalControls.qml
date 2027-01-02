/* SPDX-License-Identifier: GPL-2.0-or-later */
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// What lies over the terminal in sight. The terminal is its application's own
// window, which Kadunce holds, so its lock, its minimize button and the line
// at its foot are a clear surface of this widget's kept just above it. Only
// what shows there takes a press; everything else goes on to the terminal.
// With no terminal to show, it says why.
Item {
    id: controls
    // The terminals' row, or null where another widget shows them.
    property var row: null
    // The widget, which places the surface and opens the shop.
    required property QtObject applet
    // The islands, for a terminal's name.
    required property Item surface
    // "new", "minimize", "show", "along", "end", "endNow", "keep" or "dismiss".
    signal asked(string action, var value)

    KI18nContext {
        id: words
        translationDomain: "plasma_applet_co.goodinput.tettegouche"
    }
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)); }

    readonly property var front: row && row.state === "open" && row.sessions.length > 0 ? row.sessions[0] : null
    readonly property string message: !row ? "" : row.missing ? "missing" : row.stopped && !front ? "stopped" : ""
    readonly property bool wanted: message !== "" || (front !== null && front.settled)
    readonly property var place: message !== "" ? (row ? row.place : null) : front ? front.place : null
    // The lock is one for all of them: closed, they come along to every workspace.
    readonly property bool along: row !== null && row.along === true
    // While the terminal is typed in, what lies over its words steps aside.
    // The closed lock stays, to say that it is closed.
    readonly property bool resting: front !== null && front.typing && tray === ""
    readonly property string asks: front && row ? row.asks : ""
    // The foot's buttons: none, "row", or the question before one is ended.
    property bool open: false
    readonly property string tray: asks !== "" ? "asks" : open ? "row" : ""
    readonly property string frontId: front ? front.id : ""
    // A press in the terminal puts the buttons away. A question goes too, and
    // what runs goes on.
    property var counted: null
    onFrontChanged: {
        const was = counted;
        counted = front ? {id: front.id, presses: front.presses} : null;
        if (!was || !counted || was.id !== counted.id || was.presses === counted.presses) return;
        if (asks !== "") asked("keep", "");
        open = false;
    }
    onFrontIdChanged: { open = false; word.text = ""; wordTimer.stop(); }
    onRestingChanged: lay()
    onPlaceChanged: lay()
    onWantedChanged: lay()
    onTrayChanged: lay()
    onMessageChanged: lay()

    function lay() { Qt.callLater(laid); }
    function laid() {
        if (!wanted || !place) { over.visible = false; return; }
        const w = place.width, h = place.height;
        const parts = [];
        if (message !== "") {
            parts.push(Qt.rect(0, 0, w, h));
        } else {
            if (!resting) parts.push(Qt.rect(w - 96, 0, 96, 54));
            else if (along) parts.push(Qt.rect(w - 54, 0, 54, 54));
            parts.push(tray !== "" ? Qt.rect(0, h - foot.height, w, foot.height) : Qt.rect(w / 2 - 70, h - 44, 140, 44));
        }
        over.visible = applet.layOver(over, place, parts);
    }

    component Disc: Item {
        id: disc
        property string glyph
        property string label
        property bool lit: false
        property bool shown: true
        signal pressed()
        width: 54
        height: 54
        opacity: shown ? 1 : 0
        enabled: shown
        Behavior on opacity { NumberAnimation { duration: controls.ms(200) } }
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: pressed()
        KeyFace {
            x: 10
            y: 10
            width: 34
            height: 34
            colors: tone
            kind: disc.lit ? "main" : "raised"
            hovered: discArea.containsMouse
            pressed: discArea.pressed
            SuiteIcon {
                anchors.centerIn: parent
                width: 18
                height: 18
                glyph: disc.glyph
                ink: disc.lit ? tone.mainText : tone.text
            }
        }
        MouseArea { id: discArea; anchors.fill: parent; hoverEnabled: true; onClicked: disc.pressed() }
    }

    component Pill: Item {
        id: pill
        property string text
        property string glyph
        property string label: text
        property bool main: false
        property bool chosen: false
        property bool quiet: false
        signal pressed()
        implicitWidth: glyph ? 40 : pillText.implicitWidth + 32
        width: implicitWidth
        height: 40
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: pressed()
        KeyFace {
            anchors.fill: parent
            colors: tone
            kind: pill.main ? "main" : "raised"
            chosen: pill.chosen
            hovered: pillArea.containsMouse
            pressed: pillArea.pressed
        }
        Text {
            id: pillText
            visible: pill.glyph === ""
            x: 16
            width: parent.width - 32
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: pill.text
            elide: Text.ElideRight
            color: pill.main ? tone.mainText : tone.text
            opacity: pill.quiet ? 0.66 : 1
            font.pixelSize: Letters.within(14, 34)
            font.weight: Font.DemiBold
        }
        SuiteIcon {
            visible: pill.glyph !== ""
            anchors.centerIn: parent
            width: 18
            height: 18
            glyph: pill.glyph || "plus"
        }
        // A finger's reach over a shorter face.
        MouseArea { id: pillArea; anchors.fill: parent; anchors.topMargin: -2; anchors.bottomMargin: -2; hoverEnabled: true; onClicked: pill.pressed() }
    }

    Window {
        id: over
        objectName: "tettegouche-terminal-controls"
        visible: false
        color: "transparent"
        flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
        title: words.i18n("Terminal")
        onVisibleChanged: if (visible) arriving.restart()

        AmbientColors { id: tone; theme: face.Kirigami.Theme }

        Item {
            id: face
            anchors.fill: parent
            NumberAnimation on opacity { id: arriving; from: 0; to: 1; duration: controls.ms(140); running: false }

            // The terminal's buttons.
            Item {
                anchors.fill: parent
                visible: controls.message === "" && controls.front !== null
                Disc {
                    objectName: "terminal-minimize"
                    x: parent.width - 96
                    glyph: "shuffle-minimize"
                    label: words.i18n("Minimize, next to the dock")
                    shown: !controls.resting
                    onPressed: controls.asked("minimize", "")
                }
                Disc {
                    objectName: "terminal-lock"
                    x: parent.width - 54
                    glyph: controls.along ? "lock" : "lock-open"
                    lit: controls.along
                    shown: controls.along || !controls.resting
                    label: controls.along ? words.i18nc("the terminal's lock is closed", "Comes along between desktops") : words.i18nc("the terminal's lock is open", "Stays on this desktop")
                    onPressed: {
                        word.text = controls.along ? words.i18nc("said as the terminal's lock opens", "Stays here") : words.i18nc("said as the terminal's lock closes", "Comes along");
                        wordTimer.restart();
                        controls.asked("along", !controls.along);
                    }
                }
                // What the lock now does, said beside it for a moment.
                Rectangle {
                    objectName: "terminal-lock-word"
                    readonly property bool up: wordTimer.running
                    anchors.right: parent.right
                    anchors.rightMargin: 96
                    y: 10
                    width: word.implicitWidth + 28
                    height: 34
                    radius: 17
                    color: tone.keyFill
                    opacity: up ? 1 : 0
                    visible: opacity > 0
                    transform: Translate { x: wordTimer.running ? 0 : 8; Behavior on x { NumberAnimation { duration: controls.ms(200); easing.type: Easing.OutCubic } } }
                    Behavior on opacity { NumberAnimation { duration: controls.ms(140) } }
                    KeyFace { anchors.fill: parent; colors: tone }
                    Text {
                        id: word
                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        color: tone.text
                        font.pixelSize: Letters.within(13, 30)
                        font.weight: Font.DemiBold
                    }
                    Timer { id: wordTimer; interval: 1700 }
                }
                // The line at its foot: a tap or a pull up brings the buttons,
                // a pull down minimizes.
                Item {
                    objectName: "terminal-line"
                    visible: controls.tray === ""
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    width: 140
                    height: 44
                    Accessible.role: Accessible.Button
                    Accessible.name: words.i18n("The terminal's buttons")
                    Accessible.onPressAction: controls.open = true
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 31 + Math.max(-6, Math.min(8, pull.dy * 0.3))
                        width: pull.pressed ? 64 : 44
                        height: 3
                        radius: 1.5
                        color: tone.text
                        opacity: pull.pressed || pull.containsMouse ? 1 : 0.5
                        Behavior on width { NumberAnimation { duration: controls.ms(160) } }
                        Behavior on opacity { NumberAnimation { duration: controls.ms(120) } }
                    }
                    MouseArea {
                        id: pull
                        property real from: 0
                        property real dy: 0
                        anchors.fill: parent
                        hoverEnabled: true
                        preventStealing: true
                        onPressed: mouse => { from = mouse.y; dy = 0; }
                        onPositionChanged: mouse => { if (pressed) dy = mouse.y - from; }
                        onReleased: {
                            const went = dy;
                            dy = 0;
                            if (went > 40) controls.asked("minimize", "");
                            else if (went < -16 || Math.abs(went) < 8) controls.open = true;
                        }
                        onCanceled: dy = 0
                    }
                }
                // The buttons, or the question before what runs is ended.
                Rectangle {
                    id: foot
                    objectName: "terminal-foot"
                    readonly property bool up: controls.tray !== ""
                    // What it held stays while it slides away.
                    property string holds: "row"
                    property string held: ""
                    Connections {
                        target: controls
                        function onTrayChanged() { if (controls.tray !== "") { foot.holds = controls.tray; foot.held = controls.asks; } }
                    }
                    width: parent.width
                    height: 64
                    y: parent.height - (up ? height : 0)
                    visible: y < parent.height - 0.5
                    bottomLeftRadius: 12
                    bottomRightRadius: 12
                    color: tone.over(0.035)
                    Behavior on y { NumberAnimation { duration: controls.ms(220); easing.type: Easing.OutCubic } }
                    Rectangle { width: parent.width; height: 1; color: tone.wash(0.14) }
                    // The terminal's own edge goes on round the foot.
                    Item {
                        anchors.fill: parent
                        clip: true
                        Rectangle {
                            y: -12
                            width: parent.width
                            height: parent.height + 12
                            radius: 12
                            color: "transparent"
                            border.width: 1
                            border.color: tone.wash(0.24)
                        }
                    }
                    // A press between the buttons stays here.
                    MouseArea { anchors.fill: parent; onClicked: controls.open = false }

                    Item {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        visible: foot.holds === "row"
                        Row {
                            id: sessionsRow
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 8
                            readonly property int count: controls.row ? controls.row.sessions.length : 1
                            readonly property real room: parent.width - actions.width - 8
                            Repeater {
                                model: controls.row ? controls.row.sessions : []
                                Pill {
                                    required property var modelData
                                    required property int index
                                    objectName: "terminal-session-" + index
                                    text: controls.surface.sessionName(modelData)
                                    label: words.i18n("Show %1", text)
                                    chosen: index === 0
                                    quiet: index !== 0
                                    // As many as there is room for, the last used first.
                                    visible: (index + 1) * 80 <= sessionsRow.room || index === 0
                                    width: Math.min(180, implicitWidth, Math.max(72, (sessionsRow.room - 8 * (sessionsRow.count - 1)) / Math.max(1, Math.min(sessionsRow.count, Math.floor(sessionsRow.room / 80)))))
                                    onPressed: if (index === 0) controls.open = false; else controls.asked("show", modelData.id)
                                }
                            }
                        }
                        Row {
                            id: actions
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 8
                            Pill { objectName: "terminal-new"; glyph: "plus"; label: words.i18n("New terminal"); onPressed: controls.asked("new", "") }
                            Pill { objectName: "terminal-fold"; glyph: "shuffle-minimize"; label: words.i18n("Minimize"); onPressed: controls.asked("minimize", "") }
                            Pill { objectName: "terminal-end"; text: words.i18nc("@action:button ends a terminal", "End"); onPressed: controls.asked("end", "") }
                        }
                    }
                    Item {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 12
                        visible: foot.holds === "asks"
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - answers.width - 16
                            Text {
                                objectName: "terminal-asks"
                                width: parent.width
                                textFormat: Text.PlainText
                                text: words.i18nc("a command in a terminal", "%1 is still running", foot.held)
                                elide: Text.ElideMiddle
                                color: tone.text
                                font.pixelSize: Letters.within(14, 22)
                                font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: words.i18n("Ending the terminal stops it.")
                                elide: Text.ElideRight
                                color: tone.text
                                opacity: 0.66
                                font.pixelSize: Letters.within(13, 20)
                            }
                        }
                        Row {
                            id: answers
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 8
                            Pill { objectName: "terminal-keep"; text: words.i18nc("@action:button leaves a command running", "Keep it"); onPressed: { controls.open = false; controls.asked("keep", ""); } }
                            Pill { objectName: "terminal-end-now"; text: words.i18nc("@action:button ends a running command", "End it"); main: true; onPressed: controls.asked("endNow", "") }
                        }
                    }
                }
            }

            // No terminal to show: what happened, and what to do.
            Rectangle {
                objectName: "terminal-message"
                anchors.fill: parent
                visible: controls.message !== ""
                radius: 12
                color: tone.card
                // The edge lies on the fill, as the terminal's own does.
                Rectangle {
                    anchors.fill: parent
                    radius: 12
                    color: "transparent"
                    border.width: 1
                    border.color: tone.wash(0.24)
                }
                // What it says stays as it goes.
                Connections {
                    target: controls
                    function onMessageChanged() { if (controls.message !== "") says.about = controls.message; }
                }
                Column {
                    id: says
                    property string about: controls.message
                    readonly property bool missing: about === "missing"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 460)
                    spacing: 6
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: says.missing ? words.i18n("No terminal app yet") : words.i18n("The terminal stopped")
                        color: tone.text
                        font.pixelSize: Letters.size(20)
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: !says.missing ? words.i18n("It closed by itself. What it was running has ended too.")
                            : shop.visible ? words.i18n("Pick one from the shop and this button opens it.")
                            : words.i18n("Install one and this button opens it.")
                        color: tone.text
                        opacity: 0.66
                        font.pixelSize: Letters.size(16)
                        bottomPadding: 12
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 10
                        Pill {
                            objectName: "terminal-dismiss"
                            text: says.missing ? words.i18nc("@action:button", "Not now") : words.i18nc("@action:button", "Close")
                            onPressed: controls.asked("dismiss", "")
                        }
                        Pill {
                            id: shop
                            objectName: "terminal-shop"
                            visible: says.missing && controls.applet.hasShop()
                            text: words.i18nc("@action:button", "Open the shop")
                            main: true
                            onPressed: { controls.applet.openShop(); controls.asked("dismiss", ""); }
                        }
                        Pill {
                            objectName: "terminal-again"
                            visible: !says.missing
                            text: words.i18n("New terminal")
                            main: true
                            onPressed: controls.asked("new", "")
                        }
                    }
                }
            }
        }
    }
}
