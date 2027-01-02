/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n

pragma ComponentBehavior: Bound

// Under the field while the Helpers chip is shown and nothing is typed:
// the upkeep cards Split Rock's Core lists, as tiles, so nobody has to
// remember a Helper's name to find it. One row stands up front, and the rest
// wait one click below, behind a pill that says how many. The person decides
// which are where and in what order: Edit, a carry, or a tile's own menu. A
// tap opens that Helper on its own, as Enter on its row in Search does.
Item {
    id: helpersRow
    objectName: "helpers-row"
    required property Item launcher
    required property SearchColors tone
    required property KI18nContext words
    required property Item searchField

    readonly property var helpers: launcher.helpers
    readonly property var results: launcher.searchResults
    // The heading stands where Home's does, and one row of tiles with its
    // line takes exactly what Home's Recent apps take: in Search these three
    // are Home's own, so the two tabs can only have one height. The tiles take
    // what the heading and the line leave, 80, and stand 12 apart both ways.
    property real gap: 24
    property real headHeight: 40
    property real rowReach: 156
    readonly property real headInset: 12
    readonly property real tilesY: 34
    readonly property real tileGap: 12
    readonly property real tileHeight: rowReach - tilesY - 8 - 34
    readonly property real narrowTile: Letters.room(96)
    // One full row up front until the person says otherwise.
    readonly property int upFront: 7
    // The width the tiles are laid out in: the row's own, never wider than
    // Search's floating sheet holds, so Expand keeps the same rows, centred.
    property real maxRowWidth: Infinity
    readonly property real rowWidth: Math.min(width, maxRowWidth)
    // Seven to a row, or as many as a narrow window holds, sharing its width.
    readonly property int perRow: Math.max(2, Math.min(upFront, Math.floor((rowWidth + tileGap) / (narrowTile + tileGap))))
    readonly property real tileWidth: Math.max(1, Math.floor((rowWidth - (perRow - 1) * tileGap) / perRow))
    readonly property real blockWidth: perRow * (tileWidth + tileGap) - tileGap
    readonly property real blockX: Math.max(0, Math.round((width - blockWidth) / 2))
    readonly property real headX: Math.max(0, Math.round((width - rowWidth) / 2)) + headInset
    // The height there is for them; past it they scroll.
    property real roomHeight: Infinity
    // What shows of that now: less while the keys stand over the sheet.
    property real shownHeight: Infinity

    // The order Search starts with: the everyday ones, and Add the app store
    // while the computer has none.
    readonly property var usual: ["update", "appstore", "install", "apps", "space", "tidy", "health", "layouts"]
    // Which Helpers are up front and which below, by id, in order. A Helper
    // the person has not placed joins the end below, so an update never
    // changes the row they made.
    // One Core sets aside, as Bring your things where nothing is left to
    // bring, has a tile only while editing, or once the person put it up
    // front; its words find it either way.
    readonly property var asides: helpersRow.helpers.filter(h => h.aside === true).map(h => h.id)
    readonly property var settled: {
        const hidden = helpersRow.editing ? [] : helpersRow.asides
        const ids = helpersRow.helpers.map(h => h.id).filter(id => helpersRow.asides.indexOf(id) < 0)
            .concat(helpersRow.asides)
        const kept = helpersRow.results.helpersUpFront || []
        const here = id => ids.indexOf(id) >= 0
        let row = (kept.length > 0 ? kept : helpersRow.usual).filter(here)
        if (kept.length === 0) {
            row = row.slice(0, helpersRow.upFront)
            for (const id of ids)
                if (row.length < helpersRow.upFront && row.indexOf(id) < 0 && helpersRow.asides.indexOf(id) < 0) row.push(id)
        }
        const below = (helpersRow.results.helpersBelow || []).filter(id => here(id) && row.indexOf(id) < 0)
        for (const id of ids)
            if (row.indexOf(id) < 0 && below.indexOf(id) < 0) below.push(id)
        if (row.length === 0 && below.length > 0) row.push(below.shift())
        return {row: row, below: below.filter(id => hidden.indexOf(id) < 0)}
    }
    // While a tile is carried, the order it would leave.
    property var draft: null
    readonly property var order: draft || settled
    readonly property var row: order.row
    readonly property var below: order.below
    readonly property bool arranged: (results.helpersUpFront || []).length > 0

    property bool expanded: false
    property bool editing: false
    readonly property bool open: (expanded || editing) && (editing || below.length > 0)

    // What Core has something serious to say about, by id; those one click
    // below are named beside the pill, so none is missed for being there.
    readonly property var needs: results.helperNeeds || ({})
    readonly property var needing: below.filter(id => needs[id] !== undefined)
    // The Helpers that came with an update and have not been looked at.
    readonly property var fresh: {
        const known = helpersRow.results.helpersKnown || []
        return known.length === 0 ? [] : helpersRow.below.filter(id => known.indexOf(id) < 0 && helpersRow.asides.indexOf(id) < 0)
    }

    // What the tiles lie on, whose coordinates a carry is told in.
    readonly property alias floor: sheet

    function rowsOf(count) { return Math.ceil(count / helpersRow.perRow) }
    readonly property real pitch: tileHeight + tileGap
    // The line under the row: its pills 34 high inside a 44 touch.
    readonly property real lineY: tilesY + rowsOf(row.length) * pitch - 9
    readonly property real lineHeight: 44
    readonly property real belowY: lineY + lineHeight + 3
    readonly property int belowRows: open ? Math.max(1, rowsOf(below.length)) : 0
    // How tall it is, which sizes the sheet at rest.
    readonly property real naturalHeight: open ? belowY + belowRows * pitch - tileGap : leadHeight
    // The first group and the line under it, whose pills lead to all else.
    readonly property real leadHeight: lineY + lineHeight - 5
    readonly property real wantedHeight: Math.min(naturalHeight, Math.max(0, roomHeight))
    readonly property bool scrolls: naturalHeight > height + 0.5

    // Lucide's glyph for each Helper, all drawn alike; one Core lists that
    // has none of its own takes the wrench.
    readonly property var glyphs: ({
        "appstore": "shopping-bag",
        "install": "download",
        "apps": "layout-grid",
        "update": "refresh-cw",
        "space": "hard-drive",
        "health": "heart-pulse",
        "changes": "undo-2",
        "tidy": "folder-down",
        "settings": "settings",
        "restore": "history",
        "protector": "shield",
        "report": "message-square-warning",
        "backup": "archive",
        "bring": "luggage",
        "pc": "laptop-minimal-check",
        "community": "users",
        "layouts": "panels-top-left",
        "quickActions": "zap"
    })
    function glyphFor(id) {
        return glyphs[id] || "wrench"
    }
    function titleOf(id) {
        const helper = helpersRow.helpers.find(h => h.id === id)
        return helper ? helper.title : ""
    }

    x: 0
    y: searchField.y + searchField.height + gap
    width: parent.width
    height: Math.min(wantedHeight, Math.max(0, shownHeight))
    clip: scrolls
    opacity: launcher.helpersShown && launcher.query.text.length === 0
        && !launcher.drawerOpen && !launcher.modeOpen && !launcher.applicationLaunchPending ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: launcher.ms(120); easing.type: Easing.OutCubic } }
    visible: opacity > 0
    enabled: opacity > 0.5

    // Each time the Helpers show, the rest start tucked away, and typing
    // ends an edit.
    Connections {
        target: helpersRow.launcher
        function onHelpersShownChanged() {
            if (!helpersRow.launcher.helpersShown) helpersRow.settle()
        }
    }
    readonly property bool typed: launcher.query.text.length > 0
    onTypedChanged: if (typed) stopEditing()
    onExpandedChanged: expanded ? Qt.callLater(reveal) : seen()
    onHelpersChanged: {
        letGo(false)
        learn()
    }
    Component.onCompleted: learn()

    // The first list counts as seen, and so do those that come and go with
    // what the computer has: only one an update brings later is new.
    readonly property var comeAndGo: ["appstore", "protector", "report", "bring", "layouts", "quickActions", "settings"]
    function learn() {
        if (helpersRow.helpers.length > 0 && (helpersRow.results.helpersKnown || []).length === 0)
            helpersRow.results.knowHelpers(helpersRow.helpers.map(h => h.id).concat(helpersRow.comeAndGo))
    }
    // Opened where there is no room for them all, the line goes up to the
    // top at most, so the first of the rest show under it.
    function reveal() {
        if (!expanded || !scrolls) return
        revealing.to = Math.max(view.contentY, Math.min(lineY, naturalHeight - height))
        revealing.restart()
    }
    function seen() {
        if (helpersRow.fresh.length > 0) helpersRow.results.knowHelpers(helpersRow.fresh)
    }
    function settle() {
        letGo(false)
        editing = false
        expanded = false
        tileMenu.close()
    }
    function stopEditing() {
        if (!editing) return
        letGo(false)
        const inside = focusInside()
        editing = false
        expanded = false
        seen()
        if (inside) editPill.forceActiveFocus(Qt.OtherFocusReason)
    }
    // Escape steps back once: from a carry, from Edit, then from the rest.
    function stepBack() {
        if (carried !== "") letGo(false)
        else if (editing) stopEditing()
        else if (expanded && below.length > 0) {
            const inside = focusInside()
            expanded = false
            if (inside) morePill.forceActiveFocus(Qt.OtherFocusReason)
        } else return false
        return true
    }
    function say(what) { helpersRow.Accessible.announce(what, Accessible.Polite) }

    // Keeps an order as the person's. A Helper not listed now, such as
    // Layouts while Core is away, keeps the side and the place it was at.
    function keep(row, below) {
        moving.restart()
        const withGone = (now, kept) => {
            const all = now.slice();
            (kept || []).forEach((id, at) => {
                if (row.indexOf(id) < 0 && below.indexOf(id) < 0) all.splice(Math.min(at, all.length), 0, id)
            })
            return all
        }
        helpersRow.results.keepHelperOrder(withGone(row, helpersRow.results.helpersUpFront),
                                           withGone(below, helpersRow.results.helpersBelow))
    }
    function putBack() {
        moving.restart()
        helpersRow.results.keepHelperOrder([], [])
        say(helpersRow.words.i18n("The Helpers are as they first were"))
    }
    // The order with one Helper at a place among the others, or null where
    // it would leave nothing up front.
    function placed(from, id, up, index) {
        const row = from.row.filter(other => other !== id)
        const below = from.below.filter(other => other !== id)
        const into = up ? row : below
        into.splice(Math.max(0, Math.min(index, into.length)), 0, id)
        return row.length > 0 ? {row: row, below: below} : null
    }
    function isUp(id) { return helpersRow.row.indexOf(id) >= 0 }
    function flip(id) {
        const up = isUp(id)
        const next = placed(helpersRow.settled, id, !up, up ? 0 : helpersRow.row.length)
        if (!next) {
            say(helpersRow.words.i18n("One Helper always stays in the row"))
            return
        }
        keep(next.row, next.below)
        say(up ? helpersRow.words.i18nc("@info %1 is a Helper's name", "%1 is one click below", titleOf(id))
               : helpersRow.words.i18nc("@info %1 is a Helper's name", "%1 shows in the row", titleOf(id)))
    }
    function activate(id) {
        if (editing) flip(id)
        else launcher.openHelper(id)
    }
    // Enter in the empty field: done with an edit, or the first Helper.
    function submit() {
        if (editing) stopEditing()
        else if (row.length > 0) launcher.openHelper(row[0])
    }

    // One tile in the hand: it follows, and the others make room.
    property string carried: ""
    // The carry began the edit, so one that moves nothing ends it again.
    property bool carryBegan: false
    property point hand
    property point grip
    function pickUp(id, at) {
        const tile = tileFor(id)
        if (!tile) return
        tileMenu.close()
        grip = Qt.point(at.x - tile.x, at.y - tile.y)
        hand = at
        carryBegan = !editing
        editing = true
        draft = {row: settled.row, below: settled.below}
        carried = id
    }
    function carryTo(at) {
        if (carried === "") return
        hand = at
        // Outside Search it has no place to go to, and let go of there it
        // stays where it was.
        const held = helpersRow.parent.mapFromItem(sheet, at.x, at.y), edge = launcher.contentInset
        if (held.x < -edge || held.x > helpersRow.parent.width + edge || held.y > helpersRow.parent.height + edge) {
            draft = settled
            return
        }
        const middleX = at.x - grip.x + tileWidth / 2, middleY = at.y - grip.y + tileHeight / 2
        const up = middleY < lineY + lineHeight / 2
        const column = Math.max(0, Math.min(perRow - 1, Math.floor((middleX - blockX) / (tileWidth + tileGap))))
        const line = Math.max(0, Math.floor((middleY - (up ? tilesY : belowY)) / pitch))
        const next = placed(draft, carried, up, line * perRow + column)
        if (next && (next.row.join() !== draft.row.join() || next.below.join() !== draft.below.join())) draft = next
    }
    function letGo(kept) {
        if (carried === "") return
        const id = carried, next = draft
        moving.restart()
        carried = ""
        if (kept && (next.row.join() !== settled.row.join() || next.below.join() !== settled.below.join())) {
            keep(next.row, next.below)
            say(whereIs(id))
        } else if (carryBegan) editing = false
        draft = null
    }
    function whereIs(id) {
        const up = isUp(id), group = up ? row : below
        return up ? helpersRow.words.i18nc("@info a Helper's name, then its place", "%1, shown, %2 of %3", titleOf(id), group.indexOf(id) + 1, group.length)
            : helpersRow.words.i18nc("@info a Helper's name, then its place", "%1, one click below, %2 of %3", titleOf(id), group.indexOf(id) + 1, group.length)
    }

    // The keys: arrows walk the tiles, and with Shift take one along.
    function tileFor(id) {
        for (let i = 0; i < tiles.count; ++i)
            if (tiles.itemAt(i) && tiles.itemAt(i).tileId === id) return tiles.itemAt(i)
        return null
    }
    function focusInside() {
        const focused = helpersRow.Window.activeFocusItem
        for (let item = focused; item; item = item.parent) if (item === helpersRow) return true
        return false
    }
    function show(item) {
        revealing.stop()
        const top = item.mapToItem(sheet, 0, 0).y
        view.contentY = Math.max(0, Math.min(Math.max(view.contentY, top + item.height + 4 - view.height),
            Math.max(0, top - 4), Math.max(0, view.contentHeight - view.height)))
    }
    function walk(id, along, down, take) {
        const up = isUp(id), group = up ? row : below, other = up ? below : row
        const at = group.indexOf(id)
        const to = at + along + down * perRow
        // Past a group's edge, up and down go on in the other one.
        const crosses = down !== 0 && (to < 0 || to >= group.length) && (take || open) && (down > 0) === up
        const column = at % perRow
        if (take) {
            editing = true
            const next = to >= 0 && to < group.length ? placed(settled, id, up, to)
                : crosses ? placed(settled, id, !up, up ? column : (rowsOf(row.length) - 1) * perRow + column) : null
            if (!next) return
            keep(next.row, next.below)
            Qt.callLater(() => { if (tileFor(id)) show(tileFor(id)) })
            say(whereIs(id))
            return
        }
        const target = to >= 0 && to < group.length ? group[to]
            : crosses && other.length > 0 ? other[Math.min(other.length - 1, up ? column : (rowsOf(row.length) - 1) * perRow + column)] : ""
        if (target !== "") tileFor(target).forceActiveFocus(Qt.OtherFocusReason)
    }
    // Tab goes through them in the order they are seen, which is not the
    // order they were made in: the first tile up front, the line's pills,
    // the first tile below, and on.
    function stops() {
        const needed = []
        for (let i = 0; i < needPills.count; ++i) needed.push(needPills.itemAt(i))
        return [tileFor(row[0]), morePill].concat(needed, [backPill, editPill, open && below.length > 0 ? tileFor(below[0]) : null])
            .filter(item => item && item.visible)
    }
    function tabFrom(item, forward) {
        const all = stops()
        let at = all.indexOf(item)
        // From a tile further along, its group's first stands for it.
        if (at < 0) at = isUp(item.tileId) ? 0 : all.length - 1
        const next = all[at + (forward ? 1 : -1)]
        if (next) {
            next.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason)
            return
        }
        const out = (forward ? lastDoor : firstDoor).nextItemInFocusChain(forward)
        if (out) out.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason)
    }
    function openMenu(tile, byKeys) {
        tileMenu.tileId = tile.tileId
        tileMenu.openBeside(tile)
        if (byKeys) tileMenu.step(1)
    }

    // Tiles glide to a new place while the order changes, and only then: a
    // sheet growing wider carries them along at once.
    Timer { id: moving; interval: helpersRow.launcher.ms(260) }
    readonly property bool glides: editing || carried !== "" || moving.running

    component Door: Item {
        id: door
        required property var host
        property bool last: false
        activeFocusOnTab: door.host.visible
        Accessible.ignored: true
        onActiveFocusChanged: {
            if (!activeFocus) return
            const all = door.host.stops()
            if (all.length > 0) all[last ? all.length - 1 : 0].forceActiveFocus(last ? Qt.BacktabFocusReason : Qt.TabFocusReason)
        }
    }

    // A tile's carry, by one kind of pointer.
    component Carry: DragHandler {
        required property var tile
        target: null
        enabled: !tile.busy
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        function at(scene) { return tile.host.floor.mapFromItem(null, scene.x, scene.y) }
        onActiveChanged: {
            if (active) tile.host.pickUp(tile.tileId, at(centroid.scenePressPosition))
            else if (tile.inHand) tile.host.letGo(true)
        }
        onCentroidChanged: if (active) tile.host.carryTo(at(centroid.scenePosition))
        onCanceled: if (tile.inHand) tile.host.letGo(false)
    }

    // One Helper's tile.
    component Tile: Item {
        id: tile
        // The row, whose sizes, colors and launcher the tile takes.
        required property var host
        property string tileId
        property string title
        property string sub
        property string glyph
        readonly property bool up: tile.host.row.indexOf(tile.tileId) >= 0
        readonly property int place: (up ? tile.host.row : tile.host.below).indexOf(tile.tileId)
        readonly property bool inHand: tile.host.carried === tile.tileId
        readonly property bool shown: up || (tile.host.open && place >= 0)
        readonly property bool needsLook: tile.host.needs[tile.tileId] !== undefined
        readonly property bool isNew: tile.host.fresh.indexOf(tile.tileId) >= 0
        readonly property bool busy: tile.host.launcher.guestDragged || tile.host.launcher.applicationLaunchPending
        objectName: "helper-" + tileId
        width: tile.host.tileWidth
        height: tile.host.tileHeight
        x: inHand ? tile.host.hand.x - tile.host.grip.x
            : tile.host.blockX + (Math.max(0, place) % tile.host.perRow) * (tile.host.tileWidth + tile.host.tileGap)
        y: inHand ? tile.host.hand.y - tile.host.grip.y
            : (up ? tile.host.tilesY : tile.host.belowY) + Math.floor(Math.max(0, place) / tile.host.perRow) * tile.host.pitch
        z: inHand ? 2 : 0
        Behavior on x {
            enabled: tile.host.glides && !tile.inHand
            NumberAnimation { duration: tile.host.launcher.ms(220); easing.type: Easing.OutCubic }
        }
        Behavior on y {
            enabled: tile.host.glides && !tile.inHand
            NumberAnimation { duration: tile.host.launcher.ms(220); easing.type: Easing.OutCubic }
        }
        opacity: shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: tile.host.launcher.ms(120); easing.type: Easing.OutCubic } }
        visible: shown || opacity > 0
        enabled: shown
        onActiveFocusChanged: if (activeFocus) tile.host.show(tile)
        Accessible.role: Accessible.Button
        Accessible.focusable: true
        Accessible.name: tile.needsLook ? tile.host.words.i18nc("@info a Helper's name", "%1, needs a look", tile.title)
            : tile.isNew ? tile.host.words.i18nc("@info a Helper's name", "%1, new", tile.title) : tile.title
        Accessible.description: tile.host.editing
            ? (tile.up ? tile.host.words.i18n("Shown. Press to tuck it away")
                       : tile.host.words.i18n("One click below. Press to bring it back"))
            : tile.needsLook ? tile.host.needs[tile.tileId] : tile.sub
        Accessible.onPressAction: tile.host.activate(tile.tileId)
        Keys.onPressed: event => {
            const steps = {[Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1]}
            const step = steps[event.key]
            const other = event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
            if (step && !other) {
                tile.host.walk(tile.tileId, step[0], step[1], !!(event.modifiers & Qt.ShiftModifier))
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                if (!event.isAutoRepeat) tile.host.activate(tile.tileId)
            } else if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                tile.host.openMenu(tile, true)
            } else {
                return
            }
            event.accepted = true
        }
        Keys.onTabPressed: tile.host.tabFrom(tile, true)
        Keys.onBacktabPressed: tile.host.tabFrom(tile, false)
        Rectangle {
            id: tileFace
            anchors.fill: parent
            radius: tile.host.launcher.paperRadius
            // Itasca 2.0: a raised key, chosen a step brighter, no shadow.
            color: "transparent"
            scale: tileTap.pressed || tile.inHand ? 1.04 : 1
            Behavior on scale { NumberAnimation { duration: tile.host.launcher.ms(120); easing.type: Easing.OutCubic } }
            FlatKey {
                anchors.fill: parent
                radius: parent.radius
                fill: tileTap.pressed || tile.inHand ? tile.host.tone.modeKeyFill
                    : tileHover.hovered ? Qt.tint(tile.host.tone.keyFill, tile.host.tone.modeHover) : tile.host.tone.keyFill
                topLine: tile.host.tone.keyTopLine
                bottomLine: tile.host.tone.keyBottomLine
            }
            // The glyph and its name, centred together in the tile both ways,
            // whether the name takes one line or two.
            Column {
                objectName: tile.objectName + "-face"
                anchors.centerIn: parent
                width: parent.width - 8
                spacing: 8
                SuiteIcon {
                    objectName: tile.objectName + "-glyph"
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 24
                    height: 24
                    glyph: tile.glyph
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    lineHeight: Letters.size(14)
                    lineHeightMode: Text.FixedHeight
                    textFormat: Text.PlainText
                    text: tile.title
                    color: tile.host.launcher.primaryText
                    font.pixelSize: Letters.size(13)
                }
            }
            // Something to see to, in the corner Edit's mark leaves free.
            SuiteIcon {
                objectName: tile.objectName + "-needs"
                visible: tile.needsLook
                x: tile.host.editing ? 8 : parent.width - width - 8
                y: 8
                width: 15
                height: 15
                glyph: "triangle-alert"
                ink: tile.host.tone.waitingText
                inked: true
            }
            Rectangle {
                objectName: tile.objectName + "-new"
                visible: tile.isNew && !tile.needsLook && !tile.host.editing
                x: parent.width - width - 10
                y: 10
                width: 8
                height: 8
                radius: 4
                color: tile.host.tone.text
            }
            // While editing: a minus on what is up front, a plus on the rest.
            Rectangle {
                id: badge
                objectName: tile.objectName + "-badge"
                readonly property color line: tile.up ? tile.host.tone.mainText : tile.host.tone.text
                opacity: tile.host.editing && (!tile.up || tile.host.row.length > 1) ? 1 : 0
                visible: opacity > 0
                Behavior on opacity { NumberAnimation { duration: tile.host.launcher.ms(120); easing.type: Easing.OutCubic } }
                x: parent.width - width - 6
                y: 6
                width: 18
                height: 18
                radius: 9
                color: tile.up ? tile.host.tone.mainFill : tile.host.tone.controlPressed
                Rectangle { anchors.centerIn: parent; width: 8; height: 2; radius: 1; color: badge.line }
                Rectangle { anchors.centerIn: parent; width: 2; height: 8; radius: 1; color: badge.line; visible: !tile.up }
            }
        }
        // Keyboard focus alone gets an outline.
        Rectangle {
            anchors.fill: tileFace
            anchors.margins: -2
            radius: tile.host.launcher.paperRadius + 2
            color: "transparent"
            border.width: 1.5
            border.color: tile.host.tone.focusRing
            visible: tile.activeFocus
        }
        HoverHandler {
            id: tileHover
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            id: tileTap
            enabled: !tile.busy
            gesturePolicy: TapHandler.ReleaseWithinBounds
            longPressThreshold: 0.5
            // A finger's hold lifts the tile: moved, it is carried; let go,
            // its menu opens, as a place beside Files does.
            property bool held: false
            onTapped: if (!held) tile.host.activate(tile.tileId)
            onLongPressed: held = true
            onPressedChanged: {
                if (pressed) held = false
                else if (held && !tile.inHand) Qt.callLater(tile.letGoOfHold)
            }
            onCanceled: held = false
        }
        // After the drag that may have taken the hold over has had its say.
        function letGoOfHold() {
            if (!tileTap.held) return
            tileTap.held = false
            if (!tile.inHand && !tile.host.editing) tile.host.openMenu(tile, false)
        }
        TapHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            acceptedButtons: Qt.RightButton
            enabled: !tile.busy
            onTapped: tile.host.openMenu(tile, false)
        }
        Carry {
            tile: tileFace.parent
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        }
        // A finger carries at once while editing, and after a hold otherwise
        // or where the tiles scroll under it.
        Carry {
            tile: tileFace.parent
            acceptedDevices: PointerDevice.TouchScreen
            dragThreshold: tileTap.held || (tile.host.editing && !tile.host.scrolls)
                ? Qt.styleHints.startDragDistance : 32767
        }
    }

    // One pill on the line under the row.
    component LinePill: Item {
        id: pill
        required property var host
        property string text
        // What follows the words, quieter.
        property string aside
        property string glyph
        property bool warns: false
        property bool raised: true
        property bool main: false
        // A chevron at its end, turned over once open.
        property bool folds: false
        property bool unfolded: false
        // The most it may take of the line.
        property real most: Infinity
        signal activated()
        height: pill.host.lineHeight
        // The glyph, the words, what follows them and the chevron, 7 apart.
        readonly property real beside: (glyph.length > 0 ? 22 : 0) + (folds ? 22 : 0)
        readonly property real quiet: aside.length > 0 ? pillAside.implicitWidth + 7 : 0
        width: Math.min(most, Math.ceil(pillWords.implicitWidth + quiet + beside) + 28)
        Accessible.role: Accessible.Button
        Accessible.focusable: true
        Accessible.name: pill.aside.length > 0 ? pill.text + ", " + pill.aside : pill.text
        Accessible.onPressAction: pill.activated()
        Keys.onReturnPressed: pill.activated()
        Keys.onEnterPressed: pill.activated()
        Keys.onSpacePressed: pill.activated()
        Keys.onTabPressed: pill.host.tabFrom(pill, true)
        Keys.onBacktabPressed: pill.host.tabFrom(pill, false)
        onActiveFocusChanged: if (activeFocus) pill.host.show(pill)
        readonly property color words: pill.main ? pill.host.tone.mainText
            : pill.raised || pillHover.hovered ? pill.host.launcher.primaryText : pill.host.launcher.secondaryText
        FlatKey {
            y: 5
            width: parent.width
            height: 34
            visible: pill.raised || pill.main
            fill: pill.main ? pill.host.tone.mainFill
                : pillTap.pressed ? pill.host.tone.modeKeyFill
                : pillHover.hovered ? Qt.tint(pill.host.tone.keyFill, pill.host.tone.modeHover) : pill.host.tone.keyFill
            topLine: pill.main ? "transparent" : pill.host.tone.keyTopLine
            bottomLine: pill.main ? pill.host.tone.mainBottomLine : pill.host.tone.keyBottomLine
        }
        Rectangle {
            y: 5
            width: parent.width
            height: 34
            radius: 17
            visible: !pill.raised && !pill.main
            color: pillTap.pressed ? pill.host.tone.modePressed : pillHover.hovered ? pill.host.tone.modeHover : "transparent"
        }
        Row {
            id: inside
            x: 14
            height: parent.height
            spacing: 7
            // What the words may take; what follows them gives way first.
            readonly property real room: Math.max(0, pill.width - 28 - pill.beside)
            SuiteIcon {
                visible: pill.glyph.length > 0
                anchors.verticalCenter: parent.verticalCenter
                width: 15
                height: 15
                glyph: pill.glyph || "circle"
                ink: pill.warns ? pill.host.tone.waitingText : pill.host.tone.text
                inked: pill.warns
            }
            Text {
                id: pillWords
                objectName: pill.objectName + "-words"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, inside.room)
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: pill.text
                color: pill.words
                font.pixelSize: Letters.size(13)
                font.weight: Font.Medium
            }
            Text {
                id: pillAside
                visible: pill.aside.length > 0 && width > 20
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Math.max(0, inside.room - pillWords.width - 7))
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: pill.aside
                color: pill.host.launcher.secondaryText
                font.pixelSize: Letters.size(13)
            }
            SuiteIcon {
                visible: pill.folds
                anchors.verticalCenter: parent.verticalCenter
                width: 15
                height: 15
                glyph: "chevron-down"
                rotation: pill.unfolded ? 180 : 0
                Behavior on rotation { NumberAnimation { duration: pill.host.launcher.ms(200); easing.type: Easing.OutCubic } }
            }
        }
        Rectangle {
            y: 3
            x: -2
            width: parent.width + 4
            height: 38
            radius: 19
            color: "transparent"
            border.width: 1.5
            border.color: pill.host.tone.focusRing
            visible: pill.activeFocus
        }
        HoverHandler {
            id: pillHover
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            id: pillTap
            enabled: !pill.host.launcher.guestDragged && !pill.host.launcher.applicationLaunchPending
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: pill.activated()
        }
    }

    Flickable {
        id: view
        objectName: "helpers-view"
        anchors.fill: parent
        contentHeight: helpersRow.naturalHeight
        interactive: helpersRow.scrolls && helpersRow.carried === ""
        onMovementStarted: revealing.stop()
        boundsBehavior: Flickable.StopAtBounds
        // Never left past the end as it, or the room for it, changes.
        function settle() { revealing.stop(); contentY = Math.max(0, Math.min(contentY, contentHeight - height)) }
        onContentHeightChanged: settle()
        onHeightChanged: settle()

        NumberAnimation {
            id: revealing
            target: view
            property: "contentY"
            duration: helpersRow.launcher.ms(220)
            easing.type: Easing.OutCubic
        }

        Item {
            id: sheet
            width: view.width
            height: helpersRow.naturalHeight

            Door {
                id: firstDoor
                host: helpersRow
            }

            Text {
                id: label
                objectName: "helpers-label"
                x: helpersRow.headX
                height: helpersRow.headHeight
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: helpersRow.editing ? helpersRow.words.i18nc("@title the Helpers shown first", "Shown") : helpersRow.words.i18n("Helpers")
                color: helpersRow.launcher.secondaryText
                font.pixelSize: Letters.size(14)
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "helpers-hint"
                anchors.right: parent.right
                anchors.rightMargin: helpersRow.headX
                height: helpersRow.headHeight
                visible: helpersRow.editing && label.x + label.width + 24 + implicitWidth <= parent.width - helpersRow.headX
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                // Where the tiles scroll, a finger's drag is the scrolling's.
                text: helpersRow.scrolls ? helpersRow.words.i18n("Tap to move one, hold, then drag to arrange")
                    : helpersRow.words.i18n("Tap to move one, drag to arrange")
                color: helpersRow.launcher.secondaryText
                font.pixelSize: Letters.size(13)
            }

            Repeater {
                id: tiles
                model: helpersRow.helpers
                Tile {
                    required property var modelData
                    host: helpersRow
                    tileId: modelData.id
                    title: modelData.title
                    sub: modelData.sub || ""
                    glyph: helpersRow.glyphFor(modelData.id)
                }
            }

            Item {
                id: line
                objectName: "helpers-line"
                x: helpersRow.blockX
                y: helpersRow.lineY
                width: helpersRow.blockWidth
                height: helpersRow.lineHeight
                Behavior on y {
                    enabled: helpersRow.glides
                    NumberAnimation { duration: helpersRow.launcher.ms(220); easing.type: Easing.OutCubic }
                }
                Text {
                    objectName: "helpers-below-label"
                    visible: helpersRow.editing
                    x: helpersRow.headX - line.x
                    height: parent.height
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: helpersRow.words.i18nc("@title the Helpers behind the pill", "One click below")
                    color: helpersRow.launcher.secondaryText
                    font.pixelSize: Letters.size(14)
                    font.weight: Font.DemiBold
                }
                Row {
                    id: leading
                    spacing: 8
                    visible: !helpersRow.editing
                    // As many as the line has room for, by name.
                    readonly property real room: Math.max(0, trailing.x - 8 - (morePill.visible ? morePill.width + spacing : 0))
                    readonly property int most: Math.max(1, Math.min(3, Math.floor((helpersRow.blockWidth - 170) / 170)))
                    LinePill {
                        id: morePill
                        objectName: "helpers-more"
                        host: helpersRow
                        visible: helpersRow.below.length > 0
                        folds: true
                        // More need the person than the line names.
                        glyph: helpersRow.needing.length > leading.most ? "triangle-alert" : ""
                        warns: true
                        unfolded: helpersRow.expanded
                        text: helpersRow.expanded ? helpersRow.words.i18nc("@action:button shows fewer Helpers", "Less")
                            : helpersRow.words.i18ncp("@action:button shows the other Helpers", "%1 more", "%1 more", helpersRow.below.length)
                        aside: helpersRow.expanded || helpersRow.fresh.length === 0 ? ""
                            : helpersRow.fresh.length === 1 ? helpersRow.words.i18nc("@info %1 is a Helper's name", "%1 is new", helpersRow.titleOf(helpersRow.fresh[0]))
                            : helpersRow.words.i18np("%1 is new", "%1 are new", helpersRow.fresh.length)
                        Accessible.description: helpersRow.expanded ? "" : helpersRow.below.map(id => helpersRow.titleOf(id)).join(", ")
                        onActivated: helpersRow.expanded = !helpersRow.expanded
                    }
                    Repeater {
                        id: needPills
                        model: helpersRow.needing.slice(0, leading.most)
                        LinePill {
                            required property string modelData
                            objectName: "helpers-need-" + modelData
                            host: helpersRow
                            most: Math.max(0, (leading.room + 8) / Math.max(1, needPills.count) - 8)
                            glyph: "triangle-alert"
                            warns: true
                            text: helpersRow.titleOf(modelData)
                            aside: helpersRow.needs[modelData] || ""
                            onActivated: helpersRow.launcher.openHelper(modelData)
                        }
                    }
                }
                Row {
                    id: trailing
                    anchors.right: parent.right
                    spacing: 8
                    LinePill {
                        id: backPill
                        objectName: "helpers-put-back"
                        host: helpersRow
                        visible: helpersRow.editing && helpersRow.arranged
                        raised: false
                        text: helpersRow.words.i18nc("@action:button the Helpers as they first were", "Put back")
                        onActivated: {
                            const held = activeFocus
                            helpersRow.putBack()
                            if (held) editPill.forceActiveFocus(Qt.OtherFocusReason)
                        }
                    }
                    LinePill {
                        id: editPill
                        objectName: "helpers-edit"
                        host: helpersRow
                        raised: false
                        main: helpersRow.editing
                        text: helpersRow.editing ? helpersRow.words.i18nc("@action:button ends arranging the Helpers", "Done")
                            : helpersRow.words.i18nc("@action:button arrange the Helpers", "Edit")
                        Accessible.description: helpersRow.editing ? "" : helpersRow.words.i18n("Choose which Helpers show, and their order")
                        onActivated: helpersRow.editing ? helpersRow.stopEditing() : helpersRow.editing = true
                    }
                }
            }
            Text {
                objectName: "helpers-below-empty"
                visible: helpersRow.editing && helpersRow.below.length === 0
                x: helpersRow.blockX
                y: helpersRow.belowY
                width: helpersRow.blockWidth
                height: helpersRow.tileHeight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: helpersRow.words.i18n("Drop one here to tuck it away")
                color: helpersRow.launcher.secondaryText
                font.pixelSize: Letters.size(13)
            }

            Door {
                id: lastDoor
                host: helpersRow
                last: true
            }
        }
    }

    SheetMenu {
        id: tileMenu
        objectName: "helper-menu"
        property string tileId
        bounds: helpersRow.launcher
        onClosed: {
            const tile = helpersRow.tileFor(tileId)
            if (!helpersRow.visible) return
            if (tile && tile.shown) tile.forceActiveFocus(Qt.OtherFocusReason)
            else morePill.forceActiveFocus(Qt.OtherFocusReason)
        }
        SheetMenuItem {
            objectName: "helper-menu-open"
            text: helpersRow.words.i18nc("@action:inmenu", "Open")
            onTriggered: helpersRow.launcher.openHelper(tileMenu.tileId)
        }
        SheetMenuItem {
            objectName: "helper-menu-move"
            visible: !helpersRow.isUp(tileMenu.tileId) || helpersRow.row.length > 1
            text: helpersRow.isUp(tileMenu.tileId) ? helpersRow.words.i18nc("@action:inmenu puts a Helper one click below", "Tuck away")
                : helpersRow.words.i18nc("@action:inmenu", "Show in the row")
            onTriggered: helpersRow.flip(tileMenu.tileId)
        }
        SheetMenuItem {
            objectName: "helper-menu-edit"
            visible: !helpersRow.editing
            text: helpersRow.words.i18nc("@action:inmenu", "Edit Helpers")
            onTriggered: helpersRow.editing = true
        }
    }
}
