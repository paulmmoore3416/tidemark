import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

Dialog {
    id: dialog
    modal: true
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    anchors.centerIn: Overlay.overlay
    width: 500
    title: taskId === "" ? qsTr("New task") : qsTr("Edit task")
    background: Rectangle { color: theme.surface; radius: theme.radius }
    property string taskId: ""
    readonly property var repeats: [
        { label: qsTr("Does not repeat"), rule: "" }, { label: qsTr("Every day"), rule: "FREQ=DAILY" },
        { label: qsTr("Every weekday"), rule: "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR" }, { label: qsTr("Every week"), rule: "FREQ=WEEKLY" },
        { label: qsTr("Every month"), rule: "FREQ=MONTHLY" }
    ]

    function edit(t) {
        taskId = t && t.id ? t.id : ""
        titleField.text = t ? t.title || "" : ""
        notesField.text = t ? t.notes || "" : ""
        dueDate.text = t && t.due ? String(t.due).substring(0, 10) : ""
        dueTime.text = t && t.due ? U.time(t.due) : ""
        priorityBox.currentIndex = t ? (t.priority || 0) : 0
        duration.value = t && t.duration_min ? t.duration_min : 30
        energyBox.currentIndex = t && t.energy === "high" ? 1 : t && t.energy === "low" ? 2 : 0
        projectField.text = t ? t.project || "" : ""
        tagsField.text = t && t.tags ? t.tags.join(", ") : ""
        var r = 0
        for (var i = 0; i < repeats.length; ++i) if (t && repeats[i].rule === (t.rrule || "")) r = i
        repeatBox.currentIndex = r
        open()
        titleField.forceActiveFocus()
    }
    function save() {
        var t = { title: titleField.text, notes: notesField.text, priority: priorityBox.currentIndex, duration_min: duration.value,
                  energy: ["", "high", "low"][energyBox.currentIndex], project: projectField.text, tags: tagsField.text,
                  rrule: repeats[repeatBox.currentIndex].rule,
                  due: dueDate.text !== "" ? dueDate.text + "T" + (dueTime.text !== "" ? dueTime.text : "17:00") + ":00" : "" }
        if (taskId !== "") t.id = taskId
        if (backend.saveTask(t) !== "") close()
    }
    Shortcut { sequence: "Ctrl+Return"; enabled: dialog.visible; onActivated: dialog.save() }

    contentItem: GridLayout {
        columns: 2
        columnSpacing: 12
        rowSpacing: 6
        TextField { id: titleField; Layout.columnSpan: 2; Layout.fillWidth: true; placeholderText: qsTr("What needs doing?"); font.pixelSize: 17 }
        Label { text: qsTr("Due"); color: theme.muted }
        RowLayout {
            TextField { id: dueDate; Layout.preferredWidth: 130; placeholderText: "YYYY-MM-DD" }
            TextField { id: dueTime; Layout.preferredWidth: 80; placeholderText: "17:00" }
        }
        Label { text: qsTr("Priority"); color: theme.muted }
        ComboBox { id: priorityBox; Layout.fillWidth: true; model: [qsTr("None"), qsTr("Low"), qsTr("Medium"), qsTr("High")] }
        Label { text: qsTr("Estimate"); color: theme.muted }
        RowLayout { SpinBox { id: duration; from: 5; to: 600; stepSize: 5; editable: true } Label { text: qsTr("minutes"); color: theme.muted } }
        Label { text: qsTr("Energy"); color: theme.muted }
        ComboBox { id: energyBox; Layout.fillWidth: true; model: [qsTr("Any time"), qsTr("Deep work (peak hours)"), qsTr("Light work (off-peak)")] }
        Label { text: qsTr("Repeat"); color: theme.muted }
        ComboBox { id: repeatBox; Layout.fillWidth: true; model: dialog.repeats.map(function(r) { return r.label }) }
        Label { text: qsTr("Project"); color: theme.muted }
        TextField { id: projectField; Layout.fillWidth: true }
        Label { text: qsTr("Tags"); color: theme.muted }
        TextField { id: tagsField; Layout.fillWidth: true }
        TextArea { id: notesField; Layout.columnSpan: 2; Layout.fillWidth: true; Layout.preferredHeight: 70; placeholderText: qsTr("Notes"); wrapMode: TextEdit.Wrap }
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Button { text: qsTr("Delete"); visible: dialog.taskId !== ""; flat: true; Material.foreground: theme.bad; onClicked: { backend.deleteTask(dialog.taskId); dialog.close() } }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Cancel"); flat: true; onClicked: dialog.close() }
            Button { text: qsTr("Save"); highlighted: true; onClicked: dialog.save() }
        }
    }
}
