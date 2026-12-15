import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Ephemeris status in the header; tap to download again.
Rectangle {
    id: chip

    readonly property color dotColor: App.ephemeris.busy ? "#ffca28"
                                    : App.ephemeris.statusIsError && !App.ephemeris.loaded ? "#ef5350"
                                    : App.ephemeris.loaded ? "#66bb6a" : "#9e9e9e"

    implicitWidth: row.implicitWidth + 20
    implicitHeight: 30
    radius: height / 2
    color: tap.pressed ? "#40ffffff" : "#26ffffff"

    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Ephemerides: %1").arg(label.text)

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 6

        Rectangle {
            Layout.preferredWidth: 10
            Layout.preferredHeight: 10
            radius: 5
            color: chip.dotColor
        }
        Label {
            id: label
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: "white"
            font.pixelSize: 13
            text: App.ephemeris.busy ? qsTr("Ephemerides: updating…")
                : App.ephemeris.loaded ? qsTr("Ephemerides: %1").arg(App.ephemeris.summary)
                : App.ephemeris.status
        }
    }

    MouseArea {
        id: tap
        anchors.fill: parent
        hoverEnabled: true
        enabled: !App.ephemeris.busy && !App.onAir
        onClicked: App.ephemeris.refresh(true)
    }

    ToolTip.visible: tap.containsMouse
    ToolTip.text: qsTr("Source: %1. Tap to download again.").arg(App.ephemeris.source)
}
