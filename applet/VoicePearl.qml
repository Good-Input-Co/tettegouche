/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.kirigami as Kirigami

// Search by voice, one tap (docs/VOICE.md). At rest it is a pearl beside the
// dot, drawn as the dock's own are: in a 24 unit square, its mark filling the
// 20 from 2 to 22 as the dot does, a faint cradle under one lit piece. While
// it listens the lit piece grows into the key it is, and the pearl's island
// comes out over the band beside it with what is heard and what came of it.
Item {
    id: pearl
    required property QtObject colors
    // PearlVoice: the listening and what came of it.
    property var voice: null
    // The dot at the widget's end: the island comes out to the left.
    property bool atEnd: false
    // The room from the dot to the widget's other side, and whether the
    // widget grows to the island where that is less.
    property real room: 0
    property bool roomy: false
    property bool animated: true
    // The host's own place for the pearl further along its row, or null to
    // stand beside the dot. The island comes out beside the dot either way.
    property Item place: null
    signal tapped()

    readonly property alias key: key
    readonly property alias hovered: hover.hovered
    readonly property int restWidth: place ? 0 : 44
    // What the island keeps clear at the pearl's end.
    readonly property int inset: place ? 12 : 48
    // The island ends 4 short of the pearl's own 44, and is 320 long.
    readonly property int full: 324
    // Beside a full dock there is no room for the words. There it shows the
    // wave or the app's picture alone, and the host says the words above the
    // band, whole.
    readonly property bool tight: !roomy && room < 250
    readonly property string above: !tight || !out ? "" : said !== "" ? said : lastLine
    // How far past the pearl's place it comes.
    readonly property int reach: tight && !listening && !lastNamed ? 0
        : tight && place ? (lastNamed && !listening ? Math.min(room, 56) : client.hearing ? Math.min(room, 82) : 0)
        : Math.max(0, (roomy ? full : Math.min(full, room, tight ? 122 : full)) - restWidth)

    readonly property var client: voice ? voice.client : null
    readonly property bool listening: !!client && client.listening
    readonly property bool finishing: !!client && client.finishing
    readonly property string outcome: voice ? voice.outcome : ""
    readonly property bool out: listening || finishing || outcome !== ""
    readonly property string said: listening || finishing ? client.words : ""
    readonly property string line: listening ? (client.hearing ? i18n("Listening…") : i18n("Getting ready…"))
        : outcome === "opening" ? i18n("Opening %1", voice.name)
        : outcome === "open" ? i18n("%1 is already open", voice.name)
        : outcome === "stayed" ? i18n("%1 didn't come forward", voice.name)
        : outcome === "nothing" ? i18n("Didn't catch that")
        : outcome === "mic" ? i18n("No microphone")
        : outcome === "stopped" ? i18n("Listening stopped. Try again.") : ""
    // What it said last stays while the island closes.
    property string lastLine: ""
    property bool lastNamed: false
    onLineChanged: if (line !== "") {
        lastLine = line;
        lastNamed = outcome === "opening" || outcome === "open" || outcome === "stayed";
    }

    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)); }

    property real grown: out ? reach : 0
    Behavior on grown {
        enabled: pearl.animated
        NumberAnimation { duration: pearl.ms(320); easing.type: Easing.OutCubic }
    }
    width: restWidth + grown

    KeyFace {
        id: island
        objectName: "voice-island"
        colors: pearl.colors
        height: Math.min(36, parent.height)
        anchors.verticalCenter: parent.verticalCenter
        x: pearl.atEnd ? 0 : 4
        width: parent.width - 4
        opacity: pearl.out ? 1 : 0
        visible: opacity > 0
        Behavior on opacity {
            enabled: pearl.animated
            NumberAnimation { duration: pearl.ms(200); easing.type: Easing.OutCubic }
        }
        // Said to a screen reader as it changes.
        Accessible.role: Accessible.StaticText
        Accessible.name: pearl.said !== "" ? pearl.said : pearl.lastLine

        // The words from the far end to the wave or the pearl. They run out of
        // sight there first, so the newest are always in view.
        Item {
            id: words
            objectName: "voice-island-words"
            readonly property int near: pearl.inset + (pearl.tight ? 0 : water.visible ? water.width + 10 : soundKey.visible ? soundKey.width + 8 : 0)
            x: pearl.atEnd ? 16 : near
            width: Math.max(0, parent.width - 16 - near)
            height: parent.height
            clip: true
            readonly property int newest: pearl.said.lastIndexOf(" ") + 1
            readonly property bool over: !pearl.tight && pearl.said !== "" && row.width > width
            Row {
                id: row
                x: words.over ? words.width - width : 0
                anchors.verticalCenter: parent.verticalCenter
                Kirigami.Icon {
                    id: appIcon
                    objectName: "voice-island-icon"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: pearl.said === "" && pearl.lastNamed && !pearl.listening && !pearl.finishing
                    source: visible && pearl.voice ? pearl.voice.icon : ""
                    width: 20
                    height: 20
                }
                Item { width: 10; height: 1; visible: appIcon.visible }
                Text {
                    visible: !pearl.tight
                    objectName: "voice-island-line"
                    anchors.verticalCenter: parent.verticalCenter
                    width: pearl.said !== "" ? implicitWidth
                        : Math.min(implicitWidth, words.width - (appIcon.visible ? 30 : 0))
                    elide: pearl.said !== "" ? Text.ElideNone : Text.ElideRight
                    textFormat: Text.PlainText
                    text: pearl.said !== "" ? pearl.said.slice(0, words.newest) : pearl.lastLine
                    color: pearl.said === "" && !appIcon.visible ? pearl.colors.wash(0.66) : pearl.colors.text
                    font.pixelSize: Letters.within(14, 30)
                    font.weight: Font.DemiBold
                }
                Text {
                    visible: !pearl.tight
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: pearl.said.slice(words.newest)
                    color: pearl.finishing ? pearl.colors.text : pearl.colors.wash(0.58)
                    font.pixelSize: Letters.within(14, 30)
                    font.weight: Font.DemiBold
                    Behavior on color { ColorAnimation { duration: pearl.ms(120) } }
                }
            }
            Rectangle {
                visible: words.over
                width: 28
                height: parent.height - 2
                y: 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: island.fill }
                    GradientStop { position: 1; color: Qt.rgba(island.fill.r, island.fill.g, island.fill.b, 0) }
                }
            }
        }
        VoiceWater {
            id: water
            objectName: "voice-island-water"
            anchors.verticalCenter: parent.verticalCenter
            x: pearl.atEnd ? parent.width - pearl.inset - width : pearl.inset
            width: pearl.tight ? Math.max(0, Math.min(94, island.width - 16 - pearl.inset)) : 94
            height: 28
            level: pearl.listening ? pearl.client.level : 0
            // Left out where the island is too short for both.
            flowing: pearl.listening && pearl.client.hearing && (pearl.reach > 200 || (pearl.tight && width > 20))
            drifts: pearl.animated && Kirigami.Units.longDuration > 1
            ink: pearl.colors.text
            Behavior on opacity { NumberAnimation { duration: pearl.ms(200); easing.type: Easing.OutCubic } }
        }
        // No microphone to hear with: the way to where one is chosen.
        VoiceSoundKey {
            id: soundKey
            objectName: "voice-island-sound"
            colors: pearl.colors
            voice: pearl.voice
            visible: pearl.outcome === "mic" && !pearl.tight
            anchors.verticalCenter: parent.verticalCenter
            x: pearl.atEnd ? parent.width + 4 - pearl.inset - width : pearl.inset - 4
        }
    }

    Item {
        id: key
        objectName: "voice-pearl-key"
        parent: pearl.place || pearl
        x: pearl.place ? (parent.width - width) / 2 : pearl.atEnd ? parent.width - width : 0
        width: 44
        height: parent ? parent.height : 0
        activeFocusOnTab: pearl.visible
        Accessible.role: Accessible.Button
        Accessible.name: pearl.listening ? i18n("Stop listening") : i18n("Search by voice")
        Accessible.onPressAction: pearl.tapped()
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape && pearl.out) pearl.voice.forget();
            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                if (!event.isAutoRepeat) pearl.tapped();
            } else if (!pearl.listening) return;
            event.accepted = true;
        }

        Rectangle {
            anchors.centerIn: parent
            width: 32
            height: 32
            radius: 16
            color: "transparent"
            border.width: 2
            border.color: pearl.colors.wash(0.6)
            visible: key.activeFocus && !pearl.out
        }

        Item {
            id: mark
            objectName: "voice-pearl-mark"
            // How far open the pearl is drawn, in the pearls' own time.
            property real openness: pearl.listening ? 1 : 0
            Behavior on openness {
                enabled: pearl.animated
                NumberAnimation { duration: pearl.ms(360); easing.type: Easing.OutCubic }
            }
            function between(rest, open) { return rest + (open - rest) * openness; }
            // Ghost White as every pearl, but dark on a light scheme's island.
            readonly property bool inked: pearl.out && !pearl.place && !pearl.colors.dark
            anchors.centerIn: parent
            width: 24
            height: 24
            opacity: press.pressed ? 0.7 : hover.hovered || pearl.listening ? 1 : 0.92
            scale: press.pressed ? 0.94 : 1
            Behavior on opacity {
                enabled: pearl.animated
                NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
            }
            Behavior on scale {
                enabled: pearl.animated
                NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
            }
            SuiteIcon {
                objectName: "voice-pearl-cradle"
                anchors.fill: parent
                glyph: "voice-cradle"
                ink: mark.inked ? pearl.colors.text : "#F8F8FF"
                opacity: 0.5 * Math.max(0, 1 - 2 * mark.openness)
            }
            // At rest 10 by 15, one curve with the cradle and 2 clear of it
            // all round; listening, the 28 disc of a lit key.
            Rectangle {
                objectName: "voice-pearl-lit"
                x: mark.between(7, -2)
                y: mark.between(2, -2)
                width: mark.between(10, 28)
                height: mark.between(15, 28)
                radius: width / 2
                gradient: Gradient {
                    GradientStop { position: 0; color: mark.inked ? pearl.colors.text : "#FFFFFF" }
                    GradientStop { position: 0.55; color: mark.inked ? pearl.colors.text : "#F4F4FA" }
                    GradientStop { position: 1; color: mark.inked ? pearl.colors.text : "#DCDCE4" }
                }
            }
            SuiteIcon {
                objectName: "voice-pearl-glyph"
                anchors.centerIn: parent
                glyph: "mic"
                ink: mark.inked ? pearl.colors.ground : "#141414"
                width: 16
                height: 16
                opacity: Math.max(0, 2 * mark.openness - 1)
                visible: opacity > 0
            }
        }
        HoverHandler {
            id: hover
            cursorShape: Qt.PointingHandCursor
        }
        MouseArea {
            id: press
            objectName: "voice-pearl-press"
            anchors.fill: parent
            preventStealing: true
            onClicked: pearl.tapped()
        }
    }
}
