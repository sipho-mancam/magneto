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

    NumberAnimation on phase {
        from: 0; to: 6.28318530718
        duration: 4000
        loops: Animation.Infinite
    }
    onPhaseChanged: rings.requestPaint()

    Canvas {
        id: rings
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var cx = width / 2, cy = height / 2
            var r = Math.min(width, height) * 0.48
            var glow = ctx.createRadialGradient(cx, cy, r * 0.2, cx, cy, r)
            glow.addColorStop(0, "rgba(30,238,215,0.12)")
            glow.addColorStop(1, "rgba(3,10,12,0)")
            ctx.fillStyle = glow
            ctx.fillRect(0, 0, width, height)
            ctx.translate(cx, cy)
            ctx.rotate(root.phase)
            ctx.strokeStyle = "rgba(30,238,215,0.22)"
            ctx.lineWidth = 1
            for (var i = 0; i < 48; ++i) {
                var a = i * Math.PI * 2 / 48
                ctx.beginPath()
                ctx.arc(0, 0, r * 0.97, a, a + (i % 4 === 0 ? 0.045 : 0.012))
                ctx.stroke()
            }
            ctx.rotate(-root.phase * 1.6)
            ctx.strokeStyle = "rgba(30,238,215,0.30)"
            for (var j = 0; j < 4; ++j) {
                ctx.beginPath()
                ctx.arc(0, 0, r * 0.86, j * Math.PI / 2 + 0.1, j * Math.PI / 2 + 0.95)
                ctx.stroke()
            }
        }
    }

    AnimatedImage {
        id: orbImage
        objectName: "orbImage"
        anchors.centerIn: parent
        width: Math.min(parent.width, parent.height) * 0.77
        height: width
        source: "../assets/jarvis-orb.gif"
        fillMode: Image.PreserveAspectCrop
        cache: false
        playing: true
        speed: 4.0
        smooth: true
    }

    Canvas {
        anchors.fill: orbImage
        onPaint: {
            var ctx = getContext("2d")
            var radius = width / 2
            var vignette = ctx.createRadialGradient(radius, radius, radius * 0.68,
                                                    radius, radius, radius)
            vignette.addColorStop(0, "rgba(3,10,12,0)")
            vignette.addColorStop(0.82, "rgba(3,10,12,0.55)")
            vignette.addColorStop(1, "#030a0c")
            ctx.fillStyle = vignette
            ctx.fillRect(0, 0, width, height)
        }
    }
}
