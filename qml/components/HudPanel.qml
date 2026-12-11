import QtQuick
import ".."

Rectangle {
    id: root
    color: Theme.panel
    border.color: Theme.border
    border.width: 1
    radius: 2

    Rectangle {
        x: -1; y: -1; width: 14; height: 1
        color: Theme.cyan
    }
    Rectangle {
        x: -1; y: -1; width: 1; height: 14
        color: Theme.cyan
    }
    Rectangle {
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.rightMargin: -1; anchors.bottomMargin: -1
        width: 14; height: 1
        color: Theme.cyan
    }
    Rectangle {
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.rightMargin: -1; anchors.bottomMargin: -1
        width: 1; height: 14
        color: Theme.cyan
    }
}
