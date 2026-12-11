import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Effects
import "."
import "components"

ApplicationWindow {
    id: window
    width: 1920
    height: 1080
    minimumWidth: 1360
    minimumHeight: 780
    visible: true
    title: "Magneto AI Studio"
    color: Theme.background

    property var waveformData: []
    property string currentClock: Qt.formatTime(new Date(), "hh:mm:ss")
    readonly property real uiScale: Math.min(width / 1360, height / 780)

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: window.currentClock = Qt.formatTime(new Date(), "hh:mm:ss")
    }

    ListModel { id: captureModel }
    ListModel { id: playbackModel }

    Binding {
        target: speechOutput
        property: "deviceName"
        value: playbackDeviceCombo.currentText
    }

    function updateDeviceLists() {
        var selectedCapture = captureDeviceCombo.currentText
        var selectedPlayback = playbackDeviceCombo.currentText
        captureModel.clear()
        playbackModel.clear()
        var devices = deviceManager.listDevicesForQml()
        for (var i = 0; i < devices.length; ++i) {
            if (devices[i].type === 0)
                captureModel.append(devices[i])
            else if (devices[i].type === 1)
                playbackModel.append(devices[i])
        }
        var captureIndex = captureDeviceCombo.find(selectedCapture)
        var playbackIndex = playbackDeviceCombo.find(selectedPlayback)
        captureDeviceCombo.currentIndex = captureIndex >= 0 ? captureIndex : (captureModel.count ? 0 : -1)
        playbackDeviceCombo.currentIndex = playbackIndex >= 0 ? playbackIndex : (playbackModel.count ? 0 : -1)
    }

    Item {
        id: viewport
        objectName: "dashboardViewport"
        width: window.width / window.uiScale
        height: window.height / window.uiScale
        scale: window.uiScale
        transformOrigin: Item.TopLeft

    Canvas {
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = "rgba(30,238,215,0.025)"
            ctx.lineWidth = 1
            for (var x = 0; x < width; x += 48) {
                ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke()
            }
            for (var y = 0; y < height; y += 48) {
                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            color: "#b3030a0c"
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 28
                anchors.rightMargin: 28
                spacing: 18
                Text {
                    text: "M.A.G.N.E.T.O."
                    color: Theme.cyan
                    font.family: Theme.monoFont
                    font.pixelSize: 18
                    font.bold: true
                    font.letterSpacing: 4
                }
                Text { text: "VOICE INTERFACE / LOCAL STT"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
                Item { Layout.fillWidth: true }
                RowLayout {
                    spacing: 12
                    Text {
                        objectName: "cpuMetric"
                        text: "CPU " + (systemMonitor.cpuPercent >= 0 ? systemMonitor.cpuPercent + "%" : "N/A")
                        color: Theme.secondary
                        font.family: Theme.monoFont
                        font.pixelSize: 10
                    }
                    Text {
                        objectName: "memoryMetric"
                        text: "RAM " + (systemMonitor.memoryTotalKiB > 0
                              ? (systemMonitor.memoryUsedKiB / 1048576).toFixed(1) + " / "
                                + (systemMonitor.memoryTotalKiB / 1048576).toFixed(1) + " GiB" : "N/A")
                        color: Theme.secondary
                        font.family: Theme.monoFont
                        font.pixelSize: 10
                    }
                    Text {
                        objectName: "gpuMetric"
                        text: "GPU " + (systemMonitor.gpuPercent >= 0 ? systemMonitor.gpuPercent + "%" : "N/A")
                        color: Theme.secondary
                        font.family: Theme.monoFont
                        font.pixelSize: 10
                    }
                }
                Button {
                    objectName: "audioSettingsButton"
                    text: "AUDIO SETTINGS"
                    onClicked: audioSettings.open()
                    contentItem: Text { text: parent.text; color: Theme.secondary; font.family: Theme.monoFont; font.pixelSize: 10 }
                    background: Rectangle { color: "transparent"; border.color: Theme.border }
                    padding: 8
                }
                Text {
                    text: liveTranscription.listening ? "● LISTENING" : sttEngine.processing ? "● TRANSCRIBING" : "● STANDBY"
                    color: Theme.cyan
                    font.family: Theme.monoFont
                    font.pixelSize: 10
                }
                Text { text: window.currentClock; color: Theme.secondary; font.family: Theme.monoFont; font.pixelSize: 10 }
            }
        }

        RowLayout {
            id: dashboardRow
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 24
            Layout.topMargin: 24
            Layout.bottomMargin: 24
            Layout.rightMargin: 10 / window.uiScale
            spacing: 20

            TranscriptPanel {
                objectName: "transcriptPanel"
                Layout.preferredWidth: Math.min(320, viewport.width * 0.18)
                Layout.minimumWidth: 220
                Layout.fillHeight: true
                commandModel: liveTranscription.commandModel
                listening: liveTranscription.listening
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 300
                Layout.maximumWidth: Number.POSITIVE_INFINITY
                spacing: 10
                Item { Layout.fillHeight: true; Layout.maximumHeight: 25 }
                Item {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillHeight: true
                    Layout.minimumHeight: 170
                    Layout.maximumHeight: Math.min(450, parent.width)
                    Layout.preferredHeight: Math.min(450, viewport.height * 0.48)
                    Layout.preferredWidth: height
                    Orb {
                        anchors.fill: parent
                        listening: liveTranscription.listening
                        orbColor: commandResponder.streaming || speechOutput.active ? Theme.amber : Theme.cyan
                    }
                    SpeechOverlay {
                        anchors.fill: parent
                        source: speechOutput
                    }
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: liveTranscription.listening ? "LS-01  /  LISTENING" : sttEngine.processing ? "PR-02  /  TRANSCRIBING" : "SB-00  /  STANDBY"
                    color: Theme.cyan
                    font.family: Theme.monoFont
                    font.pixelSize: 10
                    font.letterSpacing: 3
                }
                Text {
                    id: speechAvailability
                    objectName: "speechAvailability"
                    Layout.alignment: Qt.AlignHCenter
                    text: speechOutput.serviceStatus !== "ready"
                          ? "SPEECH SERVICE: " + speechOutput.serviceStatus.toUpperCase()
                          : playbackDeviceCombo.currentText.length === 0 ? "SPEECH OUTPUT: NO PLAYBACK DEVICE"
                          : speechOutput.outputError ? "SPEECH OUTPUT: LAST ERROR" : "SPEECH SERVICE: READY"
                    color: speechOutput.serviceStatus === "ready" && playbackDeviceCombo.currentText.length > 0
                           && !speechOutput.outputError
                           ? Theme.secondary : Theme.amber
                    font.family: Theme.monoFont
                    font.pixelSize: 10
                }
                Text {
                    objectName: "speechAvailabilityDetail"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.maximumWidth: 620
                    Layout.fillWidth: true
                    visible: speechOutput.serviceStatus !== "ready" || playbackDeviceCombo.currentText.length === 0
                             || speechOutput.outputError.length > 0
                    text: speechOutput.serviceStatus !== "ready" ? speechOutput.serviceDetail
                          : playbackDeviceCombo.currentText.length === 0 ? "Select a playback device in Audio Settings."
                          : speechOutput.outputError
                    textFormat: Text.PlainText
                    color: Theme.secondary
                    font.family: Theme.monoFont
                    font.pixelSize: 9
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Item {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    Layout.preferredHeight: 70
                    Layout.alignment: Qt.AlignHCenter
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: transcriptionText
                            objectName: "transcriptionText"
                            text: sttEngine.liveTranscript && liveTranscription.commandModel
                                  && sttEngine.transcription.length > 0
                                  ? liveTranscription.commandModel.latestCommand : sttEngine.transcription
                            textFormat: TextEdit.PlainText
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.Wrap
                            horizontalAlignment: TextEdit.AlignHCenter
                            color: "#c9eeff"
                            font.family: Theme.displayFont
                            font.pixelSize: 17
                            background: null
                            layer.enabled: GraphicsInfo.api !== GraphicsInfo.Unknown
                                           && GraphicsInfo.api !== GraphicsInfo.Software
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowColor: "#70caff"
                                shadowOpacity: 0.55
                                shadowBlur: 0.6
                                blurMax: 12
                                shadowHorizontalOffset: 0
                                shadowVerticalOffset: 0
                            }
                            placeholderText: sttEngine.processing ? "Transcribing..." : "Ready to listen. Start live transcription or record audio."
                            placeholderTextColor: Theme.secondary
                            onTextChanged: if (liveTranscription.listening) cursorPosition = text.length
                        }
                    }
                }
                Waveform {
                    id: waveformCanvas
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    Layout.preferredHeight: 40
                    Layout.alignment: Qt.AlignHCenter
                    samples: window.waveformData
                    active: liveTranscription.listening || recordingManager.isRecording
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 8
                    Button {
                        id: liveButton
                        objectName: "liveButton"
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        text: liveTranscription.listening ? "STOP" : "MIC"
                        Accessible.name: liveTranscription.listening ? "Stop live transcription" : "Start live transcription"
                        enabled: liveTranscription.listening || (!recordingManager.isRecording
                                  && !recordingManager.isPlayingRecorded && !playback.isPlaying()
                                  && !sttEngine.processing && !speechOutput.active)
                        onClicked: {
                            if (liveTranscription.listening)
                                liveTranscription.stop()
                            else
                                liveTranscription.start(captureDeviceCombo.currentText)
                        }
                        contentItem: Item {
                            Text {
                                anchors.centerIn: parent
                                visible: liveTranscription.listening
                                text: "STOP"
                                color: Theme.amber
                                font.family: Theme.monoFont
                                font.pixelSize: 10
                            }
                            Canvas {
                                anchors.centerIn: parent
                                width: 20
                                height: 24
                                visible: !liveTranscription.listening
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.strokeStyle = Theme.cyan
                                    ctx.lineWidth = 1.5
                                    ctx.beginPath()
                                    ctx.roundedRect(7, 2, 6, 12, 3, 3)
                                    ctx.moveTo(4, 10)
                                    ctx.arc(10, 10, 6, 0, Math.PI)
                                    ctx.moveTo(10, 16)
                                    ctx.lineTo(10, 20)
                                    ctx.moveTo(7, 20)
                                    ctx.lineTo(13, 20)
                                    ctx.stroke()
                                }
                            }
                        }
                        background: Rectangle {
                            color: Theme.input
                            border.color: liveButton.enabled ? Theme.cyanDim : Theme.border
                        }
                        ToolTip.visible: hovered
                        ToolTip.text: liveTranscription.listening ? "Stop live transcription" : "Start live transcription"
                    }
                    HudPanel {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 48
                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 16
                            anchors.verticalCenter: parent.verticalCenter
                            text: ">  Typed commands are not available yet"
                            color: Theme.muted
                            font.family: Theme.displayFont
                            font.pixelSize: 12
                        }
                    }
                }
                Text {
                    objectName: "commandStatus"
                    Layout.alignment: Qt.AlignHCenter
                    text: liveTranscription.commandActive ? "Command: speech detected" : "Command: waiting for speech"
                    visible: liveTranscription.listening
                    color: Theme.secondary
                    font.family: Theme.monoFont
                    font.pixelSize: 9
                }
                Text {
                    id: statusText
                    objectName: "statusText"
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    Layout.alignment: Qt.AlignHCenter
                    text: "Status: Ready"
                    color: text.toLowerCase().indexOf("error") >= 0 ? Theme.amber : Theme.muted
                    font.family: Theme.monoFont
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 620
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 6
                    Repeater {
                        model: ["MORNING BRIEFING", "TRIAGE INBOX", "FOCUS MUSIC", "RUN CHECKS", "OPTIMIZE CODE", "NEXT TRACK"]
                        delegate: Rectangle {
                            required property string modelData
                            width: actionLabel.implicitWidth + 18
                            height: 28
                            color: "transparent"
                            border.color: Theme.border
                            opacity: 0.55
                            Text {
                                id: actionLabel
                                anchors.centerIn: parent
                                text: "⌁ " + modelData
                                color: Theme.secondary
                                font.family: Theme.monoFont
                                font.pixelSize: 9
                            }
                        }
                    }
                }
                Text {
                    objectName: "quickActionsLabel"
                    Layout.alignment: Qt.AlignHCenter
                    text: "QUICK ACTIONS / NOT AVAILABLE"
                    color: Theme.muted
                    font.family: Theme.monoFont
                    font.pixelSize: 9
                }
                Item { Layout.fillHeight: true }
            }

            Item {
                id: servicesSlot
                Layout.preferredWidth: Math.min(560, viewport.width * 0.30)
                Layout.minimumWidth: 350
                Layout.fillHeight: true
            }
        }
    }

    ModulePanel {
        objectName: "modulePanel"
        anchors.right: parent.right
        anchors.rightMargin: 10 / window.uiScale
        y: dashboardRow.y
        width: servicesSlot.width
        height: servicesSlot.height
    }
    }

    Dialog {
        id: audioSettings
        objectName: "audioSettings"
        title: "Audio settings"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        width: Math.min(window.width / window.uiScale - 40, 480)
        scale: window.uiScale
        palette.window: Theme.input
        palette.windowText: Theme.text
        palette.base: Theme.input
        palette.text: Theme.text
        palette.button: "#12272b"
        palette.buttonText: Theme.text
        palette.highlight: Theme.cyanDim
        palette.highlightedText: Theme.text
        background: Rectangle { color: Theme.input; border.color: Theme.cyanDim }
        contentItem: ColumnLayout {
            spacing: 12
            Label { text: "Microphone"; color: Theme.text }
            ComboBox {
                id: captureDeviceCombo
                objectName: "captureDeviceCombo"
                Layout.fillWidth: true
                enabled: !liveTranscription.listening && !recordingManager.isRecording
                model: captureModel
                textRole: "name"
            }
            Button {
                objectName: "recordButton"
                Layout.fillWidth: true
                text: recordingManager.isRecording ? "Stop recording" : "Start recording"
                enabled: recordingManager.isRecording || (!speechOutput.active && !playback.isPlaying()
                         && !recordingManager.isPlayingRecorded && !sttEngine.processing && !liveTranscription.listening)
                onClicked: {
                    if (recordingManager.isRecording)
                        recordingManager.stopRecording()
                    else
                        recordingManager.startRecording(captureDeviceCombo.currentText)
                }
            }
            Label { text: "Playback device"; color: Theme.text }
            ComboBox {
                id: playbackDeviceCombo
                objectName: "playbackDeviceCombo"
                Layout.fillWidth: true
                enabled: !recordingManager.isPlayingRecorded && !speechOutput.active
                model: playbackModel
                textRole: "name"
            }
            Button {
                objectName: "playbackButton"
                Layout.fillWidth: true
                text: recordingManager.isPlayingRecorded ? "Stop playback" : "Play recording"
                enabled: recordingManager.isPlayingRecorded || (recordingManager.hasRecording && !recordingManager.isRecording
                         && !liveTranscription.listening && !speechOutput.active)
                onClicked: {
                    if (recordingManager.isPlayingRecorded)
                        recordingManager.stopPlayback()
                    else
                        recordingManager.playRecorded(playbackDeviceCombo.currentText)
                }
            }
        }
    }

    Connections {
        target: speechOutput
        function onErrorOccurred(error) { statusText.text = "Speech output error: " + error }
    }
    Connections {
        target: sttEngine
        function onErrorOccurred(error) { statusText.text = "Transcription error: " + error }
        function onProcessingChanged() {
            statusText.text = sttEngine.error ? "Transcription error: " + sttEngine.error
                              : liveTranscription.listening ? (sttEngine.processing ? "Status: Listening and transcribing..." : "Status: Listening...")
                              : sttEngine.processing ? "Status: Transcribing..." : "Status: Ready"
        }
    }
    Connections {
        target: liveTranscription
        function onErrorOccurred(error) { statusText.text = "Live transcription error: " + error }
        function onListeningChanged() {
            if (liveTranscription.listening) {
                window.waveformData = []
                statusText.text = "Status: Listening..."
            } else if (sttEngine.error)
                statusText.text = "Transcription error: " + sttEngine.error
            else
                statusText.text = sttEngine.processing ? "Status: Finishing transcription..." : "Status: Ready"
        }
        function onCommandStarted() { statusText.text = "Status: Command started" }
        function onCommandEnded() { statusText.text = "Status: Command ended after 2 seconds of silence" }
        function onCommandCancelled() { statusText.text = "Status: Command interrupted" }
    }
    Connections {
        target: deviceManager
        function onDevicesChanged() { window.updateDeviceLists() }
    }
    Connections {
        target: audioCapture
        function onErrorOccurred(error) {
            console.log("Capture Error: " + error)
            statusText.text = "Capture Error: " + error
        }
        function onAudioCaptured(data) {
            window.waveformData = window.waveformData.concat(Array.from(data)).slice(-1000)
        }
    }
    Connections {
        target: recordingManager
        function onErrorOccurred(error) {
            console.log("Recording Manager Error: " + error)
            statusText.text = "Error: " + error
        }
        function onRecordingStatusChanged() {
            if (recordingManager.isRecording)
                window.waveformData = []
            statusText.text = recordingManager.isRecording ? "Status: Recording..." : "Status: Ready"
        }
        function onPlaybackStatusChanged() {
            statusText.text = recordingManager.isPlayingRecorded ? "Status: Playing recorded audio..." : "Status: Ready"
        }
    }
    Connections {
        target: playback
        function onErrorOccurred(error) {
            console.log("Playback Error: " + error)
            statusText.text = "Playback Error: " + error
        }
    }
    Component.onCompleted: updateDeviceLists()
}
