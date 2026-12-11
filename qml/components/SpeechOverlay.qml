import QtQuick
import ".."

Rectangle {
    id: root
    objectName: "speechOverlay"
    required property var source

    visible: source.currentText.length > 0
    radius: 0
    color: "#80102428"
    border.color: "#40808080"
    border.width: 1

    Text {
        id: caption
        objectName: "speechOverlayCaption"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 11
        text: "VOICE OUTPUT"
        color: "#80b8b8b8"
        font.family: "Roboto"
        font.pixelSize: 8
        font.letterSpacing: 1.4
    }

    Item {
        id: textViewport
        anchors.top: caption.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 6
        anchors.bottomMargin: 10
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        clip: true

        Text {
            id: spokenText
            objectName: "speechOverlayText"
            width: parent.width
            text: root.source.currentText
            textFormat: Text.PlainText
            color: "#80b8b8b8"
            font.family: "Roboto"
            font.pixelSize: 10
            lineHeight: 1.25
            wrapMode: Text.Wrap
        }
    }

    NumberAnimation {
        id: scrollAnimation
        target: spokenText
        property: "y"
        from: 0
        to: Math.min(0, textViewport.height - spokenText.implicitHeight)
        duration: Math.max(10000, Math.round(spokenText.text.length * 70))
        easing.type: Easing.Linear
    }

    Connections {
        target: root.source
        function onCurrentTextChanged() {
            if (root.source.currentText.length === 0) {
                scrollAnimation.stop()
                spokenText.y = 0
            }
        }
        function onSpeechSegmentStarted() {
            scrollAnimation.stop()
            spokenText.y = 0
            Qt.callLater(function() {
                if (root.visible && spokenText.implicitHeight > textViewport.height)
                    scrollAnimation.start()
            })
        }
    }
}
