/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick
import QtQuick.Effects
import org.kde.kirigami as Kirigami

Item {
    id: suiteIcon
    required property string glyph
    // The glyphs are drawn in Ghost White and shown as drawn on a dark ground;
    // on a light one they are recoloured to the theme's text.
    property color ink: tone.text
    // Drawn in that ink on a dark ground too, for a glyph with a color of
    // its own to say, such as a warning's.
    property bool inked: false
    implicitWidth: 20
    implicitHeight: 20

    SearchColors {
        id: tone
        theme: suiteIcon.Kirigami.Theme
    }

    Image {
        objectName: "suiteIconImage"
        anchors.fill: parent
        // Lucide's glyphs, and the suite's own marks beside them: the Notes
        // mark and the Shuffle window set, whose names start "shuffle-".
        source: Qt.resolvedUrl("../assets/icons/"
            + (suiteIcon.glyph === "notes" || suiteIcon.glyph.startsWith("shuffle-") ? "suite/" : "lucide/")
            + suiteIcon.glyph + ".svg")
        fillMode: Image.PreserveAspectFit
        smooth: true
        layer.enabled: !tone.dark || suiteIcon.inked
        layer.effect: MultiEffect {
            colorization: 1.0
            colorizationColor: suiteIcon.ink
        }
    }
}
