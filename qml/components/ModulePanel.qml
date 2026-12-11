import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."
import "../services"

HudPanel {
    id: root
    property int activeModule: 0
    property var newsProvider: demoService
    property var mailProvider: demoService
    property var musicProvider: demoService
    readonly property var modules: [
        { name: "Browser", sub: "LATEST NEWS", icon: "▣" },
        { name: "Email", sub: "INTELLIGENCE", icon: "✉" },
        { name: "Music", sub: "FOCUS PLAYLIST", icon: "♪" },
        { name: "Code", sub: "PROJECT ASSISTANT", icon: "</>" }
    ]
    DemoServices { id: demoService }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Repeater {
                model: root.modules
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    objectName: "moduleTab" + index
                    Layout.fillWidth: true
                    Layout.preferredHeight: 76
                    color: root.activeModule === index ? "#181eeed7" : "transparent"
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Text { text: modelData.icon; color: root.activeModule === index ? Theme.cyan : Theme.secondary; font.pixelSize: 15 }
                        Text { text: modelData.name; color: root.activeModule === index ? Theme.cyan : Theme.text; font.pixelSize: 11; font.bold: true }
                        Text { text: modelData.sub; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 8 }
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom; width: parent.width; height: root.activeModule === index ? 2 : 1
                        color: root.activeModule === index ? Theme.cyan : Theme.border
                    }
                    MouseArea { anchors.fill: parent; onClicked: root.activeModule = index }
                }
            }
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            currentIndex: root.activeModule
            NewsModule { service: root.newsProvider }
            MailModule { service: root.mailProvider }
            MusicModule { service: root.musicProvider }
            Item {
                Text {
                    anchors.centerIn: parent
                    text: "PROJECT ASSISTANT / NOT AVAILABLE"
                    color: Theme.muted
                    font.family: Theme.monoFont
                    font.pixelSize: 10
                }
            }
        }
    }
}
