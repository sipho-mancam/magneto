import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

HudPanel {
    id: root
    property int activeModule: 0
    readonly property var modules: [
        { name: "Browser", sub: "LATEST NEWS", icon: "▣" },
        { name: "Email", sub: "INTELLIGENCE", icon: "✉" },
        { name: "Music", sub: "FOCUS PLAYLIST", icon: "♪" },
        { name: "Code", sub: "PROJECT ASSISTANT", icon: "</>" }
    ]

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
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            spacing: 12
            Rectangle {
                Layout.fillWidth: true; Layout.preferredHeight: 35
                color: Theme.input; border.color: Theme.border
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                    Text {
                        Layout.fillWidth: true
                        text: "magneto:// " + root.modules[root.activeModule].name.toLowerCase()
                        color: Theme.cyan; font.family: Theme.monoFont; font.pixelSize: 10
                    }
                    Text { text: "NOT CONNECTED"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: root.activeModule === 0
                spacing: 5
                Repeater {
                    model: ["ALL", "TECH", "AI", "SCIENCE", "WORLD"]
                    delegate: Rectangle {
                        required property string modelData
                        width: categoryLabel.implicitWidth + 14
                        height: 27
                        color: modelData === "ALL" ? Theme.cyan : "transparent"
                        border.color: Theme.border
                        opacity: 0.6
                        Text {
                            id: categoryLabel
                            anchors.centerIn: parent
                            text: modelData
                            color: modelData === "ALL" ? Theme.background : Theme.secondary
                            font.family: Theme.monoFont
                            font.pixelSize: 9
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                Text { text: "OFFLINE"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    objectName: "moduleHeading"
                    text: root.modules[root.activeModule].sub
                    color: Theme.cyan; font.family: Theme.monoFont; font.pixelSize: 10; font.letterSpacing: 1
                }
                Item { Layout.fillWidth: true }
                Text { text: "PLACEHOLDER"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                interactive: false
                model: 8
                delegate: Rectangle {
                    required property int index
                    width: ListView.view.width
                    height: 58
                    color: "#b3061013"
                    border.color: Theme.border
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 12
                        Text {
                            text: (index < 9 ? "0" : "") + (index + 1)
                            color: Theme.cyanDim; font.family: Theme.monoFont; font.pixelSize: 9
                            Layout.alignment: Qt.AlignTop
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Text {
                                Layout.fillWidth: true
                                text: root.modules[root.activeModule].name + " content will appear here"
                                color: Theme.secondary; font.pixelSize: 11; elide: Text.ElideRight
                            }
                            Text { text: "NOT AVAILABLE  ·  PLACEHOLDER"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 8 }
                        }
                    }
                }
            }
        }
    }
}
