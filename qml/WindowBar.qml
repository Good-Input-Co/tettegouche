/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import co.goodinput.topbar
import org.kde.ki18n
import "../topbar"

// The bar along the top of a mode's own window, as every Good Input app has
// it: the mode's icon, its search in the middle, the window's buttons. Where
// nothing else on the desktop names the window, its name stands by the icon.
TopBar {
    id: bar
    readonly property KI18nContext phrases: KI18nContext { translationDomain: "tettegouche" }
    required property Item page
    required property SearchColors tone
    window: page.Window.window
    name: window ? window.title : ""
    named: !WindowMenu.namedElsewhere && width >= 900
    ink: tone.primaryText
    ground: tone.surface
    wash: tone.controlHover
    press: tone.controlPressed
    words: ({
        menu: phrases.i18n("%1, window menu", name),
        minimize: phrases.i18n("Minimize"),
        maximize: phrases.i18n("Maximize"),
        restore: phrases.i18n("Restore size"),
        close: phrases.i18n("Close")
    })

    // Search stands in the middle of a wide window and takes the room of a
    // narrow one, all but a piece of bar to hold the window by: where it starts,
    // from the window's left edge, and its width.
    readonly property int spare: 56
    readonly property real fieldWidth: width >= 900 ? 500 : width - before - after - 8 - spare
    readonly property real fieldX: width >= 900 ? Math.round((width - fieldWidth) / 2) : before + 8
}
