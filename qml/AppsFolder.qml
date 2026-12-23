/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

// A folder in Apps, drawn as Shuffle's dock draws its own, in the look chosen
// there for all of them:
//
// - Badge: a black key holding the folder's first four applications, across
//   and then down, in the order the open folder has them.
// - Pearl: a front lit from the top down, with one grey page behind it.
// - Shuffle color: the front in the look's own colour and the page in its
//   second, under the same light.
//
// Pearl and Shuffle color wear the glyph of the kind the folder's applications
// share, or none. Without Shuffle a folder is a badge. The measures are in
// units of a 35 px tile, and the tile fills what an application's artwork
// does of the same room, 42 of 48.
Item {
    id: folder

    // The first four applications' icons.
    property var icons: []
    // The kind they share: "games", "media", and so on, or "plain".
    property string kind: "plain"
    // The dock's look and the appearance's main colour (DockFolderLook).
    property QtObject dockLook: null

    readonly property string look: dockLook ? dockLook.look : "badge"
    readonly property string mainColor: dockLook ? dockLook.mainColor : ""
    readonly property bool badge: look !== "pearl" && look !== "color"
    readonly property bool colored: look === "color"
    readonly property color accent: Kirigami.Theme.highlightColor
    readonly property color front: mainColor !== "" ? mainColor : accent
    readonly property color pearlPage: tone.suite("#7C7C80")
    readonly property color page: colored && mainColor !== "" && !Qt.colorEqual(mainColor, accent)
        ? accent : pearlPage
    // Dark on a bright front, light on a dark one.
    readonly property bool inkDark: !colored || front.r * 0.299 + front.g * 0.587 + front.b * 0.114 > 0.58
    readonly property string glyph: ({
        "games": "gamepad-2", "media": "play", "code": "code", "office": "file-text",
        "graphics": "palette", "internet": "globe", "system": "settings", "tools": "wrench"
    })[kind] || ""

    readonly property real tile: Math.round(Math.min(width, height) * 42 / 48)
    readonly property real unit: tile / 35

    SearchColors {
        id: tone
        theme: folder.Kirigami.Theme
    }

    Item {
        objectName: "apps-folder-front"
        anchors.centerIn: parent
        width: folder.tile
        height: folder.tile
        visible: !folder.badge

        Rectangle {
            x: 2.5 * folder.unit
            y: 1.5 * folder.unit
            width: 30 * folder.unit
            height: 24 * folder.unit
            radius: 4.5 * folder.unit
            color: folder.page
        }

        Shape {
            id: face
            width: 35
            height: 35
            scale: folder.unit
            transformOrigin: Item.TopLeft
            preferredRendererType: Shape.CurveRenderer

            readonly property string outline: "M0 12.2a3 3 0 0 1 3-3h8.2a4 4 0 0 1 2.9 1.25l1.6 1.7"
                + "A4 4 0 0 0 18.6 13.4H32a3 3 0 0 1 3 3V28a7 7 0 0 1-7 7H7a7 7 0 0 1-7-7z"

            // The colour, then the light over it: nothing under a pearl,
            // whose light is all there is.
            ShapePath {
                strokeWidth: -1
                fillColor: folder.colored ? folder.front : "transparent"
                PathSvg { path: face.outline }
            }
            ShapePath {
                strokeWidth: -1
                fillGradient: LinearGradient {
                    y1: 9.2
                    y2: 35
                    GradientStop { position: 0; color: folder.colored ? "#33FFFFFF" : "#FFFFFF" }
                    GradientStop { position: 0.55; color: folder.colored ? "#0DFFFFFF" : "#F4F4FA" }
                    GradientStop { position: 1; color: folder.colored ? "#1A000000" : "#DCDCE4" }
                }
                PathSvg { path: face.outline }
            }
        }

        Image {
            objectName: "apps-folder-glyph"
            visible: folder.glyph !== ""
            x: 10 * folder.unit
            y: 17 * folder.unit
            width: 15 * folder.unit
            height: width
            source: folder.glyph !== "" ? Qt.resolvedUrl("../assets/icons/lucide/" + folder.glyph
                + (folder.inkDark ? "-ink" : "") + ".svg") : ""
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
    }

    // The black key every Shuffle product's tile is: its edge light, its face,
    // and a hairline frame inside.
    Rectangle {
        objectName: "apps-folder-badge"
        anchors.centerIn: parent
        width: folder.tile
        height: folder.tile
        visible: folder.badge
        radius: width * 50.9 / 224
        gradient: Gradient {
            GradientStop { position: 0; color: "#545454" }
            GradientStop { position: 0.22; color: "#1B1B1B" }
            GradientStop { position: 1; color: "#121212" }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 0.6 * folder.unit
            radius: parent.radius - anchors.margins
            antialiasing: true
            gradient: Gradient {
                GradientStop { position: 0; color: "#1E1E1E" }
                GradientStop { position: 1; color: "#121212" }
            }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 12 * folder.unit * 35 / 224
            radius: parent.radius - anchors.margins
            color: "transparent"
            border.width: Math.max(0.6, 4 * folder.unit * 35 / 224)
            border.color: "#6A6A6E"
            antialiasing: true
        }

        Repeater {
            model: folder.badge ? Math.min(4, folder.icons.length) : 0

            delegate: Kirigami.Icon {
                required property int index

                objectName: "apps-folder-app"
                x: (4.7 + (index % 2) * 13.6) * folder.unit
                y: (4.7 + Math.floor(index / 2) * 13.6) * folder.unit
                width: 12 * folder.unit
                height: width
                source: folder.icons[index] || ""
                isMask: false
                roundToIconSize: false
            }
        }
    }
}
