import QtQuick
import ".."

Item {
    id: root

    property string jarvisState: "standby"
    property real audioLevel: 0.0 // 0.0 - 1.0 live microphone or speech amplitude
    property url orbSource: Qt.resolvedUrl("../assets/jarvis-orb.gif")

    readonly property var meta: JarvisTheme.stateMeta(jarvisState)
    readonly property color ringColor: meta.color
    readonly property real targetScale: meta.scale + (audioLevel * 0.08)

    implicitWidth: 280
    implicitHeight: 280

    property real phase: 0

    NumberAnimation on phase {
        from: 0
        to: Math.PI * 2
        duration: root.jarvisState === "processing" ? 3200 : 12000
        loops: Animation.Infinite
        running: true
    }

    onPhaseChanged: hudRings.requestPaint()
    onAudioLevelChanged: hudRings.requestPaint()
    onJarvisStateChanged: hudRings.requestPaint()

    // Outer ambient glow + reactive HUD rings
    Canvas {
        id: hudRings
        anchors.fill: parent
        renderStrategy: Canvas.Threaded

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)

            var cx = width / 2
            var cy = height / 2
            var maxR = Math.min(width, height) * 0.48
            var col = root.ringColor.toString()

            // Ambient radial halo
            var grad = ctx.createRadialGradient(cx, cy, maxR * 0.15, cx, cy, maxR)
            grad.addColorStop(0.0, Qt.rgba(root.ringColor.r, root.ringColor.g, root.ringColor.b, 0.22 + root.audioLevel * 0.20))
            grad.addColorStop(0.65, Qt.rgba(root.ringColor.r, root.ringColor.g, root.ringColor.b, 0.07))
            grad.addColorStop(1.0, "rgba(0,0,0,0)")
            ctx.fillStyle = grad
            ctx.beginPath()
            ctx.arc(cx, cy, maxR, 0, Math.PI * 2)
            ctx.fill()

            // Outer dashed telemetry ring (slow rotation)
            ctx.save()
            ctx.translate(cx, cy)
            ctx.rotate(root.phase)
            ctx.strokeStyle = Qt.rgba(root.ringColor.r, root.ringColor.g, root.ringColor.b, 0.28)
            ctx.lineWidth = 1.2
            var outerR = maxR * 0.92
            for (var i = 0; i < 36; i++) {
                var a0 = (i / 36) * Math.PI * 2
                var a1 = a0 + (i % 3 === 0 ? 0.08 : 0.03)
                ctx.beginPath()
                ctx.arc(0, 0, outerR, a0, a1)
                ctx.stroke()
            }
            ctx.restore()

            // Counter-rotating inner arc segments
            ctx.save()
            ctx.translate(cx, cy)
            ctx.rotate(-root.phase * 1.4)
            ctx.strokeStyle = Qt.rgba(root.ringColor.r, root.ringColor.g, root.ringColor.b, 0.55)
            ctx.lineWidth = 1.6
            var innerR = maxR * (0.78 + root.audioLevel * 0.06)
            for (var j = 0; j < 4; j++) {
                var startA = j * (Math.PI / 2) + 0.18
                ctx.beginPath()
                ctx.arc(0, 0, innerR, startA, startA + 0.65)
                ctx.stroke()
            }
            ctx.restore()

            // Pulse wave when listening, responding, or executing
            if (root.jarvisState !== "standby") {
                var pulseProgress = (root.phase / (Math.PI * 2)) % 1.0
                var pulseR = maxR * (0.62 + pulseProgress * 0.36)
                ctx.strokeStyle = Qt.rgba(root.ringColor.r, root.ringColor.g, root.ringColor.b, (1.0 - pulseProgress) * 0.45)
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.arc(cx, cy, pulseR, 0, Math.PI * 2)
                ctx.stroke()
            }
        }
    }

    // Central animated particle orb container
    Item {
        id: orbHolder
        anchors.centerIn: parent
        width: Math.min(parent.width, parent.height) * 0.72
        height: width
        scale: root.targetScale

        Behavior on scale {
            NumberAnimation {
                duration: 240
                easing.type: Easing.OutBack
            }
        }

        // Circular clip via Rectangle + layer / rounded mask
        Rectangle {
            id: orbMask
            anchors.fill: parent
            radius: width / 2
            color: JarvisTheme.bgVoid
            clip: true

            AnimatedImage {
                id: orbGif
                anchors.centerIn: parent
                width: parent.width * 1.24
                height: parent.height * 1.24
                source: root.orbSource
                fillMode: Image.PreserveAspectCrop
                playing: true
                smooth: true
                speed: root.jarvisState === "processing" ? 1.6
                     : root.jarvisState === "responding" ? 1.35
                     : root.jarvisState === "listening" ? 1.2
                     : 0.9

                RotationAnimation on rotation {
                    from: 0
                    to: 360
                    duration: 18000
                    loops: Animation.Infinite
                    running: root.jarvisState === "processing"
                }
            }

            // State color tint overlay for seamless Executing (amber) / Active transitions
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: root.jarvisState === "executing" ? JarvisTheme.accentAmber : root.ringColor
                opacity: root.jarvisState === "executing" ? 0.22 : (root.audioLevel * 0.14)
                Behavior on opacity { NumberAnimation { duration: 220 } }
                Behavior on color { ColorAnimation { duration: 260 } }
            }

            // Soft vignette rim to blend orb smoothly into the obsidian cockpit
            Canvas {
                anchors.fill: parent
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    var cx = width / 2
                    var cy = height / 2
                    var r = width / 2
                    var g = ctx.createRadialGradient(cx, cy, r * 0.56, cx, cy, r)
                    g.addColorStop(0.0, "rgba(3,10,12,0)")
                    g.addColorStop(0.82, "rgba(3,10,12,0.55)")
                    g.addColorStop(1.0, "rgba(3,10,12,1)")
                    ctx.fillStyle = g
                    ctx.fillRect(0, 0, width, height)
                }
            }
        }
    }
}
