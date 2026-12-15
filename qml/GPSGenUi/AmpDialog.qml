import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog

    title: qsTr("Enable the RF amplifier?")
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, Overlay.overlay ? Overlay.overlay.width - 40 : 460)
    standardButtons: Dialog.Yes | Dialog.Cancel

    Label {
        width: parent.width
        wrapMode: Text.WordWrap
        text: qsTr("The amplifier adds about 11 dB at 1575 MHz. GPS receivers expect around -130 dBm: keep enough fixed attenuation between the HackRF and the receiver, and never connect an antenna.")
    }

    onAccepted: App.ampEnabled = true
}
