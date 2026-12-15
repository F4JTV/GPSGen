import QtQuick
import QtQuick.Shapes

// Simulated receiver: dot with a heading arrow and a pulsing halo.
Item {
    id: marker

    property real heading: 0
    property bool moving: false
    property color color: "#e53935"

    width: 44
    height: 44
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Simulated receiver")

    Rectangle {
        id: halo
        anchors.centerIn: parent
        width: parent.width
        height: width
        radius: width / 2
        color: Qt.rgba(marker.color.r, marker.color.g, marker.color.b, 0.25)
        SequentialAnimation on scale {
            running: marker.visible
            loops: Animation.Infinite
            NumberAnimation { from: 0.5; to: 1.0; duration: 900; easing.type: Easing.OutQuad }
            PauseAnimation { duration: 300 }
        }
    }

    Shape {
        anchors.fill: parent
        visible: marker.moving
        rotation: marker.heading
        ShapePath {
            fillColor: marker.color
            strokeColor: "white"
            strokeWidth: 1.5
            startX: 22; startY: 2
            PathLine { x: 29; y: 15 }
            PathLine { x: 15; y: 15 }
            PathLine { x: 22; y: 2 }
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: 16
        height: 16
        radius: 8
        color: marker.color
        border.color: "white"
        border.width: 3
    }
}
