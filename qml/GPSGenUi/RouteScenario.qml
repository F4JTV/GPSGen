import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Section {
    id: section

    property int selectedWaypoint: -1
    signal waypointSelected(int index)

    title: qsTr("Route")
    note: App.waypoints.count < 2
          ? qsTr("Tap the map to add at least two waypoints. Each point sets the speed of the segment that starts there.")
          : qsTr("%1 waypoints · %2 km · %3 at the set speeds")
                .arg(App.waypoints.count)
                .arg((App.waypoints.totalLength / 1000).toFixed(2))
                .arg(App.formatDuration(App.waypoints.totalDuration))

    // Live progress
    ColumnLayout {
        visible: App.onAir
        Layout.fillWidth: true
        spacing: 4
        ProgressBar {
            Layout.fillWidth: true
            value: App.routeProgress
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: App.routeFinished ? qsTr("End of route reached: holding the last point")
                                        : qsTr("%1 % · %2 km/h").arg((App.routeProgress * 100).toFixed(0)).arg(App.simSpeed.toFixed(0))
            }
            Button {
                text: App.routePaused ? qsTr("Resume") : qsTr("Pause")
                enabled: !App.routeFinished
                onClicked: App.routePaused = !App.routePaused
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        enabled: !App.onAir
        NumberField {
            Layout.fillWidth: true
            label: qsTr("Speed for new points")
            unit: qsTr("km/h")
            decimals: 0
            from: 1
            to: 2000
            value: App.defaultSpeed
            onEdited: (v) => App.defaultSpeed = v
        }
        NumberField {
            Layout.fillWidth: true
            label: qsTr("Altitude for new points")
            unit: qsTr("m")
            decimals: 0
            from: -500
            to: 20000
            value: App.defaultAltitude
            onEdited: (v) => App.defaultAltitude = v
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Switch {
            text: qsTr("Loop back to the first point")
            checked: App.routeLoop
            onToggled: App.routeLoop = checked
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: 6
        enabled: !App.onAir
        Button {
            text: qsTr("Apply speed to all")
            enabled: App.waypoints.count > 0
            flat: true
            onClicked: App.waypoints.setAllSpeeds(App.defaultSpeed)
        }
        Button {
            text: qsTr("Reverse")
            enabled: App.waypoints.count > 1
            flat: true
            onClicked: App.waypoints.reverse()
        }
        Button {
            text: qsTr("Clear")
            enabled: App.waypoints.count > 0
            flat: true
            onClicked: App.waypoints.clear()
        }
    }

    Repeater {
        model: App.waypoints
        delegate: WaypointRow {
            Layout.fillWidth: true
            selected: section.selectedWaypoint === wpIndex
            onSelectRequested: section.waypointSelected(wpIndex)
        }
    }
}
