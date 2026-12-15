import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog

    title: qsTr("About GPSGen")
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(480, Overlay.overlay ? Overlay.overlay.width - 40 : 480)
    standardButtons: Dialog.Close

    Label {
        width: parent.width
        wrapMode: Text.WordWrap
        textFormat: Text.StyledText
        text: qsTr("<b>GPSGen %1</b><br>GPS L1 C/A signal simulator for HackRF, for wired tests of GPS receivers.<br><br>Signal model from GPS-SDR-SIM by Takuji Ebinuma (MIT License). Ephemerides: %2. Map data © OpenStreetMap contributors. Inflate code: tinf by Joergen Ibsen (zlib License).")
              .arg(App.version).arg(App.ephemeris.source)
    }
}
