/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick

// A question can open right under a pointer that is still clicking, and the
// second click of a pair would answer it unread. For a moment after it opens,
// and until the clicking stops, this takes every press on it and around it, so
// an answer, or a press beside it that puts it away, is always one made after
// the question was there to read.
Item {
    id: answerHold
    property bool holding: false
    function hold() { holding = true; ending.restart() }
    anchors.fill: parent
    z: 100
    Timer {
        id: ending
        interval: Math.max(700, Qt.styleHints.mouseDoubleClickInterval + 200)
        onTriggered: answerHold.holding = false
    }
    MouseArea {
        anchors.fill: parent
        anchors.margins: -8000
        visible: answerHold.holding
        acceptedButtons: Qt.AllButtons
        preventStealing: true
        onPressed: ending.restart()
        onReleased: ending.restart()
        onWheel: wheel => wheel.accepted = true
    }
}
