import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property var preview: { backend.revision; return backend.plan(false) }
    property string advice: ""
    Connections {
        target: backend
        function onAiResult(kind, text, error) { if (kind === "plan") page.advice = error !== "" ? "⚠ " + error : text }
    }
    property var byDay: {
        var groups = {}, order = []
        var p = preview.placements || []
        for (var i = 0; i < p.length; ++i) {
            var k = String(p[i].start).substring(0, 10)
            if (!groups[k]) { groups[k] = []; order.push(k) }
            groups[k].push(p[i])
        }
        return order.map(function(k) { return { day: k, items: groups[k] } })
    }

    ColumnLayout {
        width: page.availableWidth
        spacing: 16
        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Tide Planner")
            subtitle: qsTr("Fits your open tasks into the free time between events, before deadlines, with deep work in your peak hours.")
            Button { text: qsTr("Clear plan"); flat: true; onClicked: backend.clearPlan() }
            Button { text: qsTr("Ask AI"); visible: backend.aiConfigured(); enabled: !backend.aiBusy; onClicked: backend.aiPlan() }
            Button { text: qsTr("Apply plan"); highlighted: true; onClicked: backend.plan(true) }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            spacing: 16
            Repeater {
                model: [
                    { label: qsTr("Free time"), value: U.duration(page.preview.free_minutes || 0) },
                    { label: qsTr("Planned"), value: U.duration(page.preview.planned_minutes || 0) },
                    { label: qsTr("At risk"), value: "" + (page.preview.at_risk || []).length },
                    { label: qsTr("Won't fit"), value: "" + (page.preview.unscheduled || []).length }
                ]
                Card {
                    Layout.fillWidth: true
                    ColumnLayout {
                        width: parent.width
                        SectionTitle { text: modelData.label }
                        Label { text: modelData.value; font.pixelSize: 26; font.weight: Font.DemiBold; color: index >= 2 && modelData.value !== "0" ? theme.warn : theme.foreground }
                    }
                }
            }
        }
        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            visible: page.advice !== "" || backend.aiBusy
            ColumnLayout {
                width: parent.width
                SectionTitle { text: qsTr("Copilot") }
                BusyIndicator { visible: backend.aiBusy; running: visible }
                Label { text: page.advice; textFormat: Text.MarkdownText; wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.foreground }
            }
        }
        Label {
            Layout.leftMargin: 28
            visible: page.byDay.length === 0
            text: qsTr("No open tasks to plan. Give tasks an estimate (~45m) and a deadline (by friday) for the best plan.")
            color: theme.muted
        }
        Repeater {
            model: page.byDay
            Card {
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    Label { text: { translator.language; return U.parse(modelData.day).toLocaleDateString(Qt.locale(), "dddd d MMMM") } font.pixelSize: 16; font.weight: Font.DemiBold; color: theme.foreground }
                    Repeater {
                        model: modelData.items
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Label { text: U.time(modelData.start) + "–" + U.time(modelData.end); color: theme.muted; font.family: "monospace"; Layout.preferredWidth: 100 }
                            Rectangle { width: 3; Layout.fillHeight: true; color: modelData.late ? theme.warn : theme.good }
                            Label { text: modelData.title + (modelData.parts > 1 ? "  (" + modelData.part + "/" + modelData.parts + ")" : ""); color: theme.foreground; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { visible: modelData.late; text: qsTr("after deadline"); color: theme.warn; font.pixelSize: 12 }
                        }
                    }
                }
            }
        }
        Label {
            Layout.leftMargin: 28
            Layout.bottomMargin: 28
            text: qsTr("Working hours, peak hours, buffers and horizon are in Settings › Planner. The plan updates live; Apply writes it to your tasks and calendar views.")
            color: theme.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true; Layout.rightMargin: 28
        }
    }
}
