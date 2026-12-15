import QtQuick
import QtQuick.Shapes

// Map pin for the fixed receiver position; its tip is the bottom centre.
Item {
    id: pin

    signal dragged(real dx, real dy)

    width: 30
    height: 40
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Receiver position")

    Shape {
        anchors.fill: parent
        ShapePath {
            fillColor: "#e53935"
            strokeColor: "white"
            strokeWidth: 2
            startX: 15; startY: 39
            PathCubic { x: 1; y: 14; control1X: 9; control1Y: 30; control2X: 1; control2Y: 23 }
            PathArc { x: 29; y: 14; radiusX: 14; radiusY: 14 }
            PathCubic { x: 15; y: 39; control1X: 29; control1Y: 23; control2X: 21; control2Y: 30 }
        }
    }
    Rectangle {
        x: 10; y: 9
        width: 10; height: 10
        radius: 5
        color: "white"
    }

    MouseArea {
        anchors.fill: parent
        preventStealing: true
        property real pressX: 0
        property real pressY: 0
        property bool moving: false
        onPressed: (e) => { pressX = e.x; pressY = e.y; moving = false }
        onPositionChanged: (e) => {
            const dx = e.x - pressX, dy = e.y - pressY
            if (moving || Math.abs(dx) + Math.abs(dy) > 6) {
                moving = true
                pin.dragged(dx, dy)
            }
        }
    }
}
