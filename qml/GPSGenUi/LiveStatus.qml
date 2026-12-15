import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Section {
    title: qsTr("On air")

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 2

        Label { text: qsTr("Signal time"); opacity: 0.75 }
        Label { text: App.simTime; font.family: "monospace" }
        Label { text: qsTr("Elapsed"); opacity: 0.75 }
        Label { text: App.elapsedText; font.family: "monospace" }
        Label { text: qsTr("Position"); opacity: 0.75 }
        Label {
            text: qsTr("%1, %2 · %3 m").arg(App.simLat.toFixed(6)).arg(App.simLon.toFixed(6)).arg(App.simAlt.toFixed(0))
            font.family: "monospace"
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        Label { text: qsTr("Speed"); opacity: 0.75 }
        Label {
            text: App.simSpeed > 0.5 ? qsTr("%1 km/h, heading %2°").arg(App.simSpeed.toFixed(1)).arg(App.simHeading.toFixed(0))
                                     : qsTr("stationary")
        }
        Label { text: qsTr("Ephemerides"); opacity: 0.75 }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: App.ephemerisShiftHours === 0 ? qsTr("current data")
                                                : qsTr("shifted by %1 h (data from an earlier day)").arg(App.ephemerisShiftHours.toFixed(0))
        }
        Label { text: qsTr("Underruns"); opacity: 0.75; visible: App.underruns > 0 }
        Label { text: App.underruns; color: "#e53935"; visible: App.underruns > 0 }
    }
}
