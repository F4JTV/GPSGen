import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One route point: coordinates, altitude, segment speed, delete.
Frame {
    id: row

    required property int wpIndex
    required property double lat
    required property double lon
    required property double alt
    required property double speed
    property bool selected: false

    signal selectRequested()

    padding: 8
    readonly property bool last: wpIndex === App.waypoints.count - 1
    readonly property bool hasSegment: !last || (App.routeLoop && App.waypoints.count > 2)

    ColumnLayout {
        anchors.fill: parent
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                radius: 11
                color: row.selected ? "#ff8f00" : "#1565c0"
                Text {
                    anchors.centerIn: parent
                    text: row.wpIndex + 1
                    color: "white"
                    font.pixelSize: 11
                    font.bold: true
                }
            }
            Label {
                Layout.fillWidth: true
                text: row.hasSegment
                      ? qsTr("%1, %2 · %3 km").arg(row.lat.toFixed(6)).arg(row.lon.toFixed(6))
                            .arg(((App.waypoints.totalLength, App.waypoints.segmentLength(row.wpIndex)) / 1000).toFixed(2))
                      : qsTr("%1, %2").arg(row.lat.toFixed(6)).arg(row.lon.toFixed(6))
                font.family: "monospace"
                elide: Text.ElideRight
                MouseArea {
                    anchors.fill: parent
                    onClicked: row.selectRequested()
                }
            }
            ToolButton {
                text: qsTr("Remove")
                enabled: !App.onAir
                font.pixelSize: 12
                onClicked: App.waypoints.remove(row.wpIndex)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            enabled: !App.onAir
            NumberField {
                Layout.fillWidth: true
                label: qsTr("Altitude")
                unit: qsTr("m")
                decimals: 0
                from: -500
                to: 20000
                value: row.alt
                onEdited: (v) => App.waypoints.setAltitude(row.wpIndex, v)
            }
            NumberField {
                Layout.fillWidth: true
                visible: row.hasSegment
                label: qsTr("Speed to next point")
                unit: qsTr("km/h")
                decimals: 0
                from: 1
                to: 2000
                value: row.speed
                onEdited: (v) => App.waypoints.setSpeed(row.wpIndex, v)
            }
            Label {
                Layout.fillWidth: true
                visible: !row.hasSegment
                text: qsTr("End of route")
                opacity: 0.7
            }
        }
    }
}
