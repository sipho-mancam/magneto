import QtQuick
import ".."

Rectangle {
    id: root

    property color accentColor: JarvisTheme.primary
    property int bracketLength: 14
    property int bracketThickness: 1

    color: JarvisTheme.bgPanel
    border.color: JarvisTheme.borderSubtle
    border.width: 1
    radius: 2

    // Subtle vertical depth gradient
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: parent.radius
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#141EEED7" }
            GradientStop { position: 0.18; color: "transparent" }
            GradientStop { position: 1.0; color: "#1002080A" }
        }
    }

    // Top-left HUD corner bracket
    Rectangle {
        x: -1; y: -1
        width: root.bracketLength
        height: root.bracketThickness
        color: root.accentColor
    }
    Rectangle {
        x: -1; y: -1
        width: root.bracketThickness
        height: root.bracketLength
        color: root.accentColor
    }

    // Bottom-right HUD corner bracket
    Rectangle {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -1
        anchors.bottomMargin: -1
        width: root.bracketLength
        height: root.bracketThickness
        color: root.accentColor
    }
    Rectangle {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -1
        anchors.bottomMargin: -1
        width: root.bracketThickness
        height: root.bracketLength
        color: root.accentColor
    }
}
