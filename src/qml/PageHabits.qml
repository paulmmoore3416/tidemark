import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property var list: { backend.revision; return backend.habits() }
    ColumnLayout {
        width: page.availableWidth
        spacing: 14
        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Habits")
            subtitle: qsTr("Small things, done often. Habits you keep feed the Insight Engine.")
        }
        RowLayout {
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            TextField { id: name; Layout.fillWidth: true; placeholderText: qsTr("New habit: Walk 20 minutes, Read, Meditate…"); onAccepted: add.clicked() }
            SpinBox { id: target; from: 1; to: 7; value: 7; ToolTip.visible: hovered; ToolTip.text: qsTr("Target days per week") }
            Button { id: add; text: qsTr("Add"); highlighted: true; onClicked: { if (name.text.trim() !== "") { backend.saveHabit({ name: name.text, target: target.value }); name.text = "" } } }
        }
        Repeater {
            model: page.list
            Card {
                id: habitCard
                property string habitId: modelData.id
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                RowLayout {
                    width: parent.width
                    spacing: 14
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: modelData.name; font.pixelSize: 16; color: theme.foreground }
                        Label { text: qsTr("%1 of %2 this week · streak %3").arg(modelData.this_week).arg(modelData.target).arg(modelData.streak); color: modelData.this_week >= modelData.target ? theme.good : theme.muted; font.pixelSize: 12 }
                    }
                    Repeater {
                        model: modelData.week
                        ColumnLayout {
                            spacing: 2
                            Label { text: { translator.language; return U.parse(modelData.date).toLocaleDateString(Qt.locale(), "ddd").substring(0, 2) } color: theme.muted; font.pixelSize: 10; Layout.alignment: Qt.AlignHCenter }
                            Rectangle {
                                width: 28; height: 28; radius: Math.min(14, theme.radius + 4)
                                color: modelData.done ? theme.accent : Qt.rgba(1, 1, 1, 0.06)
                                Label { anchors.centerIn: parent; text: modelData.done ? "✓" : ""; color: theme.accentForeground }
                                TapHandler { onTapped: backend.toggleHabit(habitCard.habitId, modelData.date) }
                            }
                        }
                    }
                    ToolButton { text: "✕"; onClicked: backend.deleteHabit(modelData.id); ToolTip.visible: hovered; ToolTip.text: qsTr("Remove habit") }
                }
            }
        }
        Label { Layout.leftMargin: 28; visible: page.list.length === 0; text: qsTr("No habits yet."); color: theme.muted }
    }
}
