import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

ApplicationWindow {
    id: window

    readonly property bool wide: width >= 900

    width: 1280
    height: 820
    minimumWidth: 360
    minimumHeight: 560
    visible: true
    title: App.onAir ? qsTr("GPSGen — on air") : qsTr("GPSGen")

    Material.theme: App.theme === 1 ? Material.Light : App.theme === 2 ? Material.Dark : Material.System
    Material.accent: Material.Teal
    Material.primary: Material.BlueGrey

    header: AppHeader {
        compact: !window.wide
        onAboutRequested: aboutLoader.active = true
    }

    Item {
        anchors.fill: parent

        ControlPanel {
            id: controlPanel
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            width: window.wide ? 430 : parent.width
            height: window.wide ? parent.height : parent.height - mapPanel.height
            onAmpRequested: ampLoader.active = true
            onWaypointSelected: (index) => mapPanel.selectedWaypoint = index
            selectedWaypoint: mapPanel.selectedWaypoint
        }

        MapPanel {
            id: mapPanel
            anchors.right: parent.right
            anchors.top: parent.top
            width: window.wide ? parent.width - controlPanel.width : parent.width
            height: window.wide ? parent.height : Math.max(220, parent.height * 0.42)
        }
    }

    Loader {
        id: ampLoader
        active: false
        sourceComponent: AmpDialog {
            onClosed: ampLoader.active = false
        }
        onLoaded: item.open()
    }

    Loader {
        id: aboutLoader
        active: false
        sourceComponent: AboutDialog {
            onClosed: aboutLoader.active = false
        }
        onLoaded: item.open()
    }
}
