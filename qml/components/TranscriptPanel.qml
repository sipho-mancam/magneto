import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

HudPanel {
    id: root
    property var commandModel
    property bool listening: false

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "LIVE TRANSCRIPT"
                color: Theme.cyan
                font.family: Theme.monoFont
                font.pixelSize: 11
                font.letterSpacing: 2
            }
            Item { Layout.fillWidth: true }
            Text {
                text: commandList.count + " COMMANDS"
                color: Theme.muted
                font.family: Theme.monoFont
                font.pixelSize: 9
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

        Text {
            Layout.fillWidth: true
            visible: commandList.count === 0
            text: "MAGNETO  ·  READY\n\nStart live transcription to see detected commands."
            color: Theme.secondary
            font.family: Theme.displayFont
            font.pixelSize: 12
            lineHeight: 1.4
            wrapMode: Text.WordWrap
        }

        ListView {
            id: commandList
            objectName: "commandList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 16
            model: root.commandModel
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            onCountChanged: if (count > 0) positionViewAtEnd()

            delegate: Column {
                required property int index
                required property string commandText
                required property string commandState
                required property string responseText
                required property string responseState
                width: commandList.width
                spacing: 6
                Text {
                    width: parent.width
                    text: "COMMAND " + (index + 1) + "  ·  " + commandState.toUpperCase()
                    color: Theme.cyan
                    font.family: Theme.monoFont
                    font.pixelSize: 9
                    font.letterSpacing: 1
                    wrapMode: Text.WordWrap
                }
                Text {
                    objectName: "commandText" + index
                    width: parent.width
                    text: commandText.length ? commandText
                          : commandState === "Listening" || commandState.indexOf("ranscribing") >= 0
                            ? "Waiting for transcription..." : ""
                    color: Theme.text
                    font.family: Theme.displayFont
                    font.pixelSize: 12
                    lineHeight: 1.35
                    wrapMode: Text.WordWrap
                }
                Text {
                    visible: responseState.length > 0
                    width: parent.width
                    text: responseState.toUpperCase()
                    color: Theme.cyan
                    font.family: Theme.monoFont
                    font.pixelSize: 9
                    font.letterSpacing: 1
                    wrapMode: Text.WordWrap
                }
                Text {
                    objectName: "responseText" + index
                    visible: responseText.length > 0
                    width: parent.width
                    text: responseText
                    textFormat: Text.PlainText
                    color: Theme.secondary
                    font.family: Theme.displayFont
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: root.listening ? "LIVE INPUT" : "MIC OFF"
                color: root.listening ? Theme.cyan : Theme.muted
                font.family: Theme.monoFont
                font.pixelSize: 10
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "VAD  /  2S SILENCE"
                color: Theme.muted
                font.family: Theme.monoFont
                font.pixelSize: 9
            }
        }
    }
}
