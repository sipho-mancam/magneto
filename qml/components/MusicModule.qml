import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var service
    function formatTime(seconds) {
        var minutes = Math.floor(seconds / 60)
        var remainder = Math.floor(seconds % 60)
        return minutes + ":" + (remainder < 10 ? "0" : "") + remainder
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Rectangle {
                Layout.preferredWidth: 82
                Layout.preferredHeight: 82
                color: Theme.input
                border.color: Theme.cyanDim
                Repeater {
                    model: 6
                    delegate: Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: 14 + index * 10
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: Theme.cyanDim
                        opacity: 0.6
                    }
                }
                Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: Theme.amber }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Text { text: "PLAYLIST  /  DEMO DATA"; color: Theme.amber; font.family: Theme.monoFont; font.pixelSize: 9; font.letterSpacing: 1 }
                Text { objectName: "musicTrackTitle"; Layout.fillWidth: true; text: service.currentTrack.title; color: Theme.text; font.bold: true; font.pixelSize: 16; elide: Text.ElideRight }
                Text { text: service.currentTrack.artist; color: Theme.secondary; font.pixelSize: 11 }
                Text { text: service.currentTrack.bpm + " BPM  ·  " + service.currentTrack.key; color: Theme.cyanDim; font.family: Theme.monoFont; font.pixelSize: 9 }
            }
        }
        Text {
            Layout.fillWidth: true
            text: "DEMO CONTROLS  ·  NO AUDIO PROVIDER CONNECTED"
            color: Theme.amber
            font.family: Theme.monoFont
            font.pixelSize: 9
            wrapMode: Text.WordWrap
        }
        Canvas {
            id: equalizer
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            property real phase: 0
            Timer {
                interval: 100
                repeat: true
                running: root.visible && service.playing
                onTriggered: { equalizer.phase += 0.3; equalizer.requestPaint() }
            }
            Connections { target: service; function onPlayingChanged() { equalizer.requestPaint() } }
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                var bars = 28, gap = 3, barWidth = (width - (bars - 1) * gap) / bars
                for (var i = 0; i < bars; ++i) {
                    var h = service.playing ? 4 + Math.abs(Math.sin(phase + i * 0.5) * Math.cos(i * 0.15 - phase * 0.4)) * (height - 4) : 3
                    ctx.fillStyle = Theme.cyanDim
                    ctx.fillRect(i * (barWidth + gap), height - h, barWidth, h)
                }
            }
        }
        HudSlider {
            objectName: "musicSeek"
            Layout.fillWidth: true
            from: 0
            to: service.currentTrack.duration
            value: service.position
            onMoved: service.position = value
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: root.formatTime(service.position); color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
            Item { Layout.fillWidth: true }
            Text { text: "-" + root.formatTime(service.currentTrack.duration - service.position); color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
        }
        RowLayout {
            Layout.fillWidth: true
            HudButton { objectName: "musicPrevious"; text: "|◀"; onClicked: service.previousTrack() }
            HudButton { objectName: "musicPlay"; text: service.playing ? "PAUSE" : "PLAY"; onClicked: service.playing = !service.playing }
            HudButton { objectName: "musicNext"; text: "▶|"; onClicked: service.nextTrack() }
            Item { Layout.fillWidth: true }
            Text { text: "VOLUME"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
            HudSlider { objectName: "musicVolume"; Layout.preferredWidth: 90; from: 0; to: 1; value: service.volume; onMoved: service.volume = value }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        ListView {
            id: trackList
            objectName: "musicTrackList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: service.tracks
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property int index
                required property var modelData
                objectName: "musicTrack" + index
                width: trackList.width
                height: 28
                color: index === service.trackIndex ? "#181eeed7" : "transparent"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 12
                    Text { text: ("0" + (index + 1)).slice(-2); color: Theme.cyanDim; font.family: Theme.monoFont; font.pixelSize: 9 }
                    Text { Layout.fillWidth: true; text: modelData.title; color: index === service.trackIndex ? Theme.cyan : Theme.secondary; font.pixelSize: 10; elide: Text.ElideRight }
                    Text { text: modelData.artist; color: Theme.muted; font.pixelSize: 9 }
                    Text { text: root.formatTime(modelData.duration); color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
                }
                MouseArea { anchors.fill: parent; onClicked: service.selectTrack(index) }
            }
        }
    }
}
