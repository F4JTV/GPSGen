import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Titled group of controls inside a page.
ColumnLayout {
    id: section

    property string title
    property string note
    default property alias content: body.data

    Layout.fillWidth: true
    spacing: 6

    Label {
        visible: section.title !== ""
        text: section.title
        font.pixelSize: 15
        font.bold: true
        Layout.topMargin: 6
    }
    Label {
        visible: section.note !== ""
        text: section.note
        wrapMode: Text.WordWrap
        opacity: 0.75
        font.pixelSize: 13
        Layout.fillWidth: true
    }
    ColumnLayout {
        id: body
        Layout.fillWidth: true
        spacing: 6
    }
}
