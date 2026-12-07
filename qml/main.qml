import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

Window {
    width: 640
    height: 550
    visible: true
    title: "Magneto AI Studio"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15

        // --- Capture Section ---
        GroupBox {
            title: "Audio Capture & Recording"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                
                ComboBox {
                    id: captureDeviceCombo
                    Layout.fillWidth: true
                    model: captureModel
                    textRole: "name"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    
                    Button {
                        id: recordButton
                        text: recordingManager.isRecording ? "Stop Recording" : "Start Recording"
                        Layout.fillWidth: true
                        enabled: !playback.isPlaying()
                        onClicked: {
                            if (recordingManager.isRecording) {
                                recordingManager.stopRecording();
                            } else {
                                recordingManager.startRecording(captureDeviceCombo.currentText);
                            }
                        }
                    }

                    Text {
                        text: recordingManager.isRecording ? "● Recording..." : ""
                        color: "red"
                        font.bold: true
                        Layout.alignment: Qt.AlignVCenter
                    }
                }

                // Waveform visualization
                Canvas {
                    id: waveformCanvas
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    anchors.bottomMargin: 5
                    
                    onPaint: {
                        var ctx = getContext("2d");
                        ctx.clearRect(0, 0, width, height);
                        
                        // Draw background
                        ctx.fillStyle = "#f0f0f0";
                        ctx.fillRect(0, 0, width, height);

                        ctx.beginPath();
                        ctx.strokeStyle = recordingManager.isRecording ? "#f44336" : "#2196F3"; // Red if recording, Blue otherwise
                        ctx.lineWidth = 2;

                        if (waveformData.length < 2) {
                            ctx.moveTo(0, height/2);
                            ctx.lineTo(width, height/2);
                            ctx.stroke();
                            return;
                        }

                        var step = width / (waveformData.length - 1);
                        var centerY = height / 2;

                        ctx.moveTo(0, centerY);
                        for (var i = 0; i < waveformData.length; i++) {
                            var x = i * step;
                            var y = centerY + (waveformData[i] * (height / 2.2)); 
                            ctx.lineTo(x, y);
                        }
                        ctx.stroke();
                    }
                }
            }
        }

        // --- Playback Section ---
        GroupBox {
            title: "Playback"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                
                ComboBox {
                    id: playbackDeviceCombo
                    Layout.fillWidth: true
                    model: playbackModel
                    textRole: "name"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    
                    Button {
                        id: playbackButton
                        text: recordingManager.isPlayingRecorded ? "Stop Playback" : "Play Recorded"
                        Layout.fillWidth: true
                        enabled: recordingManager.hasRecording && !recordingManager.isRecording && !recordingManager.isPlayingRecorded
                        onClicked: {
                            if (recordingManager.isPlayingRecorded) {
                                recordingManager.stopPlayback();
                            } else {
                                recordingManager.playRecorded(playbackDeviceCombo.currentText);
                            }
                        }
                    }

                    Button {
                        id: stopPlaybackButton
                        text: "Stop"
                        Layout.preferredWidth: 80
                        enabled: recordingManager.isPlayingRecorded
                        onClicked: {
                            recordingManager.stopPlayback();
                        }
                    }
                }
            }
        }

        // --- Status Section ---
        Text {
            id: statusText
            text: "Status: Ready"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 14
        }
    }

    // --- Models and Logic ---
    
    ListModel { id: captureModel }
    ListModel { id: playbackModel }

    // Buffer for waveform visualization
    property var waveformData: []

    function updateDeviceLists() {
        captureModel.clear();
        playbackModel.clear();
        
        var allDevices = deviceManager.listDevicesForQml();
        for (var i = 0; i < allDevices.length; i++) {
            var dev = allDevices[i];
            if (dev.type === 0) { // Capture
                captureModel.append(dev);
            } else if (dev.type === 1) { // Playback
                playbackModel.append(dev);
            }
        }
    }

    Connections {
        target: deviceManager
        function onDevicesChanged() {
            updateDeviceLists();
        }
    }

    Connections {
        target: audioCapture
        function onErrorOccurred(error) {
            console.log("Capture Error: " + error);
            statusText.text = "Capture Error: " + error;
        }
        function onAudioCaptured(data) {
            for (var i = 0; i < data.length; i++) {
                waveformData.push(data[i]);
            }
            while (waveformData.length > 1000) {
                waveformData.shift();
            }
            waveformCanvas.requestPaint();
        }
    }

    Connections {
        target: recordingManager
        function onErrorOccurred(error) {
            console.log("Recording Manager Error: " + error);
            statusText.text = "Error: " + error;
        }
        function onRecordingStatusChanged() {
            if (recordingManager.isRecording) {
                statusText.text = "Status: Recording...";
            } else {
                statusText.text = "Status: Ready";
            }
            waveformCanvas.requestPaint();
        }
        function onPlaybackStatusChanged() {
            if (recordingManager.isPlayingRecorded) {
                statusText.text = "Status: Playing recorded audio...";
            } else {
                statusText.text = "Status: Ready";
            }
        }
    }

    Connections {
        target: playback
        function onErrorOccurred(error) {
            console.log("Playback Error: " + error);
            statusText.text = "Playback Error: " + error;
        }
    }

    Component.onCompleted: {
        updateDeviceLists();
    }
}
