import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Labelled numeric input. Accepts '.' or ',' as decimal separator and emits
// 'edited' with the parsed value when editing is finished.
ColumnLayout {
    id: field

    property string label
    property string unit
    property real value: 0
    property int decimals: 1
    property real from: -1e9
    property real to: 1e9
    property bool readOnly: false

    signal edited(real value)

    spacing: 0

    Label {
        text: field.unit !== "" ? qsTr("%1 (%2)").arg(field.label).arg(field.unit) : field.label
        font.pixelSize: 12
        opacity: 0.75
    }
    TextField {
        id: input
        Layout.fillWidth: true
        readOnly: field.readOnly
        selectByMouse: true
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        validator: RegularExpressionValidator { regularExpression: /^-?\d*([.,]\d*)?$/ }
        Accessible.name: field.label

        Binding on text {
            value: Number(field.value).toFixed(field.decimals)
            when: !input.activeFocus
            restoreMode: Binding.RestoreNone
        }

        onEditingFinished: {
            const v = Number(text.replace(",", "."))
            if (!isNaN(v) && text !== "" && text !== "-")
                field.edited(Math.max(field.from, Math.min(field.to, v)))
            text = Number(field.value).toFixed(field.decimals)
        }
    }
}
