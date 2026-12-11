import QtQuick
import ".."

Item {
    id: root

    property bool active: false
    property real audioLevel: 0.0 // Bind your C++/Python QAudioSource RMS (0..1) here
    property string jarvisState: "standby"

    readonly property color waveColor: JarvisTheme.stateMeta(jarvisState).color

    implicitWidth: 320
    implicitHeight: 54

    property real tick: 0

    Timer {
        interval: 33 // ~30fps smooth HUD cadence
        running: true
        repeat: true
        onTriggered: {
            root.tick += root.active ? 0.24 : 0.08
            waveCanvas.requestPaint()
        }
    }

    Canvas {
        id: waveCanvas
        anchors.fill: parent

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)

            var midY = height / 2
            var c = root.waveColor
            var amp = root.active
                ? Math.max(0.28, root.audioLevel) * (height * 0.42)
                : (root.jarvisState === "responding" ? height * 0.26 : height * 0.06)

            // Center baseline hair
            ctx.strokeStyle = Qt.rgba(c.r, c.g, c.b, 0.16)
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(0, midY)
            ctx.lineTo(width, midY)
            ctx.stroke()

            // Draw 3 layered harmonic waves
            var layers = [
                { freq: 0.022, speed: 1.0, alpha: 0.90, width: 1.8, scale: 1.0 },
                { freq: 0.036, speed: -1.4, alpha: 0.45, width: 1.2, scale: 0.65 },
                { freq: 0.015, speed: 0.7, alpha: 0.25, width: 1.0, scale: 0.45 }
            ]

            for (var l = 0; l < layers.length; l++) {
                var layer = layers[l]
                ctx.strokeStyle = Qt.rgba(c.r, c.g, c.b, layer.alpha)
                ctx.lineWidth = layer.width
                ctx.beginPath()

                for (var x = 0; x <= width; x += 3) {
                    var norm = x / width
                    // Hann window taper so wave smoothly fades at both edges
                    var envelope = Math.sin(norm * Math.PI)
                    var yOffset = Math.sin(x * layer.freq + root.tick * layer.speed)
                                * Math.cos(x * 0.011 - root.tick * 0.45)
                                * amp * layer.scale * envelope
                    if (x === 0) {
                        ctx.moveTo(x, midY + yOffset)
                    } else {
                        ctx.lineTo(x, midY + yOffset)
                    }
                }
                ctx.stroke()
            }
        }
    }
}
