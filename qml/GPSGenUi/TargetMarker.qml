import QtQuick

// Destination of a live move.
Item {
    id: target

    property color color: "#e53935"

    width: 24
    height: 24
    Accessible.ignored: true

    Rectangle {
        anchors.centerIn: parent
        width: 20
        height: 20
        radius: 10
        color: "transparent"
        border.color: target.color
        border.width: 2
    }
    Rectangle {
        anchors.centerIn: parent
        width: 2
        height: parent.height
        color: target.color
    }
    Rectangle {
        anchors.centerIn: parent
        width: parent.width
        height: 2
        color: target.color
    }
}
