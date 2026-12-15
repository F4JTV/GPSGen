import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: page

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 10

        Item { Layout.preferredHeight: 4 }

        Section {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            title: qsTr("Satellite selection")
            note: App.onAir ? qsTr("Changes apply to the signal immediately.")
                            : App.ephemeris.loaded ? qsTr("Preview for the scenario start; changes also apply while transmitting.")
                                                   : qsTr("Waiting for the ephemerides…")

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 4

                Label { text: qsTr("Maximum satellites"); Layout.fillWidth: true }
                SpinBox {
                    from: 0
                    to: 16
                    value: App.maxSatellites
                    editable: true
                    textFromValue: (v) => v === 0 ? qsTr("all") : v.toString()
                    valueFromText: (t) => t === qsTr("all") ? 0 : parseInt(t)
                    onValueModified: App.maxSatellites = value
                    Accessible.name: qsTr("Maximum number of satellites")
                }

                Label {
                    text: App.elevationMask > 0 ? qsTr("Minimum elevation: %1°").arg(App.elevationMask.toFixed(0))
                                                : qsTr("Minimum elevation: horizon")
                    Layout.columnSpan: 2
                }
                Slider {
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    from: 0
                    to: 60
                    stepSize: 1
                    value: App.elevationMask
                    onMoved: App.elevationMask = value
                    Accessible.name: qsTr("Minimum elevation")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("%1 visible, %2 transmitted").arg(App.satellites.count).arg(App.satellites.activeCount)
                }
                Button {
                    text: qsTr("Reset selection")
                    flat: true
                    enabled: App.mutedCount > 0 || App.maxSatellites > 0 || App.elevationMask > 0
                    onClicked: App.unmuteAll()
                }
            }
        }

        Frame {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            visible: App.satellites.count > 0
            padding: 6

            ColumnLayout {
                anchors.fill: parent
                spacing: 2

                SatelliteRow {
                    header: true
                    Layout.fillWidth: true
                }
                Repeater {
                    model: App.satellites
                    delegate: SatelliteRow {
                        required property var model
                        Layout.fillWidth: true
                        prn: model.prn
                        azimuth: model.azimuth
                        elevation: model.elevation
                        level: model.level
                        doppler: model.doppler
                        muted: model.muted
                        healthy: model.healthy
                        satState: model.satState
                        live: model.live
                    }
                }
            }
        }

        Label {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 12
            opacity: 0.7
            text: qsTr("Level is relative to a satellite at zenith (free-space loss and a typical antenna pattern), before the output attenuation. Switch a satellite off to remove it from the signal.")
        }

        Item { Layout.preferredHeight: 12 }
    }
}
