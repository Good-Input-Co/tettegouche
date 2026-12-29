/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick
import org.kde.kirigami as Kirigami
import QtQuick.Controls as C

// A menu drawn as part of the sheet it opens in: it never passes the sheet's
// edges, so nothing of it lands where a card's neighbour is or where a tap
// cannot reach it, and it wears the sheet's colours and the suite's floating
// corner, with lines a finger can hit. Its lines are SheetMenuItems.
C.Popup {
    id: menu
    // A duration at Plasma's animation speed: 1 ms when it is instant.
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    // The item whose edges the menu stays inside.
    property Item bounds: parent
    // How far up from the window's bottom the on-screen keys reach; the
    // menu keeps above them.
    property real keysReach: 0
    // The lines, in order. A row of choices above them, one with
    // isSheetMenuRow, takes Left and Right, which the menu passes on as
    // sideways.
    default property alias entries: lines.data
    signal sideways(int by)
    readonly property int edge: 8

    parent: bounds
    padding: 6
    modal: false
    dim: false
    focus: true
    closePolicy: C.Popup.CloseOnEscape | C.Popup.CloseOnPressOutside
    // As wide as its widest line that shows, so no line is cut short.
    implicitWidth: {
        let widest = 0
        for (const line of lines.children)
            if ((line.isSheetMenuItem || line.isSheetMenuRow) && line.visible)
                widest = Math.max(widest, line.implicitWidth)
        return Math.min(Math.max(180, widest + leftPadding + rightPadding), 340)
    }

    // Where it opens, in bounds: a rectangle it opens from and how. Its
    // place follows its own size, which is known only once its lines show.
    property rect from: Qt.rect(0, 0, 0, 0)
    property string side: "corner"   // corner, beside or under
    property real floor: bounds ? bounds.height - edge : 0
    x: {
        if (!bounds) return 0
        let want = from.x
        if (side === "beside")
            want = from.x + from.width + width <= bounds.width - edge ? from.x + from.width : from.x - width
        else if (side === "under")
            want = from.x + from.width - width
        return Math.max(edge, Math.min(want, bounds.width - width - edge))
    }
    y: {
        const top = side === "under" ? from.y + from.height + 4 : from.y
        const flipped = side === "under" ? from.y - 4 : from.y + from.height
        return top + height <= floor ? top : Math.max(edge, Math.min(flipped, floor) - height)
    }
    function openFrom(rect, how) {
        const window = bounds.Window.window
        const bottom = bounds.mapToItem(null, 0, bounds.height).y
        const keys = window ? Math.max(0, keysReach - (window.height - bottom)) : 0
        floor = bounds.height - keys - edge
        from = rect
        side = how
        current = -1
        open()
    }
    // Opens with its corner at a point in bounds, below and to the right of
    // it where there is room, else above or to the left.
    function openAt(x, y) { openFrom(Qt.rect(x, y, 0, 0), "corner") }
    // Opens beside a point, a finger's say: to its right, else its left, so
    // no line starts under it.
    function openNear(x, y) { openFrom(Qt.rect(x - 24, y, 48, 0), "beside") }
    // Opens beside an item: to its right, else its left, top edges level.
    function openBeside(item) { openFrom(item.mapToItem(bounds, 0, 0, item.width, item.height), "beside") }
    // Opens under an item, its right edge level with the item's.
    function openUnder(item) { openFrom(item.mapToItem(bounds, 0, 0, item.width, item.height), "under") }

    // A menu longer than its room scrolls inside it, so every line can be
    // reached in a small window or above the on-screen keys.
    height: Math.min(implicitHeight, Math.max(120, floor - edge))
    readonly property var lineItems: lines.children

    // The keys move along the lines that can be chosen.
    property int current: -1
    onCurrentChanged: {
        const line = lines.children[current]
        if (!line) return
        // The line comes clear of the fades, whose taps scroll, unless it
        // is the first or last there is.
        const fade = 36
        const most = Math.max(0, scroller.contentHeight - scroller.height)
        const low = line.y + line.height + fade - scroller.height
        const high = line.y - fade
        scroller.contentY = Math.max(0, Math.min(most, Math.min(Math.max(low, scroller.contentY), high)))
    }
    function chosenLines() {
        const out = []
        for (const line of lines.children)
            if (line.visible && line.enabled && line.isSheetMenuItem) out.push(line)
        return out
    }
    function step(by) {
        const choices = chosenLines()
        if (!choices.length) return
        // The first press goes on from the choice that is on, where one is.
        const at = current >= 0 ? choices.indexOf(lines.children[current])
            : choices.findIndex(line => line.checkable && line.checked)
        const next = at < 0 ? (by > 0 ? 0 : choices.length - 1)
            : (at + by + choices.length) % choices.length
        // The children are a list and no array, so an array's own search
        // finds nothing in them.
        for (let i = 0; i < lines.children.length; ++i)
            if (lines.children[i] === choices[next]) { current = i; return }
    }
    contentItem: Flickable {
        id: scroller
        implicitHeight: lines.implicitHeight
        contentHeight: lines.implicitHeight
        interactive: contentHeight > height + 1
        boundsBehavior: Flickable.StopAtBounds
        clip: interactive
        Column {
            id: lines
            width: scroller.width
            spacing: 2
            focus: true
            Keys.onUpPressed: menu.step(-1)
            Keys.onDownPressed: menu.step(1)
            Keys.onLeftPressed: menu.sideways(-1)
            Keys.onRightPressed: menu.sideways(1)
            Keys.onReturnPressed: if (menu.current >= 0) lines.children[menu.current].choose()
            Keys.onEnterPressed: if (menu.current >= 0) lines.children[menu.current].choose()
        }
        // The lines fade where more lie past that edge, and a mark at the
        // side says how far along they are.
        // A tap on either fade scrolls the lines by most of a page and
        // never reaches the line half-hidden under it.
        function page(by) {
            const most = Math.max(0, scroller.contentHeight - scroller.height)
            scroller.contentY = Math.max(0, Math.min(most, scroller.contentY + by * Math.max(40, scroller.height - 72)))
        }
        Rectangle {
            parent: scroller
            objectName: "menu-goes-back"
            width: parent.width; height: 36
            visible: scroller.interactive && !scroller.atYBeginning
            MouseArea {
                objectName: "menu-goes-back-tap"
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onClicked: scroller.page(-1)
            }
            SuiteIcon {
                glyph: "chevron-up"
                width: 14; height: 14
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
            }
            gradient: Gradient {
                GradientStop { position: 0; color: tone.surface }
                GradientStop { position: 1; color: Qt.rgba(tone.surface.r, tone.surface.g, tone.surface.b, 0) }
            }
        }
        Rectangle {
            parent: scroller
            width: parent.width; height: 36
            objectName: "menu-goes-on"
            visible: scroller.interactive && !scroller.atYEnd
            y: parent.height - height
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(tone.surface.r, tone.surface.g, tone.surface.b, 0) }
                GradientStop { position: 0.8; color: tone.surface }
            }
            MouseArea {
                objectName: "menu-goes-on-tap"
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onClicked: scroller.page(1)
            }
            SuiteIcon {
                glyph: "chevron-down"
                width: 14; height: 14
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
            }
        }
        Rectangle {
            parent: scroller
            visible: scroller.interactive
            x: parent.width - width
            y: 6 + scroller.visibleArea.yPosition * (parent.height - 12)
            width: 3; radius: 1.5
            height: scroller.visibleArea.heightRatio * (parent.height - 12)
            color: tone.secondaryText
            opacity: 0.6
        }
    }
    onAboutToShow: scroller.contentY = 0
    onOpened: lines.forceActiveFocus()
    Component.onCompleted: {
        for (const line of lines.children)
            if (line.isSheetMenuItem) {
                line.menu = menu
                line.width = Qt.binding(() => lines.width)
            }
    }

    background: Rectangle {
        id: face
        radius: 12
        color: tone.surface
        border.width: 1
        border.color: tone.outline
        // The sheet's colours, from the theme of the window it opens in.
        SearchColors {
            id: tone
            theme: face.Kirigami.Theme
        }
        // A press between lines stops at the menu.
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: menu.ms(120); easing.type: Easing.OutCubic }
    }
    // It goes at once: a fading menu still takes presses, and the tap that
    // follows a choice should reach what it lands on.
}
