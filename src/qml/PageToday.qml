import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property var info: { backend.revision; return backend.today() }
    property var timeline: {
        var items = []
        var ev = info.events || [], pl = info.planned || []
        for (var i = 0; i < ev.length; ++i) items.push({ kind: "event", start: ev[i].start_at, end: ev[i].end_at, title: ev[i].title, sub: ev[i].location || "", allDay: ev[i].all_day == 1, id: ev[i].series_id })
        for (var j = 0; j < pl.length; ++j) items.push({ kind: "plan", start: pl[j].start, end: pl[j].end, title: pl[j].title, sub: qsTr("Planned focus block"), allDay: false, id: pl[j].task_id })
        items.sort(function(a, b) { return a.allDay !== b.allDay ? (a.allDay ? -1 : 1) : (a.start < b.start ? -1 : 1) })
        return items
    }
    function greeting() {
        var h = new Date().getHours()
        return h < 5 ? qsTr("Still up?") : h < 12 ? qsTr("Good morning") : h < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
    }

    ColumnLayout {
        width: page.availableWidth
        spacing: 18

        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: page.greeting()
            subtitle: { translator.language; return new Date().toLocaleDateString(Qt.locale(), Locale.LongFormat) }
            Button { text: qsTr("Plan my day"); onClicked: { backend.plan(true) } }
            Button { text: qsTr("Write"); highlighted: true; onClicked: win.newEntry(null) }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.topMargin: 0
            columns: page.width > 1100 ? 3 : 2
            columnSpacing: 18
            rowSpacing: 18

            Card {
                Layout.fillWidth: true
                Layout.columnSpan: 2
                Layout.rowSpan: 2
                Layout.alignment: Qt.AlignTop
                Layout.minimumHeight: 320
                ColumnLayout {
                    width: parent.width
                    spacing: 10
                    SectionTitle { text: qsTr("Today's flow") }
                    Label {
                        visible: page.timeline.length === 0 && (page.info.tasks || []).length === 0
                        text: qsTr("Nothing scheduled. Press Space to add something, or let the planner fill your day.")
                        color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true
                    }
                    Repeater {
                        model: page.timeline
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Label {
                                text: modelData.allDay ? qsTr("all day") : U.time(modelData.start)
                                color: theme.muted; font.family: "monospace"; Layout.preferredWidth: 56
                            }
                            Rectangle { width: 3; Layout.fillHeight: true; radius: 1; color: modelData.kind === "plan" ? theme.good : theme.accent }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label { text: modelData.title; color: theme.foreground; font.pixelSize: 15; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label {
                                    text: (modelData.allDay ? "" : U.time(modelData.start) + "–" + U.time(modelData.end)) + (modelData.sub ? "  ·  " + modelData.sub : "")
                                    color: theme.muted; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight
                                }
                            }
                            Button {
                                visible: modelData.kind === "event"
                                flat: true
                                text: qsTr("Notes")
                                onClicked: win.openEntry(backend.meetingNotes(modelData.id, modelData.start))
                            }
                        }
                    }
                    Item { height: 4 }
                    SectionTitle { text: qsTr("Due"); visible: (page.info.tasks || []).length > 0 }
                    Repeater {
                        model: page.info.tasks || []
                        CheckDelegate {
                            Layout.fillWidth: true
                            text: modelData.title + (modelData.overdue ? "  · " + qsTr("overdue") : "")
                            checked: false
                            onClicked: backend.toggleTask(modelData.id)
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 10
                    SectionTitle { text: qsTr("Prompt of the day") }
                    Label { text: page.info.prompt || ""; color: theme.foreground; font.pixelSize: 17; wrapMode: Text.Wrap; Layout.fillWidth: true; font.italic: true }
                    Button {
                        text: qsTr("Write about this")
                        flat: true
                        onClicked: win.newEntry({ title: page.info.prompt, body: "> " + page.info.prompt + "\n\n", tags: "prompt" })
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                RowLayout {
                    width: parent.width
                    ColumnLayout {
                        Layout.fillWidth: true
                        SectionTitle { text: qsTr("Writing streak") }
                        Label { text: qsTr("%n days", "", page.info.streak || 0); font.pixelSize: 30; font.weight: Font.DemiBold; color: theme.accent }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        SectionTitle { text: qsTr("Open tasks") }
                        Label { text: "" + (page.info.open_tasks || 0); font.pixelSize: 30; font.weight: Font.DemiBold; color: theme.foreground }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                visible: (page.info.habits || []).length > 0
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("Habits") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: page.info.habits || []
                            Button {
                                text: (modelData.done_today ? "✓ " : "") + modelData.name
                                highlighted: modelData.done_today
                                onClicked: backend.toggleHabit(modelData.id, "")
                            }
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                visible: (page.info.on_this_day || []).length > 0 || (page.info.capsules_opened || []).length > 0
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("From your past") }
                    Repeater {
                        model: page.info.capsules_opened || []
                        ItemDelegate {
                            Layout.fillWidth: true
                            text: "⏳ " + qsTr("Time capsule opened: %1").arg(modelData.title)
                            onClicked: win.openEntry(modelData.id)
                        }
                    }
                    Repeater {
                        model: page.info.on_this_day || []
                        ItemDelegate {
                            Layout.fillWidth: true
                            text: qsTr("%n years ago", "", modelData.years_ago) + " — " + modelData.title
                            onClicked: win.openEntry(modelData.id)
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.columnSpan: parent.columns
                visible: (page.info.entries || []).length > 0
                ColumnLayout {
                    width: parent.width
                    SectionTitle { text: qsTr("Written today") }
                    Repeater {
                        model: page.info.entries || []
                        ItemDelegate {
                            Layout.fillWidth: true
                            text: U.mood(modelData.mood) + " " + modelData.title + "  —  " + modelData.excerpt
                            onClicked: win.openEntry(modelData.id)
                        }
                    }
                }
            }
        }
    }
}
