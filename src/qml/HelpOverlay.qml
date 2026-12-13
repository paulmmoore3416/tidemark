import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: overlay
    signal close
    anchors.fill: parent
    color: Qt.rgba(0, 0, 0, 0.6)
    z: 50
    MouseArea { anchors.fill: parent; onClicked: overlay.close() }
    Card {
        anchors.centerIn: parent
        width: 560
        padding: 24
        ColumnLayout {
            width: parent.width
            spacing: 8
            Label { text: qsTr("Keyboard shortcuts"); font.pixelSize: 20; font.weight: Font.DemiBold; color: theme.foreground }
            Repeater {
                model: [
                    ["Space / Ctrl+K", qsTr("Quick add anything in plain language")],
                    ["Ctrl+N", qsTr("New journal entry")],
                    ["Ctrl+S", qsTr("Save the entry you're editing")],
                    ["Ctrl+F", qsTr("Search the journal")],
                    ["Ctrl+1 … Ctrl+9", qsTr("Switch page")],
                    ["Ctrl+T", qsTr("Back to Today")],
                    ["Ctrl+L", qsTr("Lock the vault")],
                    ["Ctrl+Enter", qsTr("Save in dialogs")],
                    ["?", qsTr("Show or hide this help")],
                    ["Q / Ctrl+Q", qsTr("Quit")],
                    ["Super+Alt+J", qsTr("Quick capture from anywhere (see the Hyprland guide)")]
                ]
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: modelData[0]; color: theme.accent; font.family: "monospace"; Layout.preferredWidth: 170 }
                    Label { text: modelData[1]; color: theme.foreground; Layout.fillWidth: true; wrapMode: Text.Wrap }
                }
            }
            Label { Layout.topMargin: 8; text: qsTr("Quick add understands: tomorrow 3pm · for 45m · every weekday · by friday · #tag · +project · !high · ~30m · ^deep · @place · remind 15m · task: · note:"); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12 }
        }
    }
}
