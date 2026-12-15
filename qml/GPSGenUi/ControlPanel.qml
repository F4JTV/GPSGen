import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: panel

    property int selectedWaypoint: -1
    signal ampRequested()
    signal waypointSelected(int index)

    padding: 0

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TabBar {
            id: tabs
            Layout.fillWidth: true
            TabButton { text: qsTr("Scenario") }
            TabButton { text: qsTr("Satellites") }
            TabButton { text: qsTr("Output") }
            TabButton { text: App.log.lastError !== "" && tabs.currentIndex !== 3 ? qsTr("Log •") : qsTr("Log") }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            ScenarioPage {
                selectedWaypoint: panel.selectedWaypoint
                onWaypointSelected: (index) => panel.waypointSelected(index)
            }
            SatellitesPage {}
            OutputPage {
                onAmpRequested: panel.ampRequested()
            }
            LogPage {}
        }
    }
}
