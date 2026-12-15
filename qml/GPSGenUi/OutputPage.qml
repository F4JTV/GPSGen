import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: page

    signal ampRequested()

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 10

        Item { Layout.preferredHeight: 4 }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            implicitHeight: warning.implicitHeight + 20
            color: "#33ff9800"
            border.color: "#ff9800"
            radius: 4
            Label {
                id: warning
                anchors.fill: parent
                anchors.margins: 10
                wrapMode: Text.WordWrap
                text: qsTr("<b>Wired injection only.</b> Transmitting on 1575.42 MHz over the air is not allowed. Connect the HackRF TX port to the receiver input through a DC block (the receiver feeds its active antenna) and 50–60 dB of attenuation. The HackRF antenna port power is always kept off.")
            }
        }

        Section {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            title: qsTr("Output level")
            note: qsTr("All level settings apply live while transmitting.")

            Label { text: qsTr("TX VGA gain: %1 dB").arg(App.vgaGain) }
            Slider {
                Layout.fillWidth: true
                from: 0
                to: 47
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: App.vgaGain
                onMoved: App.vgaGain = Math.round(value)
                Accessible.name: qsTr("TX VGA gain")
            }

            Label { text: qsTr("Digital attenuation: %1 dB").arg(App.attenuation.toFixed(1)) }
            Slider {
                Layout.fillWidth: true
                from: 0
                to: 30
                stepSize: 0.5
                snapMode: Slider.SnapAlways
                value: App.attenuation
                onMoved: App.attenuation = value
                Accessible.name: qsTr("Digital attenuation")
            }

            Switch {
                text: qsTr("RF amplifier (+11 dB)")
                checked: App.ampEnabled
                onToggled: {
                    if (checked) {
                        checked = Qt.binding(() => App.ampEnabled)
                        page.ampRequested()
                    } else {
                        App.ampEnabled = false
                    }
                }
            }

            Label { text: qsTr("Satellite levels"); Layout.topMargin: 4 }
            RadioButton {
                text: qsTr("Realistic: free-space loss and antenna pattern by elevation")
                checked: App.pathLoss
                onToggled: if (checked) App.pathLoss = true
            }
            RadioButton {
                text: qsTr("Equal: every satellite at the same level")
                checked: !App.pathLoss
                onToggled: if (checked) App.pathLoss = false
            }
        }

        Section {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            title: qsTr("Clock correction")
            note: qsTr("A HackRF without TCXO or external 10 MHz reference can be several kHz off at 1575 MHz, beyond what some receivers search. Enter the measured error of the HackRF clock: positive when it runs fast. Applied when transmission starts.")

            RowLayout {
                Layout.fillWidth: true
                NumberField {
                    Layout.preferredWidth: 140
                    label: qsTr("Error")
                    unit: qsTr("ppm")
                    decimals: 2
                    from: -100
                    to: 100
                    value: App.ppm
                    onEdited: (v) => App.ppm = v
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("= %1 Hz at L1").arg((App.ppm * App.frequencyMHz).toFixed(0))
                }
            }
        }

        Section {
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            title: qsTr("HackRF")

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 2
                Label { text: qsTr("Board"); opacity: 0.75 }
                Label { text: App.deviceInfo.board || qsTr("—"); Layout.fillWidth: true; elide: Text.ElideRight }
                Label { text: qsTr("Firmware"); opacity: 0.75 }
                Label { text: App.deviceInfo.firmware || qsTr("—"); Layout.fillWidth: true; elide: Text.ElideRight }
                Label { text: qsTr("Serial"); opacity: 0.75; visible: !!App.deviceInfo.serial }
                Label { text: App.deviceInfo.serial || ""; visible: !!App.deviceInfo.serial; font.family: "monospace" }
                Label { text: qsTr("Clock"); opacity: 0.75 }
                Label { text: App.deviceInfo.clkin || qsTr("—"); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                Label { text: qsTr("Library"); opacity: 0.75 }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WrapAnywhere
                    text: App.libraryStatus !== "" ? App.libraryStatus : qsTr("not loaded yet")
                    color: App.libraryStatus !== "" && !App.libraryOk ? "#e53935" : palette.windowText
                }
                Label { text: qsTr("Signal"); opacity: 0.75 }
                Label {
                    text: qsTr("%1 MHz, %2 MS/s, 8-bit I/Q").arg(App.frequencyMHz.toFixed(2)).arg(App.sampleRateMsps.toFixed(1))
                }
            }
            Button {
                text: qsTr("Check HackRF")
                enabled: !App.onAir && !App.txBusy
                onClicked: App.probeHackRf()
            }
        }

        Item { Layout.preferredHeight: 12 }
    }
}
