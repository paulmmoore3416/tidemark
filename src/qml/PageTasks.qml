import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

Item {
    id: page
    property string filter: "open"
    property string project: ""
    property var list: { backend.revision; return backend.tasks(filter, project) }

    // Focus timer state
    property string focusTask: ""
    property string focusTitle: ""
    property int focusLength: 25
    property int remaining: focusLength * 60
    property bool running: false

    TaskDialog { id: taskDialog }

    Timer {
        interval: 1000; repeat: true; running: page.running
        onTriggered: {
            page.remaining -= 1
            if (page.remaining <= 0) {
                page.running = false
                backend.logFocus(page.focusTask, page.focusLength)
                page.remaining = page.focusLength * 60
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            PageHeader {
                Layout.fillWidth: true
                title: qsTr("Tasks")
                subtitle: qsTr("%n shown", "", page.list.length)
                ComboBox {
                    Layout.preferredWidth: 190
                    model: { backend.revision; return [qsTr("All projects")].concat(backend.projects()) }
                    onActivated: (i) => page.project = i === 0 ? "" : model[i]
                }
                Button { text: qsTr("New task"); highlighted: true; onClicked: taskDialog.edit(null) }
            }
            TabBar {
                Layout.fillWidth: true
                currentIndex: ["today", "upcoming", "someday", "open", "done"].indexOf(page.filter)
                Repeater {
                    model: [qsTr("Today"), qsTr("Upcoming"), qsTr("Someday"), qsTr("All open"), qsTr("Done")]
                    TabButton { text: modelData; onClicked: page.filter = ["today", "upcoming", "someday", "open", "done"][index] }
                }
            }
            TextField {
                id: add
                Layout.fillWidth: true
                placeholderText: qsTr("Add a task: “send report by friday !high ~45m +work”")
                onAccepted: { if (text.trim() !== "") { backend.quickAdd("task: " + text); text = "" } }
            }
            ListView {
                id: listView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: page.list
                spacing: 4
                delegate: Rectangle {
                    width: listView.width
                    height: row.implicitHeight + 16
                    radius: Math.min(6, theme.radius)
                    color: theme.surface
                    RowLayout {
                        id: row
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 10
                        CheckBox { checked: modelData.status === "done"; onClicked: backend.toggleTask(modelData.id) }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: (modelData.priority === 3 ? "!!! " : modelData.priority === 2 ? "!! " : modelData.priority === 1 ? "! " : "") + modelData.title
                                color: modelData.status === "done" ? theme.muted : theme.foreground
                                font.strikeout: modelData.status === "done"
                                font.pixelSize: 15; elide: Text.ElideRight; Layout.fillWidth: true
                            }
                            Label {
                                text: {
                                    var p = []
                                    if (modelData.due) p.push((modelData.overdue ? "⚠ " : "📅 ") + U.parse(modelData.due).toLocaleString(Qt.locale(), "ddd d MMM HH:mm"))
                                    if (modelData.duration_min) p.push("~" + U.duration(modelData.duration_min))
                                    if (modelData.energy) p.push("⚡ " + modelData.energy)
                                    if (modelData.repeat_text) p.push("↻ " + modelData.repeat_text)
                                    if (modelData.project) p.push("+" + modelData.project)
                                    if (modelData.plan_blocks && modelData.plan_blocks.length) p.push("▸ " + qsTr("planned %1").arg(U.parse(modelData.plan_blocks[0].start).toLocaleString(Qt.locale(), "ddd HH:mm")))
                                    for (var i = 0; i < (modelData.tags || []).length; ++i) p.push("#" + modelData.tags[i])
                                    return p.join("   ")
                                }
                                color: modelData.overdue ? theme.bad : theme.muted
                                font.pixelSize: 12; visible: text !== ""; Layout.fillWidth: true; elide: Text.ElideRight
                            }
                        }
                        ToolButton { text: "⏱"; onClicked: { page.focusTask = modelData.id; page.focusTitle = modelData.title; page.remaining = page.focusLength * 60 } ToolTip.visible: hovered; ToolTip.text: qsTr("Focus on this") }
                        ToolButton { text: "✎"; onClicked: taskDialog.edit(modelData) }
                    }
                }
                Label { anchors.centerIn: parent; visible: listView.count === 0; text: qsTr("Nothing here. Nice."); color: theme.muted }
            }
        }

        Card {
            Layout.preferredWidth: 320
            Layout.alignment: Qt.AlignTop
            ColumnLayout {
                width: parent.width
                spacing: 10
                SectionTitle { text: qsTr("Focus timer") }
                Label { text: page.focusTitle !== "" ? page.focusTitle : qsTr("Pick a task with ⏱, or just start"); color: theme.foreground; wrapMode: Text.Wrap; Layout.fillWidth: true }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: U.pad(Math.floor(page.remaining / 60)) + ":" + U.pad(page.remaining % 60)
                    font.pixelSize: 54; font.weight: Font.Light; font.family: "monospace"
                    color: page.running ? theme.accent : theme.foreground
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: [15, 25, 50, 90]
                        Button { Layout.fillWidth: true; implicitWidth: 40; leftPadding: 2; rightPadding: 2; text: modelData + "m"; flat: page.focusLength !== modelData; enabled: !page.running; onClicked: { page.focusLength = modelData; page.remaining = modelData * 60 } }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Button { Layout.fillWidth: true; highlighted: true; text: page.running ? qsTr("Pause") : qsTr("Start"); onClicked: page.running = !page.running }
                    Button {
                        Layout.fillWidth: true; text: qsTr("Stop and log")
                        enabled: page.remaining < page.focusLength * 60
                        onClicked: { page.running = false; backend.logFocus(page.focusTask, Math.round((page.focusLength * 60 - page.remaining) / 60)); page.remaining = page.focusLength * 60 }
                    }
                }
                Label { text: qsTr("Focus minutes feed the Insight Engine."); color: theme.muted; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
            }
        }
    }
}
