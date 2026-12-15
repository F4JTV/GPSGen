import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Section {
    id: section

    title: qsTr("Fixed position")
    note: App.onAir ? qsTr("Tap the map to move the receiver. It travels there at the speed below (0 = instant jump, receivers will lose lock).")
                    : qsTr("Tap or drag on the map, or type the coordinates (WGS84).")

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        rowSpacing: 6

        NumberField {
            Layout.fillWidth: true
            label: qsTr("Latitude")
            unit: qsTr("°")
            decimals: 6
            from: -89.9
            to: 89.9
            value: App.onAir && App.hasSimPosition ? App.simLat : App.staticLat
            readOnly: App.onAir
            onEdited: (v) => App.setStaticPosition(v, App.staticLon)
        }
        NumberField {
            Layout.fillWidth: true
            label: qsTr("Longitude")
            unit: qsTr("°")
            decimals: 6
            from: -180
            to: 180
            value: App.onAir && App.hasSimPosition ? App.simLon : App.staticLon
            readOnly: App.onAir
            onEdited: (v) => App.setStaticPosition(App.staticLat, v)
        }
        NumberField {
            Layout.fillWidth: true
            label: qsTr("Altitude")
            unit: qsTr("m")
            decimals: 0
            from: -500
            to: 20000
            value: App.staticAlt
            readOnly: App.onAir
            onEdited: (v) => App.staticAlt = v
        }
        NumberField {
            Layout.fillWidth: true
            label: qsTr("Live move speed")
            unit: qsTr("km/h")
            decimals: 0
            from: 0
            to: 2000
            value: App.moveSpeed
            onEdited: (v) => App.moveSpeed = v
        }
    }
}
