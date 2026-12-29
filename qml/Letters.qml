/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma Singleton

import QtQuick
import org.kde.kirigami as Kirigami

// The letters' sizes, grown or shrunk with the desktop's text size: Plasma's
// own 10 points is as drawn. Plasma's theme reads the font once, and Qt's
// own font says nothing as it changes; the size of icons beside labels does,
// at each change, so it is read first.
Item {
    property real points: {
        Kirigami.Units.iconSizes.sizeForLabels;
        return Qt.application.font.pointSize > 0 ? Qt.application.font.pointSize : 10;
    }
    readonly property real scale: Math.max(0.8, Math.min(1.8, points / 10))
    // Room grows with the letters and never shrinks: what is pressed keeps
    // its size.
    readonly property real roomScale: Math.max(1, scale)

    // Letters drawn at this many pixels at the usual text size.
    function size(pixels) { return Math.round(pixels * scale) }
    // The room for words: a row's height or a name's width.
    function room(pixels) { return Math.round(pixels * roomScale) }
    // Letters on a line this tall, such as a panel's: grown as far as it holds.
    function within(pixels, height) {
        return Math.min(size(pixels), Math.max(pixels, Math.floor(height / 1.37)))
    }
}
