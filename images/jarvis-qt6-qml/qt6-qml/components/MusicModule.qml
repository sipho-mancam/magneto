import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root

    property bool playing: false
    property int trackIndex: 0
    property real positionSec: 42
    property real volume: 0.72

    signal playbackStateChanged(bool isPlaying, string trackTitle)

    readonly property var tracks: [
        { title: "Arc Reactor Lullaby", artist: "Halvard Neon", dur: 247, bpm: 84, key: "D min" },
        { title: "Signal Under Ice", artist: "Mirelle Okafor", dur: 312, bpm: 92, key: "F# min" },
        { title: "Telemetry Drift", artist: "Kosuke Arai", dur: 198, bpm: 110, key: "A min" },
        { title: "Obsidian Relay", artist: "Vessel Theory", dur: 276, bpm: 76, key: "C# min" },
        { title: "Night Compile", artist: "Halvard Neon", dur: 341, bpm: 120, key: "E min" },
        { title: "Bioluminal", artist: "Sable & Tide", dur: 229, bpm: 88, key: "G maj" }
    ]

    readonly property var currentTrack: tracks[trackIndex]

    function play() {
        playing = true
        playbackStateChanged(true, currentTrack.title)
    }

    function nextTrack() {
        trackIndex = (trackIndex + 1) % tracks.length
        positionSec = 0
        playing = true
        playbackStateChanged(true, currentTrack.title)
    }

    function prevTrack() {
        trackIndex = (trackIndex - 1 + tracks.length) % tracks.length
        positionSec = 0
        playing = true
        playbackStateChanged(true, currentTrack.title)
    }

    Timer {
        interval: 1000
        running: root.playing
        repeat: true
        onTriggered: {
            if (root.positionSec + 1 >= root.currentTrack.dur) {
                root.nextTrack()
            } else {
                root.positionSec += 1
            }
        }
    }

    property real eqPhase: 0
    Timer {
        interval: 60
        running: root.playing
        repeat: true
        onTriggered: {
            root.eqPhase += 0.35
            eqCanvas.requestPaint()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Now Playing deck
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 116
            color: JarvisTheme.bgPanelAlt
            border.color: JarvisTheme.borderSubtle
            radius: 2

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 14

                // Spinning holographic disc
                Rectangle {
                    width: 82; height: 82; radius: 41
                    color: JarvisTheme.bgVoid
                    border.color: root.playing ? JarvisTheme.primary : JarvisTheme.borderSubtle
                    border.width: 1.5

                    RotationAnimation on rotation {
                        from: 0; to: 360
                        duration: 9000
                        loops: Animation.Infinite
                        running: root.playing
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: 46; height: 46; radius: 23
                        color: "transparent"
                        border.color: JarvisTheme.primaryDim
                        border.width: 1
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 12; height: 12; radius: 6
                        color: JarvisTheme.primary
                    }
                    Rectangle {
                        x: parent.width / 2 - 1; y: 6
                        width: 2; height: 14
                        color: JarvisTheme.accentAmber
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: root.playing ? "NOW STREAMING" : "PLAYLIST READY"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 9
                        font.letterSpacing: 1.6
                        color: root.playing ? JarvisTheme.primary : JarvisTheme.textMuted
                    }

                    Text {
                        Layout.fillWidth: true
                        text: root.currentTrack.title
                        elide: Text.ElideRight
                        font.family: JarvisTheme.fontDisplay
                        font.pixelSize: 16
                        font.bold: true
                        color: JarvisTheme.textPrimary
                    }

                    Text {
                        text: root.currentTrack.artist + "  ·  " + root.currentTrack.bpm + " BPM  ·  " + root.currentTrack.key
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: JarvisTheme.textSecondary
                    }

                    // Live Equalizer Canvas
                    Canvas {
                        id: eqCanvas
                        Layout.fillWidth: true
                        height: 26
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            var bars = 24
                            var gap = 3
                            var barW = (width - gap * (bars - 1)) / bars
                            for (var i = 0; i < bars; i++) {
                                var h = root.playing
                                    ? (0.2 + 0.8 * Math.abs(Math.sin(root.eqPhase + i * 0.55) * Math.cos(root.eqPhase * 0.6 - i * 0.25))) * height
                                    : 3
                                ctx.fillStyle = i % 5 === 0 ? JarvisTheme.accentAmber : JarvisTheme.primary
                                ctx.fillRect(i * (barW + gap), height - h, barW, h)
                            }
                        }
                    }
                }
            }
        }

        // Scrub bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: JarvisTheme.formatTime(root.positionSec)
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }

            Slider {
                Layout.fillWidth: true
                from: 0
                to: root.currentTrack.dur
                value: root.positionSec
                onMoved: root.positionSec = value

                background: Rectangle {
                    x: parent.leftPadding
                    y: parent.topPadding + parent.availableHeight / 2 - 1
                    width: parent.availableWidth
                    height: 2
                    color: JarvisTheme.borderSubtle
                    Rectangle {
                        width: parent.parent.visualPosition * parent.width
                        height: parent.height
                        color: JarvisTheme.primary
                    }
                }
                handle: Rectangle {
                    x: parent.leftPadding + parent.visualPosition * (parent.availableWidth - width)
                    y: parent.topPadding + parent.availableHeight / 2 - height / 2
                    width: 10; height: 10
                    rotation: 45
                    color: JarvisTheme.primaryBright
                }
            }

            Text {
                text: JarvisTheme.formatTime(root.currentTrack.dur)
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }
        }

        // Transport controls + volume
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                height: 30; width: 64
                color: "transparent"
                border.color: JarvisTheme.borderSubtle
                radius: 2
                Text {
                    anchors.centerIn: parent
                    text: "PREV"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 10
                    color: JarvisTheme.textPrimary
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.prevTrack()
                }
            }

            Rectangle {
                height: 30; width: 88
                color: JarvisTheme.primary
                radius: 2
                Text {
                    anchors.centerIn: parent
                    text: root.playing ? "PAUSE" : "PLAY"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 10
                    font.bold: true
                    color: JarvisTheme.bgVoid
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.playing = !root.playing
                        eqCanvas.requestPaint()
                        root.playbackStateChanged(root.playing, root.currentTrack.title)
                    }
                }
            }

            Rectangle {
                height: 30; width: 64
                color: "transparent"
                border.color: JarvisTheme.borderSubtle
                radius: 2
                Text {
                    anchors.centerIn: parent
                    text: "NEXT"
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 10
                    color: JarvisTheme.textPrimary
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.nextTrack()
                }
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "VOL " + Math.round(root.volume * 100) + "%"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }
        }

        // Tracklist
        ListView {
            id: trackList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: root.tracks

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle { implicitWidth: 3; radius: 2; color: JarvisTheme.primaryDim }
            }

            delegate: Rectangle {
                required property var modelData
                required property int index
                readonly property bool isActive: index === root.trackIndex

                width: trackList.width - 4
                height: 38
                color: isActive ? JarvisTheme.primaryFaint : (tMouse.containsMouse ? JarvisTheme.bgElevated : "transparent")
                border.color: isActive ? JarvisTheme.borderStrong : JarvisTheme.borderSubtle
                border.width: 1
                radius: 2

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 10

                    Text {
                        text: (index + 1 < 10 ? "0" : "") + (index + 1)
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: isActive ? JarvisTheme.primary : JarvisTheme.textMuted
                    }

                    Text {
                        Layout.fillWidth: true
                        text: modelData.title + " — " + modelData.artist
                        elide: Text.ElideRight
                        font.family: JarvisTheme.fontDisplay
                        font.pixelSize: 12
                        font.bold: isActive
                        color: isActive ? JarvisTheme.primaryBright : JarvisTheme.textPrimary
                    }

                    Text {
                        text: JarvisTheme.formatTime(modelData.dur)
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: JarvisTheme.textMuted
                    }
                }

                MouseArea {
                    id: tMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.trackIndex = index
                        root.positionSec = 0
                        root.playing = true
                        root.playbackStateChanged(true, modelData.title)
                    }
                }
            }
        }
    }
}
