import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: page

    property int selectedWaypoint: -1
    signal waypointSelected(int index)

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 10

        Item { Layout.preferredHeight: 4 }

        Section {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            title: qsTr("Receiver scenario")

            RowLayout {
                Layout.fillWidth: true
                spacing: 0
                Button {
                    Layout.fillWidth: true
                    text: qsTr("Fixed position")
                    checkable: true
                    checked: App.mode === 0
                    enabled: !App.onAir && !App.txBusy
                    onClicked: App.mode = 0
                }
                Button {
                    Layout.fillWidth: true
                    text: qsTr("Route")
                    checkable: true
                    checked: App.mode === 1
                    enabled: !App.onAir && !App.txBusy
                    onClicked: App.mode = 1
                }
            }
        }

        StaticScenario {
            visible: App.mode === 0
            Layout.leftMargin: 14
            Layout.rightMargin: 14
        }

        RouteScenario {
            visible: App.mode === 1
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            selectedWaypoint: page.selectedWaypoint
            onWaypointSelected: (index) => page.waypointSelected(index)
        }

        StartTimeSection {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
        }

        LiveStatus {
            visible: App.onAir
            Layout.leftMargin: 14
            Layout.rightMargin: 14
        }

        Item { Layout.preferredHeight: 12 }
    }
}
