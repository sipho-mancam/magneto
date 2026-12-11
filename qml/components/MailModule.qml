import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var service
    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Text {
                Layout.fillWidth: true
                text: service.counts.unread + " UNREAD   " + service.counts.critical + " CRITICAL   " + service.counts.flagged + " FLAGGED"
                color: Theme.cyan; font.family: Theme.monoFont; font.pixelSize: 9; elide: Text.ElideRight
            }
            Text { text: "DEMO · " + service.counts.archived + " ARCHIVED"; color: Theme.amber; font.family: Theme.monoFont; font.pixelSize: 9 }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            spacing: 10
            ListView {
                id: mailList
                objectName: "mailList"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 200
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: service.messages
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    required property int index
                    required property string sender
                    required property string subject
                    required property string time
                    required property string priority
                    required property bool unread
                    required property bool flagged
                    required property bool archived
                    objectName: "mailMessage" + index
                    width: mailList.width
                    height: archived ? 0 : 70
                    visible: !archived
                    color: index === service.selectedMessage ? "#181eeed7" : "#b3061013"
                    border.color: index === service.selectedMessage ? Theme.cyanDim : Theme.border
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 8; spacing: 3
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Text { Layout.fillWidth: true; text: (unread ? "● " : "") + sender + (flagged ? " ⚑" : ""); color: Theme.text; font.pixelSize: 10; font.bold: unread; elide: Text.ElideRight }
                            Text { text: time; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 8 }
                        }
                        Text { Layout.fillWidth: true; text: subject; color: Theme.secondary; font.pixelSize: 10; elide: Text.ElideRight }
                        Text { text: priority; color: priority === "CRITICAL" ? "#ea4350" : priority === "HIGH" ? Theme.amber : Theme.cyanDim; font.family: Theme.monoFont; font.pixelSize: 8 }
                    }
                    MouseArea { anchors.fill: parent; onClicked: service.selectMessage(index) }
                }
            }
            Rectangle {
                objectName: "mailDetail"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                color: "#b3061013"
                border.color: Theme.border
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 8
                    Text {
                        objectName: "mailSubject"
                        Layout.fillWidth: true
                        text: service.currentMessage ? service.currentMessage.subject : "Select a demo message"
                        color: Theme.text; font.pixelSize: 12; font.bold: true; wrapMode: Text.WordWrap
                    }
                    Text { Layout.fillWidth: true; text: service.currentMessage ? service.currentMessage.sender + "  ·  DEMO" : ""; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9; elide: Text.ElideRight }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 5
                        HudButton {
                            objectName: "mailRead"
                            text: service.currentMessage && service.currentMessage.unread ? "MARK READ" : "MARK UNREAD"
                            enabled: service.currentMessage !== null
                            onClicked: service.updateMessage("unread", !service.currentMessage.unread)
                        }
                        HudButton {
                            objectName: "mailFlag"
                            text: service.currentMessage && service.currentMessage.flagged ? "UNFLAG" : "FLAG"
                            enabled: service.currentMessage !== null
                            onClicked: service.updateMessage("flagged", !service.currentMessage.flagged)
                        }
                        HudButton { objectName: "mailArchive"; text: "ARCHIVE"; enabled: service.currentMessage !== null; onClicked: service.archiveMessage() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                    Text {
                        Layout.fillWidth: true
                        text: service.currentMessage ? service.currentMessage.body : "No message selected."
                        color: Theme.secondary; font.pixelSize: 11; wrapMode: Text.WordWrap
                    }
                    Item { Layout.fillHeight: true }
                    TextArea {
                        objectName: "mailDraft"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 68
                        enabled: service.currentMessage !== null
                        placeholderText: "Demo draft (not sent)"
                        placeholderTextColor: Theme.muted
                        color: Theme.text
                        wrapMode: TextEdit.Wrap
                        text: service.draft
                        onTextChanged: service.draft = text
                        background: Rectangle { color: Theme.input; border.color: Theme.border }
                    }
                    Text { Layout.fillWidth: true; text: "DEMO ONLY  ·  SENDING IS NOT CONNECTED"; color: Theme.amber; font.family: Theme.monoFont; font.pixelSize: 8; wrapMode: Text.WordWrap }
                }
            }
        }
    }
}
