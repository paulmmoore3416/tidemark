import QtQuick

// A raised panel in the theme's lighter background.
Rectangle {
    default property alias content: inner.data
    property int padding: 16
    color: theme.surface
    radius: theme.radius
    border.color: Qt.rgba(1, 1, 1, 0.05)
    implicitHeight: inner.childrenRect.height + padding * 2
    Item {
        id: inner
        anchors.fill: parent
        anchors.margins: parent.padding
    }
}
