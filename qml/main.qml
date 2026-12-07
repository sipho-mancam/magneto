import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

Window {
    width: 640
    height: 480
    visible: true
    title: "Magneto AI Studio"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        // --- Capture Section ---
        GroupBox {
            title: "Audio Capture"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                
                ComboBox {
                    id: captureDeviceCombo
                    Layout.fillWidth: true
                    model: captureModel
                    textRole: "name"
                }

                Button {
                    id: captureButton
                    text: audioCapture.isCapturing ? "Stop Capture" : "Start Capture"
                    Layout.fillWidth: true
                    onClicked: {
                        if (audioCapture.isCapturing) {
                            audioCapture.stopCapture();
                        } else {
                            audioCapture.startCapture(captureDeviceCombo.currentText);
                        }
                    }
                }
            }
        }

        // --- Playback Section ---
        GroupBox {
            title: "Audio Playback"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                
                ComboBox {
                    id: playbackDeviceCombo
                    Layout.fillWidth: true
                    model: playbackModel
                    textRole: "name"
                }

                Button {
                    id: playbackButton
                    text: playback.isPlaying ? "Stop Playback" : "Start Playback"
                    Layout.fillWidth: true
                    onClicked: {
                        if (playback.isPlaying) {
                            playback.stopPlayback();
                        } else {
                            playback.startPlayback(playbackDeviceCombo.currentText);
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
            statusText.text = "Capture Error: " + error;
        }
    }

    Connections {
        target: playback
        function onErrorOccurred(error) {
            statusText.text = "Playback Error: " + error;
        }
        function onPlaybackStarted() {
            statusText.text = "Playback started";
        }
        function onPlaybackStopped() {
            statusText.text = "Playback stopped";
        }
    }

    Component.onCompleted: {
        updateDeviceLists();
    }
}
