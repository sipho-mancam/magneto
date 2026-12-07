import QtQuick
import QtQuick.Window
import QtQuick.Controls

Window {
    width: 640
    height: 480
    visible: true
    title: "Magneto AI Studio"

    Button {
        text: "hello world"
        anchors.centerIn: parent
        onClicked: {
            console.log("Hello World button clicked!")
            // Future implementation: Trigger AI interaction or logging
        }
    }
}