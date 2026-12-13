import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: picker
    property int value: 0
    property var faces: ["😞", "😕", "😐", "🙂", "😄"]
    property string label
    signal picked(int value)
    spacing: 2
    Label { text: picker.label; color: theme.muted; font.pixelSize: 12; Layout.rightMargin: 4 }
    Repeater {
        model: 5
        ToolButton {
            text: picker.faces[index]
            font.pixelSize: 16
            opacity: picker.value === index + 1 ? 1 : 0.35
            implicitWidth: 34
            onClicked: { picker.value = picker.value === index + 1 ? 0 : index + 1; picker.picked(picker.value) }
            ToolTip.visible: hovered
            ToolTip.text: picker.label + " " + (index + 1) + "/5"
        }
    }
}
