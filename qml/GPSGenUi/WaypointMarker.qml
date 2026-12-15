import QtQuick

// Numbered route point; drag to move it when the route is editable.
Rectangle {
    id: marker

    property int number: 1
    property bool selected: false
    property bool editable: true

    signal clicked()
    signal dragged(real dx, real dy)

    width: 26
    height: 26
    radius: width / 2
    color: selected ? "#ff8f00" : "#1565c0"
    border.color: "white"
    border.width: 2

    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Waypoint %1").arg(number)

    Text {
        anchors.centerIn: parent
        text: marker.number
        color: "white"
        font.pixelSize: 12
        font.bold: true
    }

    MouseArea {
        anchors.fill: parent
        anchors.margins: -8
        preventStealing: true
        property real pressX: 0
        property real pressY: 0
        property bool moving: false
        onPressed: (e) => { pressX = e.x; pressY = e.y; moving = false }
        onPositionChanged: (e) => {
            if (!marker.editable)
                return
            const dx = e.x - pressX, dy = e.y - pressY
            if (moving || Math.abs(dx) + Math.abs(dy) > 6) {
                moving = true
                marker.dragged(dx, dy)
            }
        }
        onClicked: if (!moving) marker.clicked()
    }
}
