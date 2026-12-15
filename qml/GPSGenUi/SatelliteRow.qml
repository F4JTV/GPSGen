import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Satellite table row (or the header row when 'header' is true).
RowLayout {
    id: row

    property bool header: false
    // Model roles (absent on the header row)
    property int prn: 0
    property real azimuth: 0
    property real elevation: 0
    property real level: 0
    property real doppler: 0
    property bool muted: false
    property bool healthy: true
    property string satState: ""
    property bool live: false

    spacing: 6
    opacity: header || satState === "active" ? 1.0 : 0.55

    Label {
        Layout.preferredWidth: 46
        text: row.header ? qsTr("PRN") : (row.prn < 10 ? "G0" : "G") + row.prn
        font.bold: true
        color: !row.header && !row.healthy ? "#e53935" : palette.windowText
    }
    Label {
        Layout.preferredWidth: 44
        horizontalAlignment: Text.AlignRight
        text: row.header ? qsTr("Az") : row.azimuth.toFixed(0) + "°"
        font.bold: row.header
    }
    Label {
        Layout.preferredWidth: 40
        horizontalAlignment: Text.AlignRight
        text: row.header ? qsTr("El") : row.elevation.toFixed(0) + "°"
        font.bold: row.header
    }
    Label {
        Layout.preferredWidth: 56
        horizontalAlignment: Text.AlignRight
        text: row.header ? qsTr("Level") : row.level.toFixed(1) + " dB"
        font.bold: row.header
    }
    Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        text: row.header ? qsTr("State")
            : !row.healthy ? qsTr("unhealthy")
            : row.satState === "active" ? (row.live ? qsTr("%1 Hz").arg(row.doppler.toFixed(0)) : qsTr("on"))
            : row.satState === "muted" ? qsTr("off")
            : row.satState === "below mask" ? qsTr("below mask")
            : qsTr("over limit")
        font.bold: row.header
    }
    Item {
        Layout.preferredWidth: 56
        Layout.preferredHeight: row.header ? 20 : toggle.implicitHeight
        Switch {
            id: toggle
            visible: !row.header
            anchors.centerIn: parent
            checked: !row.muted
            onToggled: App.setMuted(row.prn, !checked)
            Accessible.name: qsTr("Transmit PRN %1").arg(row.prn)
        }
    }
}
