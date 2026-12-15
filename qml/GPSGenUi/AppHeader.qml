import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ToolBar {
    id: bar

    property bool compact: false
    signal aboutRequested()

    Material.foreground: "white"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 4
        spacing: 8

        Label {
            text: qsTr("GPSGen")
            font.pixelSize: 20
            font.bold: true
        }

        EphemerisChip {
            Layout.fillWidth: bar.compact
            Layout.maximumWidth: 420
        }

        Item { Layout.fillWidth: !bar.compact }

        Label {
            visible: App.onAir && !bar.compact
            text: qsTr("%1 · %2").arg(App.simTime).arg(App.elapsedText)
            font.family: "monospace"
            elide: Text.ElideRight
        }

        Button {
            id: txButton
            text: App.txState === 1 ? qsTr("Starting…")
                : App.txState === 3 ? qsTr("Stopping…")
                : App.onAir ? qsTr("Stop") : qsTr("Transmit")
            enabled: !App.txBusy
            highlighted: true
            Material.accent: App.onAir ? Material.Red : Material.Teal
            Material.foreground: "white"
            onClicked: App.onAir ? App.stop() : App.start()
        }

        DotsButton {
            onClicked: menu.open()
            Menu {
                id: menu
                y: parent.height
                width: 260
                MenuItem {
                    text: qsTr("Refresh ephemerides")
                    enabled: !App.ephemeris.busy && !App.onAir
                    onTriggered: App.ephemeris.refresh(true)
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("Theme: follow system")
                    checkable: true
                    checked: App.theme === 0
                    onTriggered: App.theme = 0
                }
                MenuItem {
                    text: qsTr("Theme: light")
                    checkable: true
                    checked: App.theme === 1
                    onTriggered: App.theme = 1
                }
                MenuItem {
                    text: qsTr("Theme: dark")
                    checkable: true
                    checked: App.theme === 2
                    onTriggered: App.theme = 2
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("About GPSGen")
                    onTriggered: bar.aboutRequested()
                }
            }
        }
    }
}
