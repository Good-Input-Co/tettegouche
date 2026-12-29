/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

pragma ComponentBehavior: Bound

// Saved sites as pills, each a site's picture and its name, laid in rows
// across the width, as many rows as the place holds; more than that go on a
// next page, slid to under the finger. Favorites take two rows in Recent
// apps' room, an opened shelf six in Recent files'. A pill leading back out
// of a folder goes first where there is one. A site the browser shows as its
// picture alone is a round tile of the pill's height, its name still read out.
// A tab group saved from the browser is one pill, its first site's picture,
// its name and how many sites it holds, with two cards of the group's colour
// peeking from behind as the browser draws a folded group; a tap opens them
// together as a group again.
ListView {
    id: pills
    required property Item launcher
    required property SearchColors tone
    // The sites and folders, as the browser's saved sites give them.
    property var items: []
    // Where it is set, the folder this row is in, and a pill back out first.
    property string backTitle: ""
    property string backName: ""
    property string namePrefix: ""
    property int rows: 2
    readonly property real pillHeight: 40
    readonly property real gap: 12
    // As Recent apps' tiles, the first row sits 12 under the heading.
    readonly property real topGap: 12
    // A site's mark: 18, so a 32-pixel picture shows at its own pixels on a 1.75 screen.
    readonly property real faceSize: 18
    readonly property real nameWidth: Letters.room(200)
    signal chosen(var node)
    signal backChosen()

    orientation: ListView.Horizontal
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    interactive: count > 1
    // A drag a little way along turns one page, as a quick flick does; a
    // short or slow one, as a mouse makes, no longer slides back.
    property real dragFrom: 0
    onDraggingChanged: {
        if (dragging) {
            pageMotion.stop()
            dragFrom = contentX
            return
        }
        const room = Math.max(1, width)
        const from = Math.round(dragFrom / room)
        const moved = contentX - dragFrom
        let to = from
        if (moved > room * 0.12 || horizontalVelocity > 400) to = from + 1
        else if (moved < -room * 0.12 || horizontalVelocity < -400) to = from - 1
        to = Math.max(0, Math.min(count - 1, to))
        cancelFlick()
        pageMotion.to = to * room
        pageMotion.restart()
    }
    NumberAnimation {
        id: pageMotion
        target: pills
        property: "contentX"
        duration: pills.launcher.ms(220)
        easing.type: Easing.OutCubic
    }

    // Measured without setting anything, so the pages' binding reads no
    // state it changes.
    FontMetrics {
        id: metrics
        font.pixelSize: Letters.size(16)
    }
    function pillWidth(title, back, iconOnly, count) {
        if (iconOnly && !back) return pillHeight
        return 16 + (back ? 16 : faceSize) + 10 + Math.min(Math.ceil(metrics.advanceWidth(title || "")), nameWidth)
            + (count > 0 ? 8 + Math.ceil(countMetrics.advanceWidth(String(count))) : 0) + 16
    }
    FontMetrics {
        id: countMetrics
        font.pixelSize: Letters.size(14)
    }
    // A saved group's pill starts 8 in, where its cards peek out.
    readonly property real cardPeek: 8
    // The pills, page by page, each with its place: filled along a row and
    // then the next, a page once the rows are full.
    readonly property var pages: {
        const all = []
        if (backTitle.length > 0) all.push({back: true, title: backTitle, index: -1})
        for (let at = 0; at < items.length; ++at) all.push({back: false, title: items[at].title, iconOnly: !!items[at].iconOnly && !items[at].group,
                                                         count: items[at].group ? (items[at].urls || []).length : 0,
                                                         node: items[at], index: at})
        const room = width
        if (room <= 0) return []
        const found = []
        let page = [], row = 0, x = 0
        for (const pill of all) {
            const lead = pill.count > 0 ? cardPeek : 0
            const w = Math.min(pillWidth(pill.title, pill.back, pill.iconOnly, pill.count), room - lead)
            if (x > 0 && x + lead + w > room) {
                ++row
                x = 0
            }
            x += lead
            if (row >= rows) {
                found.push(page)
                page = []
                row = 0
            }
            page.push(Object.assign({x: x, y: topGap + row * (pillHeight + gap), width: w}, pill))
            x += w + gap
        }
        if (page.length > 0) found.push(page)
        return found
    }
    // How many rows the first page fills, so a room may hold only those.
    readonly property int rowsUsed: {
        if (pages.length === 0 || pages[0].length === 0) return 0
        const last = pages[0][pages[0].length - 1]
        return Math.round((last.y - topGap) / (pillHeight + gap)) + 1
    }
    // The page come to, and a way to any page, for the dots that show it.
    readonly property int page: Math.round(contentX / Math.max(1, width))
    function toPage(at) {
        pageMotion.to = Math.max(0, Math.min(count - 1, at)) * width
        pageMotion.restart()
    }
    function restart() {
        pageMotion.stop()
        positionViewAtBeginning()
        contentX = 0
    }

    model: pages.length
    delegate: Item {
        id: page
        required property int index
        width: pills.width
        height: pills.height
        Repeater {
            model: pills.pages[page.index] || []
            delegate: Item {
                id: pill
                required property var modelData
                objectName: modelData.back ? pills.backName : pills.namePrefix + modelData.index
                x: modelData.x
                y: modelData.y
                width: modelData.width
                height: pills.pillHeight
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: pill.modelData.title
                Accessible.onPressAction: pill.choose()
                Keys.onReturnPressed: pill.choose()
                Keys.onEnterPressed: pill.choose()
                Keys.onSpacePressed: pill.choose()
                function choose() {
                    if (pill.modelData.back) pills.backChosen()
                    else pills.chosen(pill.modelData.node)
                }
                readonly property bool group: !pill.modelData.back && pill.modelData.count > 0
                readonly property color groupColour: pill.group && (pill.modelData.node.colour || "").length > 0
                    ? pill.modelData.node.colour : pills.tone.focusRing
                Rectangle {
                    visible: pill.group
                    x: -8
                    width: parent.width
                    height: parent.height
                    radius: height / 2
                    color: Qt.rgba(pill.groupColour.r, pill.groupColour.g, pill.groupColour.b, 0.45)
                }
                Rectangle {
                    visible: pill.group
                    x: -4
                    width: parent.width
                    height: parent.height
                    radius: height / 2
                    color: Qt.rgba(pill.groupColour.r, pill.groupColour.g, pill.groupColour.b, 0.9)
                }
                // The group's own pill is solid, so the cards show only where they peek.
                Rectangle {
                    visible: pill.group
                    anchors.fill: parent
                    radius: height / 2
                    color: pills.tone.ground
                }
                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: pillTap.pressed ? pills.tone.tilePressed
                        : pillHover.hovered ? pills.tone.tileHover : pills.tone.subtle
                    border.width: pill.activeFocus ? 1.5 : 0
                    border.color: pills.tone.focusRing
                    Behavior on color { ColorAnimation { duration: pills.launcher.ms(120) } }
                }
                SuiteIcon {
                    x: 16
                    anchors.verticalCenter: parent.verticalCenter
                    visible: pill.modelData.back
                    glyph: "chevron-left"
                    width: 16
                    height: 16
                    opacity: 0.8
                }
                SavedSiteFace {
                    x: pill.modelData.iconOnly ? (pill.width - width) / 2 : 16
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !pill.modelData.back
                    node: pill.modelData.back ? null : pill.modelData.node
                    width: pills.faceSize
                    height: pills.faceSize
                }
                Text {
                    visible: !pill.modelData.iconOnly
                    x: 16 + (pill.modelData.back ? 16 : pills.faceSize) + 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: pill.width - x - 16 - (pill.group ? countText.width + 8 : 0)
                    textFormat: Text.PlainText
                    text: pill.modelData.title
                    color: pills.launcher.primaryText
                    font.pixelSize: Letters.size(16)
                    elide: Text.ElideRight
                }
                Text {
                    id: countText
                    visible: pill.group
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: pill.group ? String(pill.modelData.count) : ""
                    color: pills.launcher.secondaryText
                    font.pixelSize: Letters.size(14)
                }
                HoverHandler {
                    id: pillHover
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    id: pillTap
                    enabled: !pills.launcher.guestDragged && !pills.launcher.applicationLaunchPending
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: pill.choose()
                }
            }
        }
    }
}
