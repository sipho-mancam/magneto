import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root

    property int selectedIndex: -1
    signal replyDispatched(string recipient, string replyText)

    function openFirstCritical() {
        for (var i = 0; i < mailModel.count; i++) {
            if (!mailModel.get(i).archived && mailModel.get(i).priority === "critical") {
                selectedIndex = i
                mailModel.setProperty(i, "unread", false)
                replyField.text = "Acknowledged. Approving PR #2291 to rebuild ledger_entries concurrently now."
                return
            }
        }
    }

    ListModel {
        id: mailModel
        ListElement {
            sender: "Priya Raman"
            addr: "priya@halcyon-labs.io"
            subject: "Prod deploy blocked: migration 0047 failing"
            body: "The rollback check is tripping on the ledger_entries index. I have PR #2291 open to rebuild the index concurrently (~14 min on staging). Can you sign off before 21:00?"
            time: "08:42"
            priority: "critical"
            unread: true
            flagged: true
            archived: false
            tag: "INFRA"
        }
        ListElement {
            sender: "Marcus Oyelaran"
            addr: "marcus@vantor.capital"
            subject: "Term sheet redlines — round two"
            body: "Attached the revised pro-rata language. Only two items left open: information rights cadence and the board observer seat. Happy to jump on a 20 minute call Thursday."
            time: "07:15"
            priority: "high"
            unread: true
            flagged: false
            archived: false
            tag: "FINANCE"
        }
        ListElement {
            sender: "GitHub"
            addr: "noreply@github.com"
            subject: "[orbital-sync] 3 checks failed on main"
            body: "lint, typecheck, and e2e-chromium failed for commit a91f3c2. Triggered by dependency bump of zod to 3.24.1."
            time: "06:58"
            priority: "high"
            unread: true
            flagged: false
            archived: false
            tag: "CI"
        }
        ListElement {
            sender: "Lena Kovac"
            addr: "lena@fieldnote.design"
            subject: "Cockpit HUD v4 — motion pass"
            body: "Shared the new transition timings. The orb ramp is 340ms now with an overshoot of 1.06. Let me know if the executing state amber reads too warm."
            time: "Yesterday"
            priority: "normal"
            unread: false
            flagged: false
            archived: false
            tag: "DESIGN"
        }
        ListElement {
            sender: "Kestrel Air"
            addr: "trips@kestrelair.com"
            subject: "Boarding pass: SFO to NRT, seat 3A"
            body: "Your flight KA 212 departs Friday at 11:35. Gate G94 opens at 10:50. Lounge access is included with your fare."
            time: "Yesterday"
            priority: "normal"
            unread: false
            flagged: true
            archived: false
            tag: "TRAVEL"
        }
    }

    function priorityColor(p) {
        if (p === "critical") return JarvisTheme.danger
        if (p === "high") return JarvisTheme.accentAmber
        return JarvisTheme.primary
    }

    function countUnread() {
        var c = 0
        for (var i = 0; i < mailModel.count; i++) {
            var m = mailModel.get(i)
            if (!m.archived && m.unread) c++
        }
        return c
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Summary header
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "INBOX TRIAGE  ·  " + root.countUnread() + " UNREAD"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                font.letterSpacing: 1.4
                color: JarvisTheme.primary
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "SYNCED"
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }
        }

        // Mail list
        ListView {
            id: mailList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.selectedIndex < 0
            clip: true
            spacing: 8
            model: mailModel

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle { implicitWidth: 3; radius: 2; color: JarvisTheme.primaryDim }
            }

            delegate: Rectangle {
                width: mailList.width - 4
                height: model.archived ? 0 : mailCol.implicitHeight + 20
                visible: !model.archived
                color: mMouse.containsMouse ? JarvisTheme.bgElevated : JarvisTheme.bgPanelAlt
                border.color: model.unread ? JarvisTheme.borderStrong : JarvisTheme.borderSubtle
                border.width: 1
                radius: 2

                ColumnLayout {
                    id: mailCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: 6; height: 6; radius: 3
                            color: root.priorityColor(model.priority)
                        }

                        Text {
                            text: model.sender
                            font.family: JarvisTheme.fontDisplay
                            font.pixelSize: 12
                            font.bold: model.unread
                            color: JarvisTheme.textPrimary
                        }

                        Rectangle {
                            height: 16
                            width: tagTxt.implicitWidth + 10
                            color: "transparent"
                            border.color: root.priorityColor(model.priority)
                            border.width: 1
                            radius: 2
                            Text {
                                id: tagTxt
                                anchors.centerIn: parent
                                text: model.tag
                                font.family: JarvisTheme.fontMono
                                font.pixelSize: 9
                                color: root.priorityColor(model.priority)
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: (model.flagged ? "[FLAG] " : "") + model.time
                            font.family: JarvisTheme.fontMono
                            font.pixelSize: 10
                            color: model.flagged ? JarvisTheme.accentAmber : JarvisTheme.textMuted
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: model.subject
                        elide: Text.ElideRight
                        font.family: JarvisTheme.fontDisplay
                        font.pixelSize: 13
                        font.bold: model.unread
                        color: JarvisTheme.textPrimary
                    }

                    Text {
                        Layout.fillWidth: true
                        text: model.body
                        elide: Text.ElideRight
                        font.family: JarvisTheme.fontDisplay
                        font.pixelSize: 11
                        color: JarvisTheme.textSecondary
                    }
                }

                MouseArea {
                    id: mMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.selectedIndex = index
                        mailModel.setProperty(index, "unread", false)
                    }
                }
            }
        }

        // Thread detail + Quick reply composer
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.selectedIndex >= 0 && root.selectedIndex < mailModel.count
            spacing: 10

            readonly property var cur: root.selectedIndex >= 0 && root.selectedIndex < mailModel.count
                ? mailModel.get(root.selectedIndex) : null

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    height: 26; width: 92
                    color: "transparent"
                    border.color: JarvisTheme.borderSubtle
                    radius: 2
                    Text {
                        anchors.centerIn: parent
                        text: "< INBOX"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: JarvisTheme.primary
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.selectedIndex = -1
                    }
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    height: 26; width: 72
                    color: "transparent"
                    border.color: cur && cur.flagged ? JarvisTheme.accentAmber : JarvisTheme.borderSubtle
                    radius: 2
                    Text {
                        anchors.centerIn: parent
                        text: cur && cur.flagged ? "UNFLAG" : "FLAG"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: cur && cur.flagged ? JarvisTheme.accentAmber : JarvisTheme.textSecondary
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (cur) mailModel.setProperty(root.selectedIndex, "flagged", !cur.flagged)
                        }
                    }
                }

                Rectangle {
                    height: 26; width: 76
                    color: "transparent"
                    border.color: JarvisTheme.borderSubtle
                    radius: 2
                    Text {
                        anchors.centerIn: parent
                        text: "ARCHIVE"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: JarvisTheme.textSecondary
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (cur) {
                                mailModel.setProperty(root.selectedIndex, "archived", true)
                                root.selectedIndex = -1
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: cur ? cur.subject : ""
                wrapMode: Text.WordWrap
                font.family: JarvisTheme.fontDisplay
                font.pixelSize: 15
                font.bold: true
                color: JarvisTheme.textPrimary
            }

            Text {
                Layout.fillWidth: true
                text: cur ? (cur.sender + " <" + cur.addr + ">  ·  " + cur.time) : ""
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.primary
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: JarvisTheme.borderSubtle
            }

            Text {
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: cur ? cur.body : ""
                wrapMode: Text.WordWrap
                font.family: JarvisTheme.fontDisplay
                font.pixelSize: 13
                lineHeight: 1.4
                color: JarvisTheme.textPrimary
            }

            // Quick reply input
            Rectangle {
                Layout.fillWidth: true
                height: 76
                color: JarvisTheme.bgInput
                border.color: JarvisTheme.borderSubtle
                radius: 2

                TextArea {
                    id: replyField
                    anchors.fill: parent
                    anchors.margins: 8
                    wrapMode: TextEdit.Wrap
                    placeholderText: "Compose quick reply..."
                    placeholderTextColor: JarvisTheme.textMuted
                    color: JarvisTheme.textPrimary
                    font.family: JarvisTheme.fontDisplay
                    font.pixelSize: 12
                    background: null
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 30; width: 124
                    color: JarvisTheme.primary
                    radius: 2
                    Text {
                        anchors.centerIn: parent
                        text: "DISPATCH REPLY"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.bold: true
                        color: JarvisTheme.bgVoid
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (cur && replyField.text.trim().length > 0) {
                                root.replyDispatched(cur.sender, replyField.text.trim())
                                replyField.text = ""
                                root.selectedIndex = -1
                            }
                        }
                    }
                }
            }
        }
    }
}
