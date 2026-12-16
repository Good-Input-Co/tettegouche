/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick
import org.kde.kirigami as Kirigami

// Ambient's colours, read from the theme of the item they paint, which in the
// panel is the Plasma style's. On a dark ground they are the suite's fixed
// values, so a dark style looks as it always has; on a light ground the ink
// and the ground come from the theme and every wash is that ink.
QtObject {
    id: tone
    objectName: "ambientColors"

    // The Kirigami.Theme of the item being coloured: `item.Kirigami.Theme`.
    required property QtObject theme

    readonly property color ground: theme ? theme.backgroundColor : "#141414"
    readonly property color themeInk: theme ? theme.textColor : "#F8F8FF"
    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(ground) === Kirigami.ColorUtils.Dark

    // Ghost White on dark, the theme's text colour on light.
    readonly property color text: dark ? "#F8F8FF" : themeInk
    // An island on an opaque band, and the open island's card: Piano, so a
    // sunk well has a step below it (Itasca 2.0).
    readonly property color surface: dark ? "#141414" : ground
    readonly property color card: dark ? "#141414" : ground
    // Words on a fill of the text colour.
    readonly property color textOnInk: dark ? "#000000" : ground
    // The square behind album art, or behind the player's icon without it.
    readonly property color art: dark ? "#2A2A2F" : over(0.12)
    // A paused transfer.
    readonly property color waitingText: dark ? "#F5B83D" : "#9A6700"

    // Itasca 2.0 depth: raised is something to press, sunk takes input,
    // flat is to read. Flat shades and lines on the object itself, no
    // shadow. Lines strong enough to carry the light on a bright screen
    // (J, 16 Dec): a key has a 1 px lit top edge, a 2 px shaded base and a
    // 1 px line under it; a well a 3 px shaded top inside, a 1 px line above
    // it and a 1 px lit lip below it.
    readonly property color keyFill: dark ? "#2E2E2E" : "#FFFFFF"
    readonly property color keyTopLine: dark ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(1, 1, 1, 0)
    readonly property color keyBottomLine: dark ? Qt.rgba(0, 0, 0, 0.45) : Qt.rgba(0, 0, 0, 0.20)
    readonly property color keyUnderLine: Qt.rgba(0, 0, 0, 0.35)
    // The chosen key, a step brighter.
    readonly property color chosenKeyFill: dark ? "#3A3A3A" : "#FFFFFF"
    readonly property color chosenKeyTopLine: keyTopLine
    // A sunk well, such as a field or a track.
    readonly property color sunkFill: dark ? "#0E0E0E" : over(0.05)
    readonly property color sunkShade: dark ? Qt.rgba(0, 0, 0, 0.85) : Qt.rgba(0, 0, 0, 0.16)
    readonly property color sunkShadeSoft: dark ? Qt.rgba(0, 0, 0, 0.35) : Qt.rgba(0, 0, 0, 0.07)
    readonly property color sunkAboveLine: dark ? Qt.rgba(0, 0, 0, 0.35) : Qt.rgba(0, 0, 0, 0.12)
    readonly property color sunkLip: dark ? Qt.rgba(1, 1, 1, 0.28) : Qt.rgba(1, 1, 1, 0.9)
    // The main button: Ghost White, with only its bottom line.
    readonly property color mainFill: dark ? "#F8F8FF" : themeInk
    readonly property color mainText: dark ? "#141414" : ground
    readonly property color mainBottomLine: Qt.rgba(0, 0, 0, 0.16)
    readonly property color mainWash: dark ? Qt.rgba(0.08, 0.08, 0.08, 0.10) : Qt.rgba(1, 1, 1, 0.12)
    // The one hover wash, everywhere.
    readonly property color hoverWash: dark ? Qt.rgba(1, 1, 1, 0.13) : wash(0.08)
    // A recording light: the suite's red.
    readonly property color recording: dark ? "#FF6B6B" : "#C21F1F"

    // The text colour at a given strength, for see-through washes and fills.
    function wash(alpha) {
        return Qt.rgba(text.r, text.g, text.b, alpha);
    }

    // The text colour at a given strength laid solid over the ground.
    function over(alpha) {
        return Qt.tint(ground, wash(alpha));
    }
}
