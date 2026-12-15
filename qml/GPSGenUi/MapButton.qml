import QtQuick
import QtQuick.Controls.Basic

// Round button over the map; 'locate' draws a crosshair instead of text.
RoundButton {
    id: button

    property bool locate: false

    implicitWidth: 40
    implicitHeight: 40
    font.pixelSize: 20
    font.bold: true
    checkable: false

    contentItem: Item {
        Text {
            anchors.centerIn: parent
            visible: !button.locate
            text: button.text
            font: button.font
            color: "#333333"
        }
        Item {
            anchors.centerIn: parent
            visible: button.locate
            width: 20
            height: 20
            Rectangle {
                anchors.centerIn: parent
                width: 14; height: 14; radius: 7
                color: "transparent"
                border.color: button.checked ? "#1565c0" : "#333333"
                border.width: 2
            }
            Rectangle {
                anchors.centerIn: parent
                width: 6; height: 6; radius: 3
                color: button.checked ? "#1565c0" : "#333333"
            }
            Rectangle { x: 9; y: 0; width: 2; height: 4; color: button.checked ? "#1565c0" : "#333333" }
            Rectangle { x: 9; y: 16; width: 2; height: 4; color: button.checked ? "#1565c0" : "#333333" }
            Rectangle { x: 0; y: 9; width: 4; height: 2; color: button.checked ? "#1565c0" : "#333333" }
            Rectangle { x: 16; y: 9; width: 4; height: 2; color: button.checked ? "#1565c0" : "#333333" }
        }
    }
    background: Rectangle {
        radius: width / 2
        color: button.pressed ? "#e0e0e0" : "#ffffff"
        border.color: "#40000000"
        border.width: 1
    }
}
