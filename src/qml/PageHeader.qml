import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    property string title
    property string subtitle
    default property alias actions: actionRow.data
    spacing: 12
    ColumnLayout {
        spacing: 2
        Label { text: title; font.pixelSize: 26; font.weight: Font.DemiBold; color: theme.foreground }
        Label { text: subtitle; visible: subtitle !== ""; color: theme.muted; font.pixelSize: 13 }
    }
    Item { Layout.fillWidth: true }
    RowLayout { id: actionRow; spacing: 8 }
}
