import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

HudPanel {
    id: root

    property var transcriptModel // ListModel of { speaker, time, text }
    property bool micActive: false
    property real voiceConfidence: 97.6
    property real tokensPerSec: 13.8

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "LIVE TRANSCRIPT"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 11
                font.letterSpacing: 2.2
                color: JarvisTheme.primary
            }

            Item { Layout.fillWidth: true }

            Text {
                text: (root.transcriptModel ? root.transcriptModel.count : 0) + " EVENTS"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: JarvisTheme.borderSubtle
        }

        // Scrollable transcript list
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 14
            model: root.transcriptModel

            onCountChanged: {
                if (count > 0) positionViewAtEnd()
            }

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle {
                    implicitWidth: 3
                    radius: 2
                    color: JarvisTheme.primaryDim
                }
            }

            delegate: ColumnLayout {
                width: listView.width - 6
                spacing: 4

                RowLayout {
                    spacing: 8
                    Text {
                        text: model.speaker
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.4
                        color: model.speaker === "USER" ? JarvisTheme.accentAmber : JarvisTheme.primary
                    }
                    Text {
                        text: "· " + model.time
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: JarvisTheme.textMuted
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: model.text
                    wrapMode: Text.WordWrap
                    font.family: JarvisTheme.fontDisplay
                    font.pixelSize: 13
                    lineHeight: 1.35
                    color: model.speaker === "USER" ? JarvisTheme.textSecondary : JarvisTheme.textPrimary
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: JarvisTheme.borderSubtle
        }

        // Bottom telemetry strip
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                spacing: 2
                Text {
                    text: root.voiceConfidence.toFixed(1)
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 15
                    font.bold: true
                    color: JarvisTheme.primary
                }
                Text {
                    text: "VOICE CONF"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 9
                    color: JarvisTheme.textMuted
                }
            }

            Item { Layout.fillWidth: true }

            ColumnLayout {
                spacing: 2
                Text {
                    text: root.micActive ? "MIC" : "SIM"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 15
                    font.bold: true
                    color: root.micActive ? JarvisTheme.accentAmber : JarvisTheme.primary
                }
                Text {
                    text: "INPUT"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 9
                    color: JarvisTheme.textMuted
                }
            }

            Item { Layout.fillWidth: true }

            ColumnLayout {
                spacing: 2
                Text {
                    text: root.tokensPerSec.toFixed(1)
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 15
                    font.bold: true
                    color: JarvisTheme.primary
                }
                Text {
                    text: "TOK/S x10"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 9
                    color: JarvisTheme.textMuted
                }
            }
        }
    }
}
