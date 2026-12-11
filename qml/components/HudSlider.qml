import QtQuick
import QtQuick.Controls.Basic
import ".."

Slider {
    id: control
    implicitHeight: 24
    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2
        width: control.availableWidth
        height: 2
        color: Theme.border
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            color: Theme.cyanDim
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + (control.availableHeight - height) / 2
        width: 9
        height: 9
        rotation: 45
        color: Theme.cyan
    }
}
