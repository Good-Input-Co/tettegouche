/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// The raised key (Itasca 2.0): one flat shade, a light hairline along its
// top and a dark one along its bottom, no shadow. Chosen, as under the mode
// shown or a chosen child pill, it is a step brighter. It fades in and out
// where it is.
Item {
    id: key
    required property SearchColors tone
    // Whether it shows.
    property bool shown: true
    property real radius: height / 2
    // A chosen pill, a step brighter than a key at rest.
    property bool chosen: true
    // How long it takes to fade, at Plasma's animation speed.
    property int fadeDuration: 120
    opacity: shown ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: key.fadeDuration; easing.type: Easing.OutCubic } }

    FlatKey {
        id: face
        anchors.fill: parent
        radius: key.radius
        fill: key.chosen ? key.tone.modeKeyFill : key.tone.keyFill
        topLine: key.chosen ? key.tone.modeKeyTopLine : key.tone.keyTopLine
        bottomLine: key.chosen ? key.tone.modeKeyBottomLine : key.tone.keyBottomLine
        // No shadow, and nothing drawn as Search opens.
    }
}
