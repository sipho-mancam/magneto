import QtQuick
import ".."

Canvas {
    id: root
    objectName: "waveform"
    property var samples: []
    property bool active: false
    function displayAmplitude(value) {
        return Math.min(1, Math.abs(value) * 4)
    }
    onSamplesChanged: requestPaint()
    onActiveChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.strokeStyle = active ? Theme.cyan : Theme.cyanDim
        ctx.lineWidth = 1
        if (samples.length < 2 || !active) {
            ctx.beginPath()
            ctx.moveTo(0, height / 2)
            ctx.lineTo(width, height / 2)
            ctx.stroke()
        } else {
            ctx.globalAlpha = 0.35
            ctx.beginPath()
            ctx.moveTo(0, height / 2)
            ctx.lineTo(width, height / 2)
            ctx.stroke()
            ctx.globalAlpha = 1
            var bars = Math.max(1, Math.floor(width / 3))
            for (var i = 0; i < bars; ++i) {
                var start = Math.floor(i * samples.length / bars)
                var end = Math.max(start + 1, Math.floor((i + 1) * samples.length / bars))
                var peak = 0
                for (var j = start; j < Math.min(end, samples.length); ++j)
                    peak = Math.max(peak, root.displayAmplitude(samples[j]))
                var amplitude = peak * height * 0.45
                var x = (i + 0.5) * width / bars
                ctx.beginPath()
                ctx.moveTo(x, height / 2 - amplitude)
                ctx.lineTo(x, height / 2 + amplitude)
                ctx.stroke()
            }
        }
    }
}
