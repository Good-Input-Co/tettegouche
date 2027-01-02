/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// The way to where a microphone is chosen, beside "No microphone".
Rectangle {
    id: key
    required property QtObject colors
    property var voice: null

    width: words.implicitWidth + 24
    height: 28
    radius: 14
    color: colors.wash(hover.hovered ? 0.2 : 0.12)
    Accessible.role: Accessible.Button
    Accessible.name: words.text
    Accessible.onPressAction: voice.openSoundSettings()
    Text {
        id: words
        anchors.centerIn: parent
        textFormat: Text.PlainText
        text: i18n("Sound settings")
        color: key.colors.text
        font.pixelSize: Letters.within(13, 28)
        font.weight: Font.DemiBold
    }
    HoverHandler { id: hover }
    TapHandler { margin: 6; onTapped: key.voice.openSoundSettings() }
}
