/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

// The voice, as three strands of water: it lifts them gently and lets them
// settle slowly, and their drift never stops or turns back, so nothing jumps
// between one word and the next.
Canvas {
    id: water
    // How loud the voice is, from 0 to 1.
    property real level: 0
    property bool flowing: false
    // Without motion the strands lie still and only lift.
    property bool drifts: true
    property color ink: "#F8F8FF"
    // The voice, evened out.
    readonly property real calm: second
    property real first: 0
    property real second: 0
    property real drift: 0
    // Each strand: how tall, how many waves, how fast and which way, where it
    // starts, how plain.
    readonly property var strands: [[1, 1.15, 1, 0, 1], [0.62, 1.7, -0.7, 1.9, 0.5], [0.4, 2.3, 1.5, 4.1, 0.28]]

    implicitWidth: 150
    implicitHeight: 32
    opacity: flowing ? 1 : 0
    visible: opacity > 0

    function step(seconds) {
        const past = Math.min(0.05, seconds)
        const goal = flowing ? level : 0
        first += (goal - first) * (1 - Math.exp(-past / (goal > first ? 0.16 : 0.42)))
        second += (first - second) * (1 - Math.exp(-past / 0.12))
        if (drifts) drift += past * 2.6
    }
    onFlowingChanged: if (flowing) first = second = 0
    FrameAnimation {
        running: water.visible
        onTriggered: {
            water.step(frameTime)
            water.requestPaint()
        }
    }
    onPaint: {
        const pen = getContext("2d")
        pen.reset()
        const fade = pen.createLinearGradient(0, 0, width, 0)
        const clear = Qt.rgba(ink.r, ink.g, ink.b, 0)
        fade.addColorStop(0, clear)
        fade.addColorStop(0.22, ink)
        fade.addColorStop(0.78, ink)
        fade.addColorStop(1, clear)
        pen.strokeStyle = fade
        pen.lineWidth = 1.6
        pen.lineJoin = "round"
        for (const [tall, waves, speed, from, plain] of strands) {
            pen.globalAlpha = plain
            pen.beginPath()
            for (let i = 0; i <= 50; ++i) {
                const along = i / 50
                const end = Math.pow(Math.sin(Math.PI * along), 2)
                const y = height / 2 + Math.sin(along * waves * 2 * Math.PI - drift * speed + from)
                    * end * tall * second * height * 0.4
                if (i === 0) pen.moveTo(0, y)
                else pen.lineTo(along * width, y)
            }
            pen.stroke()
        }
    }
}
