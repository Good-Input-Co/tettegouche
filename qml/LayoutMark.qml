/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick
import org.kde.kirigami as Kirigami

// A saved layout as a row's icon: the map the Layouts card draws, by its
// shapes alone, since its applications' icons can't be told apart this small.
// Each display it stood on is an outline with the windows seen there in it,
// left to right, or, where none was in view, a column for each group kept
// there; a layout kept without places is one display of such columns.
Item {
    id: mark

    // The layout's groups, as Core keeps them.
    property var groups: []

    readonly property var desk: {
        const displays = [];
        for (const g of groups) {
            if (!g.display || !(g.displayWidth > 0) || !(g.displayHeight > 0)) return columns();
            let on = displays.find(d => d.name === g.display);
            if (!on) {
                on = { name: g.display, x: Number(g.displayX) || 0, y: Number(g.displayY) || 0,
                       w: g.displayWidth, h: g.displayHeight, kept: 0, windows: [] };
                displays.push(on);
            }
            ++on.kept;
            const seen = inView(g);
            if (seen) on.windows.push(seen);
        }
        for (const d of displays) if (d.windows.length === 0) d.windows = columnsOf(d.kept);
        return displays.length > 0 ? displays : columns();
    }
    // The part of a group's window within its display. A row of windows can
    // run past the display's edge, and what lies there was not seen.
    function inView(g) {
        if (!g.shown || !(g.pictureWidth > 0) || !(g.pictureHeight > 0)) return null;
        const x = Math.max(0, g.pictureX), y = Math.max(0, g.pictureY);
        const w = Math.min(1, g.pictureX + g.pictureWidth) - x, h = Math.min(1, g.pictureY + g.pictureHeight) - y;
        return w > 0.02 && h > 0.02 ? { x: x, y: y, w: w, h: h } : null;
    }
    function columnsOf(kept) {
        const count = Math.max(1, Math.min(4, kept));
        const windows = [];
        for (let i = 0; i < count; ++i) windows.push({ x: i / count, y: 0, w: 1 / count, h: 1 });
        return windows;
    }
    function columns() {
        return [{ name: "", x: 0, y: 0, w: 1280, h: 800, windows: columnsOf(groups.length) }];
    }
    readonly property real deskLeft: Math.min(...desk.map(d => d.x))
    readonly property real deskTop: Math.min(...desk.map(d => d.y))
    readonly property real across: Math.max(...desk.map(d => d.x + d.w)) - deskLeft
    readonly property real down: Math.max(...desk.map(d => d.y + d.h)) - deskTop
    readonly property real fit: Math.min(width / across, height / down)

    implicitWidth: 32
    implicitHeight: 32

    SearchColors {
        id: tone
        theme: mark.Kirigami.Theme
    }

    Repeater {
        model: mark.desk
        delegate: Rectangle {
            id: display

            required property var modelData
            // Clear of the outline by one, with one between two windows.
            readonly property real innerWidth: width - 3
            readonly property real innerHeight: height - 3

            objectName: "layout-mark-display"
            x: Math.round((mark.width - mark.across * mark.fit) / 2 + (modelData.x - mark.deskLeft) * mark.fit)
            y: Math.round((mark.height - mark.down * mark.fit) / 2 + (modelData.y - mark.deskTop) * mark.fit)
            width: Math.max(6, Math.round(modelData.w * mark.fit) - (mark.desk.length > 1 ? 1 : 0))
            height: Math.max(6, Math.round(modelData.h * mark.fit))
            radius: 3
            color: "transparent"
            border.width: 1
            border.color: tone.ghost(0.55)
            Repeater {
                model: display.modelData.windows
                delegate: Rectangle {
                    required property var modelData
                    readonly property real fromLeft: Math.round(modelData.x * display.innerWidth)
                    readonly property real fromTop: Math.round(modelData.y * display.innerHeight)

                    objectName: "layout-mark-window"
                    x: 2 + fromLeft
                    y: 2 + fromTop
                    width: Math.max(1, Math.round((modelData.x + modelData.w) * display.innerWidth) - fromLeft - 1)
                    height: Math.max(1, Math.round((modelData.y + modelData.h) * display.innerHeight) - fromTop - 1)
                    radius: 1
                    color: tone.ghost(0.9)
                }
            }
        }
    }
}
