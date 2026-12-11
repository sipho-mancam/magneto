import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root

    property string activeCategory: "all"
    property bool syncing: false
    property int selectedIndex: -1
    property string lastSync: Qt.formatTime(new Date(), "hh:mm:ss")

    signal articleSelected(string title)

    function triggerSync(category) {
        if (category) activeCategory = category
        selectedIndex = -1
        syncing = true
        syncTimer.restart()
    }

    readonly property var allArticles: [
        { id: "n1", cat: "ai", source: "The Gradient Ledger", host: "gradientledger.io", title: "Open-weight model hits 71.4% on SWE-bench Verified with a 9B footprint", dek: "A distillation recipe trades raw scale for long-horizon tool use.", summary: ["Trained on 2.3M synthetic repo-repair trajectories.", "Runs locally on a single 24GB GPU at 38 tok/s.", "Authors flag weak performance on monorepos above 400k LOC."], ago: "14m" },
        { id: "n2", cat: "tech", source: "Wirestack", host: "wirestack.dev", title: "Rust lands in the Linux graphics stack as default for new GPU drivers", dek: "Maintainers vote 31-4 after a year of trial merges.", summary: ["New DRM drivers must ship Rust bindings by 6.19.", "Memory-safety bugs in trial drivers fell 63%.", "C drivers remain supported indefinitely."], ago: "38m" },
        { id: "n3", cat: "science", source: "Halflife Weekly", host: "halflife.science", title: "Room-temperature quantum memory holds a qubit for 11.7 seconds", dek: "Nitrogen-vacancy array in diamond sets a new coherence record.", summary: ["Previous room-temp record was 1.9 seconds.", "Dynamic decoupling with 4,096 pulses.", "Path to repeater nodes without cryogenics."], ago: "1h" },
        { id: "n4", cat: "world", source: "Meridian Desk", host: "meridiandesk.com", title: "Nordic grid operators agree on shared 40 GW offshore wind backbone", dek: "Five-nation HVDC mesh scheduled for phased build through 2034.", summary: ["Estimated cost of 27.6 billion euros.", "First interconnect between Bergen and Esbjerg.", "Cuts curtailment losses by a projected 18%."], ago: "2h" },
        { id: "n5", cat: "ai", source: "Latent Space Daily", host: "latentdaily.ai", title: "Agents that write their own tests ship 2.6x fewer regressions", dek: "A 14-month study across 212 production repositories.", summary: ["Test-first agents slower by 19% per task.", "Regression rate fell from 8.1% to 3.1%.", "Biggest gains in TypeScript and Go codebases."], ago: "3h" },
        { id: "n6", cat: "tech", source: "Wirestack", host: "wirestack.dev", title: "WebGPU compute now enabled by default on every major browser", dek: "Safari 19 closes the last gap.", summary: ["Shared memory atomics included.", "On-device inference libraries expected to follow.", "Firefox ships with a stricter adapter sandbox."], ago: "4h" }
    ]

    readonly property var filteredArticles: {
        if (activeCategory === "all") return allArticles
        var out = []
        for (var i = 0; i < allArticles.length; i++) {
            if (allArticles[i].cat === activeCategory) out.push(allArticles[i])
        }
        return out
    }

    Timer {
        id: syncTimer
        interval: 650
        onTriggered: {
            root.syncing = false
            root.lastSync = Qt.formatTime(new Date(), "hh:mm:ss")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Address bar
        Rectangle {
            Layout.fillWidth: true
            height: 36
            color: JarvisTheme.bgInput
            border.color: JarvisTheme.borderSubtle
            border.width: 1
            radius: 2

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 8

                Rectangle {
                    width: 6; height: 6; radius: 3
                    color: root.syncing ? JarvisTheme.accentAmber : JarvisTheme.primary
                }

                Text {
                    Layout.fillWidth: true
                    text: root.selectedIndex >= 0 && root.selectedIndex < root.filteredArticles.length
                          ? "https://" + root.filteredArticles[root.selectedIndex].host + "/brief"
                          : "jarvis://briefing/" + root.activeCategory
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 11
                    color: JarvisTheme.textSecondary
                    elide: Text.ElideRight
                }

                MouseArea {
                    id: refreshBtn
                    implicitWidth: 74
                    implicitHeight: 24
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.triggerSync(root.activeCategory)

                    Text {
                        anchors.centerIn: parent
                        text: root.syncing ? "SYNCING" : "REFRESH"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.letterSpacing: 1.2
                        color: root.syncing ? JarvisTheme.accentAmber : JarvisTheme.primary
                    }
                }
            }
        }

        // Category pills + timestamp
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: ["all", "tech", "ai", "science", "world"]
                delegate: Rectangle {
                    required property string modelData
                    readonly property bool isCurrent: root.activeCategory === modelData

                    height: 26
                    width: catLabel.implicitWidth + 18
                    radius: 2
                    color: isCurrent ? JarvisTheme.primary : "transparent"
                    border.color: isCurrent ? JarvisTheme.primary : JarvisTheme.borderSubtle
                    border.width: 1

                    Text {
                        id: catLabel
                        anchors.centerIn: parent
                        text: modelData.toUpperCase()
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.bold: isCurrent
                        font.letterSpacing: 1.0
                        color: isCurrent ? JarvisTheme.bgVoid : JarvisTheme.textSecondary
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.activeCategory = modelData
                            root.selectedIndex = -1
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "SYNC " + root.lastSync
                font.family: JarvisTheme.fontMono
                font.pixelSize: 10
                color: JarvisTheme.textMuted
            }
        }

        // Article list or detail view
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Article feed
            ListView {
                id: newsList
                anchors.fill: parent
                visible: root.selectedIndex < 0
                clip: true
                spacing: 8
                model: root.filteredArticles

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    contentItem: Rectangle { implicitWidth: 3; radius: 2; color: JarvisTheme.primaryDim }
                }

                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: newsList.width - 4
                    implicitHeight: cardCol.implicitHeight + 20
                    color: cardMouse.containsMouse ? JarvisTheme.bgElevated : JarvisTheme.bgPanelAlt
                    border.color: cardMouse.containsMouse ? JarvisTheme.borderStrong : JarvisTheme.borderSubtle
                    border.width: 1
                    radius: 2
                    opacity: root.syncing ? 0.35 : 1.0
                    Behavior on opacity { NumberAnimation { duration: 200 } }

                    ColumnLayout {
                        id: cardCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 5

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: modelData.cat.toUpperCase() + "  ·  " + modelData.source
                                font.family: JarvisTheme.fontMono
                                font.pixelSize: 10
                                color: JarvisTheme.primary
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: modelData.ago
                                font.family: JarvisTheme.fontMono
                                font.pixelSize: 10
                                color: JarvisTheme.textMuted
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.title
                            wrapMode: Text.WordWrap
                            font.family: JarvisTheme.fontDisplay
                            font.pixelSize: 13
                            font.bold: true
                            color: JarvisTheme.textPrimary
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.dek
                            wrapMode: Text.WordWrap
                            font.family: JarvisTheme.fontDisplay
                            font.pixelSize: 12
                            color: JarvisTheme.textSecondary
                        }
                    }

                    MouseArea {
                        id: cardMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.selectedIndex = index
                            root.articleSelected(modelData.title)
                        }
                    }
                }
            }

            // Reader summary view
            Flickable {
                anchors.fill: parent
                visible: root.selectedIndex >= 0 && root.selectedIndex < root.filteredArticles.length
                contentHeight: readerCol.implicitHeight
                clip: true

                readonly property var currentArticle: root.selectedIndex >= 0 && root.selectedIndex < root.filteredArticles.length
                    ? root.filteredArticles[root.selectedIndex] : null

                ColumnLayout {
                    id: readerCol
                    width: parent.width
                    spacing: 12

                    Rectangle {
                        height: 26
                        width: 118
                        color: "transparent"
                        border.color: JarvisTheme.borderSubtle
                        border.width: 1
                        radius: 2

                        Text {
                            anchors.centerIn: parent
                            text: "< BACK TO FEED"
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

                    Text {
                        Layout.fillWidth: true
                        text: currentArticle ? currentArticle.title : ""
                        wrapMode: Text.WordWrap
                        font.family: JarvisTheme.fontDisplay
                        font.pixelSize: 16
                        font.bold: true
                        color: JarvisTheme.textPrimary
                    }

                    Text {
                        Layout.fillWidth: true
                        text: currentArticle ? (currentArticle.source + "  ·  " + currentArticle.ago + " ago") : ""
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
                        text: "J.A.R.V.I.S. EXECUTIVE SUMMARY"
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.letterSpacing: 1.6
                        color: JarvisTheme.accentAmber
                    }

                    Repeater {
                        model: currentArticle ? currentArticle.summary : []
                        delegate: RowLayout {
                            required property string modelData
                            Layout.fillWidth: true
                            spacing: 8

                            Rectangle {
                                width: 5; height: 5; radius: 2
                                color: JarvisTheme.primary
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 6
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData
                                wrapMode: Text.WordWrap
                                font.family: JarvisTheme.fontDisplay
                                font.pixelSize: 13
                                color: JarvisTheme.textPrimary
                            }
                        }
                    }
                }
            }
        }
    }
}
