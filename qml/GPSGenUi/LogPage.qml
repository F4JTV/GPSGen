import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("%1 messages").arg(App.log.count)
                opacity: 0.75
            }
            Button {
                text: qsTr("Copy")
                flat: true
                onClicked: {
                    clipboardHelper.text = App.log.allText()
                    clipboardHelper.selectAll()
                    clipboardHelper.copy()
                }
            }
            Button {
                text: qsTr("Clear")
                flat: true
                onClicked: App.log.clear()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: App.log
            spacing: 2
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                id: entry
                required property string time
                required property string text
                required property bool isError
                width: list.width
                spacing: 8
                Label {
                    text: entry.time
                    font.family: "monospace"
                    opacity: 0.7
                    Layout.alignment: Qt.AlignTop
                }
                Label {
                    Layout.fillWidth: true
                    text: entry.text
                    wrapMode: Text.Wrap
                    color: entry.isError ? "#e53935" : palette.windowText
                }
            }
        }
    }

    TextEdit {
        id: clipboardHelper
        visible: false
    }
}
