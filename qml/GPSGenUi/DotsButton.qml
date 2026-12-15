import QtQuick
import QtQuick.Controls

// Overflow menu button. The three dots are drawn, not taken from a font
// glyph, which some platforms (Android) do not provide.
ToolButton {
    id: button

    Accessible.name: qsTr("Menu")

    Column {
        anchors.centerIn: parent
        spacing: 3
        Repeater {
            model: 3
            Rectangle {
                width: 4
                height: 4
                radius: 2
                color: "white"
            }
        }
    }
}
