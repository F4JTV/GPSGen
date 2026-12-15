import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Section {
    title: qsTr("Start time")
    note: App.customTime ? qsTr("The receiver will see this date and time (UTC). Ephemerides for that day are downloaded.")
                         : qsTr("The signal carries the current time from this computer's clock (UTC).")

    RowLayout {
        Layout.fillWidth: true
        enabled: !App.onAir && !App.txBusy
        RadioButton {
            text: qsTr("Now")
            checked: !App.customTime
            onToggled: if (checked) App.customTime = false
        }
        RadioButton {
            text: qsTr("Custom (UTC)")
            checked: App.customTime
            onToggled: if (checked) App.customTime = true
        }
    }

    TextField {
        Layout.fillWidth: true
        visible: App.customTime
        enabled: !App.onAir && !App.txBusy
        placeholderText: qsTr("yyyy-MM-dd HH:mm:ss")
        text: App.customTimeText
        inputMethodHints: Qt.ImhPreferNumbers
        color: App.customTimeValid ? palette.text : "#e53935"
        Accessible.name: qsTr("Custom start time (UTC)")
        onEditingFinished: App.customTimeText = text
    }
}
