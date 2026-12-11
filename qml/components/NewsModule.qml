import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var service
    property string category: "ALL"
    property var selectedArticle: null
    readonly property var filteredArticles: service.articles.filter(function(article) {
        return root.category === "ALL" || article.category === root.category
    })

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 34
            color: Theme.input; border.color: Theme.border
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                Text {
                    Layout.fillWidth: true
                    text: root.selectedArticle ? "demo://news/article" : "demo://news/" + root.category.toLowerCase()
                    color: Theme.cyan; font.family: Theme.monoFont; font.pixelSize: 10
                    elide: Text.ElideRight
                }
                Text { text: "DEMO DATA"; color: Theme.amber; font.family: Theme.monoFont; font.pixelSize: 9 }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: ["ALL", "TECH", "AI", "SCIENCE", "WORLD"]
                delegate: HudButton {
                    required property string modelData
                    objectName: "newsCategory" + modelData
                    text: modelData
                    highlighted: root.category === modelData
                    onClicked: { root.category = modelData; root.selectedArticle = null }
                    background: Rectangle {
                        color: parent.highlighted ? Theme.cyan : "transparent"
                        border.color: Theme.border
                    }
                    contentItem: Text {
                        text: parent.text
                        color: parent.highlighted ? Theme.background : Theme.secondary
                        font.family: Theme.monoFont
                        font.pixelSize: 9
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
            Item { Layout.fillWidth: true }
            Text { text: "OFFLINE"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 9 }
        }
        ListView {
            id: newsList
            objectName: "newsList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.selectedArticle === null
            clip: true
            spacing: 6
            model: root.filteredArticles
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property var modelData
                required property int index
                objectName: "newsArticle" + index
                width: newsList.width
                height: 58
                color: "#b3061013"
                border.color: Theme.border
                RowLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 12
                    Text { text: ("0" + (index + 1)).slice(-2); color: Theme.cyanDim; font.family: Theme.monoFont; font.pixelSize: 9; Layout.alignment: Qt.AlignTop }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 4
                        Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; font.pixelSize: 11; elide: Text.ElideRight }
                        Text { text: modelData.source + "  ·  " + modelData.category + "  ·  DEMO"; color: Theme.muted; font.family: Theme.monoFont; font.pixelSize: 8 }
                    }
                }
                MouseArea { anchors.fill: parent; onClicked: root.selectedArticle = modelData }
            }
        }
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.selectedArticle !== null
            clip: true
            contentHeight: articleColumn.implicitHeight
            ColumnLayout {
                id: articleColumn
                width: parent.width
                spacing: 12
                HudButton { objectName: "newsBack"; text: "← FEED"; onClicked: root.selectedArticle = null }
                Text {
                    Layout.fillWidth: true
                    text: root.selectedArticle ? root.selectedArticle.source + "  /  " + root.selectedArticle.category + "  /  DEMO" : ""
                    color: Theme.amber; font.family: Theme.monoFont; font.pixelSize: 9
                }
                Text {
                    objectName: "newsDetailTitle"
                    Layout.fillWidth: true
                    text: root.selectedArticle ? root.selectedArticle.title : ""
                    color: Theme.text; font.pixelSize: 16; font.bold: true; wrapMode: Text.WordWrap
                }
                Text {
                    Layout.fillWidth: true
                    text: root.selectedArticle ? root.selectedArticle.description : ""
                    color: Theme.secondary; font.pixelSize: 11; wrapMode: Text.WordWrap
                }
                Text { text: "MAGNETO  /  DEMO SUMMARY"; color: Theme.cyan; font.family: Theme.monoFont; font.pixelSize: 10 }
                Repeater {
                    model: root.selectedArticle ? root.selectedArticle.summary : []
                    delegate: Text {
                        required property string modelData
                        required property int index
                        Layout.fillWidth: true
                        text: ("0" + (index + 1)).slice(-2) + "  " + modelData
                        color: Theme.secondary; font.pixelSize: 11; wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
