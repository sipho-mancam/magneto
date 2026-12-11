import QtQuick
import QtQuick.Controls.Basic
import ".."

Button {
    id: root
    implicitHeight: 28
    implicitWidth: label.implicitWidth + 18
    padding: 6
    contentItem: Text {
        id: label
        text: root.text
        color: root.enabled ? Theme.cyan : Theme.muted
        font.family: Theme.monoFont
        font.pixelSize: 9
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        color: root.down ? "#181eeed7" : "transparent"
        border.color: root.enabled ? Theme.cyanDim : Theme.border
    }
}
