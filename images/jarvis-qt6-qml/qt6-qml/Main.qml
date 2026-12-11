import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window
import "."
import "components"

ApplicationWindow {
    id: window

    visible: true
    width: 1360
    height: 780
    minimumWidth: 1040
    minimumHeight: 660
    title: "J.A.R.V.I.S. — Live AI Assistant"
    color: JarvisTheme.bgVoid

    // --- Public integration surface for your Qt 6 C++ or Python (PySide6) backend ---
    property string jarvisState: "standby"      // "standby" | "listening" | "processing" | "responding" | "executing"
    property bool micActive: false
    property real liveAudioLevel: 0.0           // Bind QAudioSource RMS amplitude (0.0 - 1.0) here
    property int activeModuleIndex: 0           // 0: Browser, 1: Email, 2: Music, 3: Code
    property string spokenHeadline: "Good evening. All systems nominal. Four modules online and awaiting instruction."

    signal commandSubmitted(string commandText)
    signal micToggled(bool active)

    function appendTranscript(speaker, text) {
        transcriptModel.append({
            speaker: speaker,
            time: Qt.formatTime(new Date(), "hh:mm:ss"),
            text: text
        })
    }

    function setAssistantResponse(text, targetModuleIndex) {
        if (targetModuleIndex !== undefined && targetModuleIndex >= 0) {
            activeModuleIndex = targetModuleIndex
        }
        spokenHeadline = text
        appendTranscript("JARVIS", text)
    }

    // Internal demo command runner (works standalone with no backend)
    property int demoPresetIdx: 0
    readonly property var presets: [
        { label: "AI News", cmd: "Brief me on the latest AI news", mod: 0, reply: "Pulling latest AI briefings into the browser module. Two priority headlines flagged." },
        { label: "Triage Inbox", cmd: "Show critical emails and draft a reply to Priya", mod: 1, reply: "Opening Priya Raman's critical migration alert and staging a concurrent index approval." },
        { label: "Focus Music", cmd: "Play my focus playlist", mod: 2, reply: "Initiating focus playlist. Now streaming Arc Reactor Lullaby by Halvard Neon." },
        { label: "Run Checks", cmd: "Run checks on sync-engine.ts", mod: 3, reply: "Running typecheck and lint on sync-engine.ts. Zero errors, two warnings detected." }
    ]

    function dispatchCommand(cmdText) {
        var clean = cmdText.trim()
        if (clean.length === 0) return

        commandSubmitted(clean)
        appendTranscript("USER", clean)
        jarvisState = "processing"
        spokenHeadline = "Analyzing directive..."

        var lower = clean.toLowerCase()
        pendingMod = activeModuleIndex
        pendingReply = "Directive acknowledged. Standing by for further instruction."
        pendingAction = ""

        if (lower.indexOf("news") >= 0 || lower.indexOf("brief") >= 0 || lower.indexOf("browser") >= 0) {
            pendingMod = 0
            pendingReply = "Pulling latest AI and tech briefings into the browser module."
            pendingAction = "news"
        } else if (lower.indexOf("mail") >= 0 || lower.indexOf("inbox") >= 0 || lower.indexOf("priya") >= 0) {
            pendingMod = 1
            pendingReply = "Surfacing Priya Raman's critical migration alert and drafting your approval."
            pendingAction = "mail"
        } else if (lower.indexOf("music") >= 0 || lower.indexOf("play") >= 0 || lower.indexOf("track") >= 0) {
            pendingMod = 2
            pendingReply = lower.indexOf("next") >= 0 || lower.indexOf("skip") >= 0
                ? "Advancing to the next track in your focus playlist."
                : "Initiating your focus playlist. Equalizer online."
            pendingAction = lower.indexOf("next") >= 0 || lower.indexOf("skip") >= 0 ? "music_next" : "music_play"
        } else if (lower.indexOf("code") >= 0 || lower.indexOf("check") >= 0 || lower.indexOf("optim") >= 0 || lower.indexOf("test") >= 0) {
            pendingMod = 3
            pendingReply = "Executing code diagnostics on sync-engine.ts in the project assistant."
            pendingAction = lower.indexOf("optim") >= 0 ? "code_optimize" : (lower.indexOf("test") >= 0 ? "code_tests" : "code_check")
        }

        processTimer.restart()
    }

    property int pendingMod: 0
    property string pendingReply: ""
    property string pendingAction: ""

    Timer {
        id: processTimer
        interval: 850
        onTriggered: {
            window.jarvisState = "executing"
            window.activeModuleIndex = window.pendingMod
            if (window.pendingAction === "news") newsMod.triggerSync("ai")
            else if (window.pendingAction === "mail") emailMod.openFirstCritical()
            else if (window.pendingAction === "music_play") musicMod.play()
            else if (window.pendingAction === "music_next") musicMod.nextTrack()
            else if (window.pendingAction === "code_check") codeMod.runAction("check")
            else if (window.pendingAction === "code_optimize") codeMod.runAction("optimize")
            else if (window.pendingAction === "code_tests") codeMod.runAction("tests")
            respondTimer.restart()
        }
    }

    Timer {
        id: respondTimer
        interval: 750
        onTriggered: {
            window.jarvisState = "responding"
            window.setAssistantResponse(window.pendingReply, window.pendingMod)
            standbyTimer.restart()
        }
    }

    Timer {
        id: standbyTimer
        interval: 2600
        onTriggered: {
            if (!window.micActive) window.jarvisState = "standby"
        }
    }

    // Live clock + simulated mic RMS pulse when mic is toggled in standalone mode
    property string currentClock: Qt.formatTime(new Date(), "hh:mm:ss")
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: window.currentClock = Qt.formatTime(new Date(), "hh:mm:ss")
    }

    Timer {
        interval: 70
        running: window.micActive || window.jarvisState === "responding"
        repeat: true
        onTriggered: {
            window.liveAudioLevel = 0.25 + Math.random() * 0.65
        }
        onRunningChanged: {
            if (!running) window.liveAudioLevel = 0.0
        }
    }

    ListModel {
        id: transcriptModel
        ListElement {
            speaker: "JARVIS"
            time: "09:42:45"
            text: "Good evening. All systems nominal. Four modules online and awaiting instruction."
        }
    }

    // Subtle HUD coordinate grid background
    Canvas {
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = "rgba(30, 238, 215, 0.045)"
            ctx.lineWidth = 1
            var step = 48
            for (var x = 0; x < width; x += step) {
                ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke()
            }
            for (var y = 0; y < height; y += step) {
                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke()
            }
        }
    }

    // Main Cockpit Layout
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Top Telemetry Bar
        RowLayout {
            Layout.fillWidth: true
            height: 36
            spacing: 14

            Text {
                text: "J.A.R.V.I.S."
                font.family: JarvisTheme.fontDisplay
                font.pixelSize: 20
                font.bold: true
                font.letterSpacing: 5.0
                color: JarvisTheme.primary
            }

            Text {
                text: "BUILD 7.4.19 / MK-LXXXV"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                font.letterSpacing: 1.4
                color: JarvisTheme.textMuted
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "CORE 35.7%    LAT 19.2MS"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 11
                color: JarvisTheme.textSecondary
            }

            RowLayout {
                spacing: 6
                Rectangle {
                    width: 7; height: 7; radius: 4
                    color: JarvisTheme.stateMeta(window.jarvisState).color
                }
                Text {
                    text: JarvisTheme.stateMeta(window.jarvisState).label
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 11
                    color: JarvisTheme.stateMeta(window.jarvisState).color
                }
            }

            Text {
                text: window.currentClock
                font.family: JarvisTheme.fontMono
                font.pixelSize: 11
                color: JarvisTheme.textSecondary
            }
        }

        // Three-column Cockpit Body
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            // LEFT COLUMN: Live Transcript
            TranscriptPanel {
                Layout.preferredWidth: 320
                Layout.minimumWidth: 270
                Layout.fillHeight: true
                transcriptModel: transcriptModel
                micActive: window.micActive
            }

            // CENTER COLUMN: Reactive Orb + Transcribed Readout + Waveform + Command Bar
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 360
                spacing: 14

                Item { Layout.fillHeight: true; Layout.maximumHeight: 24 }

                JarvisOrb {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 286
                    Layout.preferredHeight: 286
                    jarvisState: window.jarvisState
                    audioLevel: window.liveAudioLevel
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: JarvisTheme.stateMeta(window.jarvisState).code + "  /  " + JarvisTheme.stateMeta(window.jarvisState).label
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 11
                    font.letterSpacing: 3.0
                    color: JarvisTheme.stateMeta(window.jarvisState).color
                }

                // Live spoken/transcribed response headline
                Text {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 420
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: window.spokenHeadline
                    font.family: JarvisTheme.fontDisplay
                    font.pixelSize: 17
                    lineHeight: 1.35
                    color: JarvisTheme.textPrimary
                }

                // Live reactive microphone waveform
                AudioWaveform {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 400
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredHeight: 46
                    active: window.micActive
                    audioLevel: window.liveAudioLevel
                    jarvisState: window.jarvisState
                }

                // Mic button + Command Input
                RowLayout {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 410
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 10

                    Rectangle {
                        width: 44; height: 44
                        color: window.micActive ? JarvisTheme.accentAmberFaint : JarvisTheme.bgInput
                        border.color: window.micActive ? JarvisTheme.accentAmber : JarvisTheme.borderStrong
                        border.width: 1
                        radius: 2

                        Text {
                            anchors.centerIn: parent
                            text: window.micActive ? "STOP" : "MIC"
                            font.family: JarvisTheme.fontMono
                            font.pixelSize: 10
                            font.bold: true
                            color: window.micActive ? JarvisTheme.accentAmber : JarvisTheme.primary
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                window.micActive = !window.micActive
                                window.micToggled(window.micActive)
                                if (window.micActive) {
                                    window.jarvisState = "listening"
                                    window.spokenHeadline = "Listening for voice input..."
                                } else {
                                    // Demo fallback: run next preset when stopping mic in standalone mode
                                    var preset = window.presets[window.demoPresetIdx % window.presets.length]
                                    window.demoPresetIdx++
                                    window.dispatchCommand(preset.cmd)
                                }
                            }
                        }
                    }

                    HudPanel {
                        Layout.fillWidth: true
                        height: 44

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            spacing: 8

                            Text {
                                text: ">"
                                font.family: JarvisTheme.fontMono
                                font.pixelSize: 13
                                color: JarvisTheme.primary
                            }

                            TextField {
                                id: commandInput
                                Layout.fillWidth: true
                                placeholderText: "Command J.A.R.V.I.S. ..."
                                placeholderTextColor: JarvisTheme.textMuted
                                color: JarvisTheme.textPrimary
                                font.family: JarvisTheme.fontDisplay
                                font.pixelSize: 13
                                background: null
                                onAccepted: {
                                    window.dispatchCommand(text)
                                    text = ""
                                }
                            }

                            MouseArea {
                                implicitWidth: 44
                                implicitHeight: 28
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    window.dispatchCommand(commandInput.text)
                                    commandInput.text = ""
                                }
                                Text {
                                    anchors.centerIn: parent
                                    text: "SEND"
                                    font.family: JarvisTheme.fontMono
                                    font.pixelSize: 10
                                    color: JarvisTheme.primary
                                }
                            }
                        }
                    }
                }

                // Quick-command presets
                Flow {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 410
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 6

                    Repeater {
                        model: window.presets
                        delegate: Rectangle {
                            required property var modelData
                            height: 24
                            width: pTxt.implicitWidth + 16
                            color: pMouse.containsMouse ? JarvisTheme.primaryFaint : "transparent"
                            border.color: JarvisTheme.borderSubtle
                            radius: 2

                            Text {
                                id: pTxt
                                anchors.centerIn: parent
                                text: modelData.label.toUpperCase()
                                font.family: JarvisTheme.fontMono
                                font.pixelSize: 9
                                color: JarvisTheme.textSecondary
                            }

                            MouseArea {
                                id: pMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: window.dispatchCommand(modelData.cmd)
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // RIGHT COLUMN: Four Integrated Task Modules
            HudPanel {
                Layout.preferredWidth: 500
                Layout.minimumWidth: 400
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 14

                    // Module tab bar
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Repeater {
                            model: [
                                { title: "Browser", sub: "LATEST NEWS" },
                                { title: "Email", sub: "INTELLIGENCE" },
                                { title: "Music", sub: "FOCUS PLAYLIST" },
                                { title: "Code", sub: "PROJECT ASSISTANT" }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                required property int index
                                readonly property bool active: index === window.activeModuleIndex

                                Layout.fillWidth: true
                                height: 48
                                color: active ? JarvisTheme.primaryFaint : "transparent"

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.topMargin: 6
                                    anchors.bottomMargin: 6
                                    spacing: 2

                                    Text {
                                        text: modelData.title
                                        font.family: JarvisTheme.fontDisplay
                                        font.pixelSize: 13
                                        font.bold: active
                                        color: active ? JarvisTheme.primaryBright : JarvisTheme.textPrimary
                                    }
                                    Text {
                                        text: modelData.sub
                                        font.family: JarvisTheme.fontMono
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.0
                                        color: active ? JarvisTheme.primary : JarvisTheme.textMuted
                                    }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: active ? 2 : 1
                                    color: active ? JarvisTheme.primary : JarvisTheme.borderSubtle
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: window.activeModuleIndex = index
                                }
                            }
                        }
                    }

                    // Active module viewport
                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: window.activeModuleIndex

                        BrowserNewsModule {
                            id: newsMod
                            onArticleSelected: function(title) {
                                window.appendTranscript("JARVIS", "Opened briefing: " + title)
                            }
                        }

                        EmailModule {
                            id: emailMod
                            onReplyDispatched: function(recipient, replyText) {
                                window.appendTranscript("JARVIS", "Dispatched reply to " + recipient + ".")
                            }
                        }

                        MusicModule {
                            id: musicMod
                            onPlaybackStateChanged: function(isPlaying, trackTitle) {
                                window.appendTranscript("JARVIS", (isPlaying ? "Playing " : "Paused ") + trackTitle + ".")
                            }
                        }

                        CodeModule {
                            id: codeMod
                            onActionRequested: function(actionName, fileName) {
                                window.appendTranscript("JARVIS", "Ran " + actionName + " on " + fileName + ".")
                            }
                        }
                    }
                }
            }
        }
    }
}
