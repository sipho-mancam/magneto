import QtQuick
import "DemoData.js" as Data

QtObject {
    id: root
    objectName: "demoServices"
    readonly property var articles: Data.articles
    readonly property var tracks: Data.tracks
    property int selectedMessage: 0
    property int messageRevision: 0
    property int trackIndex: 0
    property bool playing: false
    property real position: 0
    property real volume: 0.65
    property string draft: ""

    property ListModel messages: ListModel {}

    readonly property var currentMessage: {
        var revision = messageRevision
        if (selectedMessage < 0 || selectedMessage >= messages.count)
            return null
        var message = messages.get(selectedMessage)
        return { sender: message.sender, subject: message.subject, body: message.body,
                 unread: message.unread, flagged: message.flagged }
    }
    readonly property var currentTrack: tracks[trackIndex]
    readonly property var counts: {
        var revision = messageRevision
        var result = { unread: 0, critical: 0, flagged: 0, archived: 0 }
        for (var i = 0; i < messages.count; ++i) {
            var message = messages.get(i)
            if (message.archived) {
                ++result.archived
            } else {
                if (message.unread) ++result.unread
                if (message.priority === "CRITICAL") ++result.critical
                if (message.flagged) ++result.flagged
            }
        }
        return result
    }

    function selectMessage(index) {
        if (index >= 0 && index < messages.count && !messages.get(index).archived) {
            selectedMessage = index
            draft = ""
        }
    }
    function updateMessage(role, value) {
        if (selectedMessage < 0 || selectedMessage >= messages.count)
            return
        messages.setProperty(selectedMessage, role, value)
        ++messageRevision
    }
    function archiveMessage() {
        updateMessage("archived", true)
        selectedMessage = -1
        draft = ""
    }
    function selectTrack(index) {
        if (index >= 0 && index < tracks.length) {
            trackIndex = index
            position = 0
        }
    }
    function nextTrack() { selectTrack((trackIndex + 1) % tracks.length) }
    function previousTrack() { selectTrack((trackIndex - 1 + tracks.length) % tracks.length) }

    property Timer playbackTimer: Timer {
        interval: 1000
        repeat: true
        running: root.playing
        onTriggered: {
            if (root.position + 1 >= root.currentTrack.duration)
                root.nextTrack()
            else
                ++root.position
        }
    }

    Component.onCompleted: {
        for (var i = 0; i < Data.messages.length; ++i)
            messages.append(Data.messages[i])
    }
}
