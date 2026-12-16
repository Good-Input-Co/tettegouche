// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// The suite's field face (Itasca 2.0): a sunk well, somewhere to put
// something. One shade a step below the sheet, dark along its top edge and
// catching the light along its bottom. It stays the same well while it holds
// the keys; the glyph and the words brighten instead. Search, Notes in
// Search and the Files window all draw their field with this one face.
Item {
    id: well

    required property QtObject colors
    property real radius: height / 2
    // Holding the keys or the words: the well no longer lightens on hover.
    property bool lit: false
    readonly property bool hovered: hover.hovered

    FlatKey {
        anchors.fill: parent
        radius: well.radius
        fill: well.hovered && !well.lit ? well.colors.fieldHoverFill : well.colors.fieldFill
        topLine: well.colors.fieldTopLine
        bottomLine: well.colors.fieldBottomLine
        sunk: true
        softLine: well.colors.fieldSoftLine
        aboveLine: well.colors.fieldAboveLine
    }
    HoverHandler {
        id: hover
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        cursorShape: Qt.IBeamCursor
    }
}
