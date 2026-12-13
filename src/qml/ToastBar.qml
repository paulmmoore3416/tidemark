import QtQuick
import QtQuick.Controls

Rectangle {
    id: bar
    property string text
    function show(message) { text = message; opacity = 1; hide.restart() }
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 24
    width: Math.min(label.implicitWidth + 40, parent.width - 80)
    height: label.implicitHeight + 20
    radius: Math.min(8, theme.radius + 4)
    color: Qt.lighter(theme.surface, 1.25)
    border.color: theme.accent
    opacity: 0
    visible: opacity > 0
    z: 100
    Behavior on opacity { NumberAnimation { duration: 180 } }
    Label { id: label; anchors.centerIn: parent; width: parent.width - 40; text: bar.text; color: theme.foreground; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
    Timer { id: hide; interval: 3600; onTriggered: bar.opacity = 0 }
}
