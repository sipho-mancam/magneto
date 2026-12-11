import QtQuick
import ".."

Item {
    id: root
    objectName: "orb"
    property bool listening: false
    property color orbColor: Theme.cyan
    property real phase: 0
    implicitWidth: 450
    implicitHeight: 450

    Timer {
        interval: 33
        repeat: true
        running: root.visible
        onTriggered: root.phase = (root.phase + Math.PI * 2 / 45) % (Math.PI * 2)
    }

    onPhaseChanged: orbCanvas.requestPaint()
    onOrbColorChanged: orbCanvas.requestPaint()
    onListeningChanged: orbCanvas.requestPaint()

    Canvas {
        id: orbCanvas
        anchors.fill: parent

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var size = Math.min(width, height)
            if (size <= 0)
                return

            var cx = width / 2
            var cy = height / 2
            var radius = size * 0.355
            var t = root.phase
            var color = root.orbColor
            var strength = root.listening ? 1.0 : 0.9
            function tint(alpha) {
                return Qt.rgba(color.r, color.g, color.b, alpha * color.a * strength)
            }
            function wave(a, layer) {
                return Math.sin(a * 3 + t + layer * 1.3) * 0.038
                     + Math.sin(a * 5 - t * 2 + layer * 0.7) * 0.022
                     + Math.sin(a * 9 + t * 3 + layer) * 0.009
            }
            function noise(n) {
                var v = Math.sin(n * 127.1 + 19.19) * 43758.5453
                return v - Math.floor(v)
            }

            var glow = ctx.createRadialGradient(cx, cy, 0, cx, cy, radius * 1.4)
            glow.addColorStop(0, tint(0.09))
            glow.addColorStop(0.65, tint(0.045))
            glow.addColorStop(1, tint(0))
            ctx.fillStyle = glow
            ctx.fillRect(0, 0, width, height)
            ctx.translate(cx, cy)

            ctx.lineWidth = Math.max(0.6, size / 650)
            ctx.strokeStyle = tint(0.16)
            for (var tick = 0; tick < 48; ++tick) {
                var tickAngle = tick * Math.PI * 2 / 48 + t * 0.25
                ctx.beginPath()
                ctx.arc(0, 0, size * 0.46, tickAngle,
                        tickAngle + (tick % 4 === 0 ? 0.045 : 0.012))
                ctx.stroke()
            }

            for (var strand = 0; strand < 11; ++strand) {
                ctx.beginPath()
                for (var step = 0; step <= 240; ++step) {
                    var angle = step * Math.PI * 2 / 240
                    var spread = (strand - 5) * 0.011
                    var r = radius * (1 + wave(angle, strand * 0.45) + spread
                                      + 0.03 * Math.sin(angle * 4 - t + strand))
                    var x = Math.cos(angle) * r
                    var y = Math.sin(angle) * r
                    if (step === 0)
                        ctx.moveTo(x, y)
                    else
                        ctx.lineTo(x, y)
                }
                ctx.closePath()
                ctx.lineWidth = Math.max(0.6, size / 650)
                ctx.strokeStyle = tint(strand % 3 === 0 ? 0.58 : 0.23)
                ctx.stroke()
            }

            ctx.beginPath()
            ctx.lineWidth = Math.max(0.5, size / 850)
            ctx.strokeStyle = tint(0.13)
            for (var link = 0; link < 900; ++link) {
                var linkAngle = link * Math.PI * 2 / 900
                var fold = Math.sin(linkAngle * 4 - t) * 0.035
                var inner = radius * (1 + wave(linkAngle, 0) - 0.04 + fold)
                var outerAngle = linkAngle + 0.012 * Math.sin(linkAngle * 5 + t)
                var outer = radius * (1 + wave(outerAngle, 1.4) + 0.04 - fold)
                ctx.moveTo(Math.cos(linkAngle) * inner, Math.sin(linkAngle) * inner)
                ctx.lineTo(Math.cos(outerAngle) * outer, Math.sin(outerAngle) * outer)
            }
            ctx.stroke()

            ctx.fillStyle = tint(0.5)
            var dotSize = Math.max(0.7, size / 500)
            for (var i = 0; i < 3500; ++i) {
                var a = noise(i + 1) * Math.PI * 2
                var layer = noise(i + 1701) * 2 - 1
                var particleRadius = radius * (1 + wave(a, layer)
                                              + layer * 0.11 * (0.35 + 0.65 * noise(i + 3401)))
                ctx.fillRect(Math.cos(a) * particleRadius, Math.sin(a) * particleRadius,
                             dotSize, dotSize)
            }

            var coreRadius = radius * (0.18 + 0.025 * Math.sin(t))
            var coreGlow = ctx.createRadialGradient(0, 0, 0, 0, 0, coreRadius * 2.4)
            coreGlow.addColorStop(0, tint(0.12))
            coreGlow.addColorStop(0.5, tint(0.045))
            coreGlow.addColorStop(1, tint(0))
            ctx.fillStyle = coreGlow
            ctx.fillRect(-coreRadius * 2.4, -coreRadius * 2.4, coreRadius * 4.8, coreRadius * 4.8)
            ctx.lineWidth = Math.max(0.6, size / 700)
            ctx.strokeStyle = tint(0.38)
            ctx.beginPath()
            ctx.arc(0, 0, coreRadius, 0, Math.PI * 2)
            ctx.stroke()
            ctx.strokeStyle = tint(0.08)
            ctx.beginPath()
            ctx.arc(0, 0, coreRadius * 1.65, 0, Math.PI * 2)
            ctx.stroke()

            ctx.fillStyle = tint(0.3)
            for (var row = -8; row <= 8; ++row) {
                for (var column = -8; column <= 8; ++column) {
                    var px = (column + (row % 2) * 0.5) / 9
                    var py = row / 9
                    if (px * px + py * py < 0.88) {
                        var shimmer = 0.7 + 0.3 * Math.sin(t * 2 + row + column)
                        ctx.fillRect(px * coreRadius, py * coreRadius,
                                     dotSize * shimmer, dotSize * shimmer)
                    }
                }
            }
        }
    }
}
