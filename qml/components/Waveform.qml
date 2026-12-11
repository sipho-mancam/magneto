import QtQuick
import ".."

Canvas {
    id: root
    property var samples: []
    property bool active: false
    onSamplesChanged: requestPaint()
    onActiveChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.strokeStyle = active ? Theme.cyan : Theme.cyanDim
        ctx.lineWidth = 1
        ctx.beginPath()
        if (samples.length < 2 || !active) {
            ctx.moveTo(0, height / 2)
            ctx.lineTo(width, height / 2)
        } else {
            for (var i = 0; i < samples.length; ++i) {
                var x = i * width / (samples.length - 1)
                var y = height / 2 - samples[i] * height * 0.45
                if (i === 0) ctx.moveTo(x, y)
                else ctx.lineTo(x, y)
            }
        }
        ctx.stroke()
    }
}
