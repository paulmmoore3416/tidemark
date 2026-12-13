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
    width: 520
    title: eventId === "" ? qsTr("New event") : qsTr("Edit event")
    background: Rectangle { color: theme.surface; radius: theme.radius }
    property string eventId: ""
    readonly property var repeats: [
        { label: qsTr("Does not repeat"), rule: "" },
        { label: qsTr("Every day"), rule: "FREQ=DAILY" },
        { label: qsTr("Every weekday"), rule: "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR" },
        { label: qsTr("Every week"), rule: "FREQ=WEEKLY" },
        { label: qsTr("Every 2 weeks"), rule: "FREQ=WEEKLY;INTERVAL=2" },
        { label: qsTr("Every month"), rule: "FREQ=MONTHLY" },
        { label: qsTr("Every year"), rule: "FREQ=YEARLY" }
    ]
    readonly property var reminders: [-1, 0, 5, 10, 15, 30, 60, 120, 1440]

    function edit(ev, day) {
        eventId = ev && ev.series_id ? ev.series_id : (ev && ev.id ? ev.id : "")
        var start = ev && ev.start_at ? U.parse(ev.start_at) : (day ? new Date(day.getFullYear(), day.getMonth(), day.getDate(), 9, 0) : new Date())
        var end = ev && ev.end_at ? U.parse(ev.end_at) : new Date(start.getTime() + 3600000)
        titleField.text = ev ? (ev.title || "") : ""
        dateField.text = U.isoDate(start)
        startField.text = U.time(U.isoDateTime(start))
        endField.text = U.time(U.isoDateTime(end))
        allDay.checked = ev ? ev.all_day == 1 : false
        locationField.text = ev ? (ev.location || "") : ""
        notesField.text = ev ? (ev.notes || "") : ""
        calendarField.text = ev ? (ev.calendar || "") : ""
        var r = 0
        for (var i = 0; i < repeats.length; ++i) if (ev && repeats[i].rule === (ev.rrule || "")) r = i
        repeatBox.currentIndex = r
        customRule.text = ev && ev.rrule && r === 0 ? ev.rrule : ""
        var rem = ev && ev.remind_min !== undefined && ev.remind_min !== null ? ev.remind_min : parseInt(backend.setting("remind.default", "10"))
        remindBox.currentIndex = Math.max(0, reminders.indexOf(rem))
        open()
        titleField.forceActiveFocus()
    }
    function save() {
        var d = dateField.text
        var e = {
            title: titleField.text, all_day: allDay.checked ? 1 : 0, location: locationField.text, notes: notesField.text,
            calendar: calendarField.text, rrule: customRule.text !== "" ? customRule.text : repeats[repeatBox.currentIndex].rule,
            remind_min: reminders[remindBox.currentIndex],
            start_at: d + "T" + (allDay.checked ? "00:00" : startField.text) + ":00",
            end_at: d + "T" + (allDay.checked ? "00:00" : endField.text) + ":00"
        }
        if (!allDay.checked && endField.text < startField.text) e.end_at = U.isoDate(U.addDays(U.parse(d), 1)) + "T" + endField.text + ":00"
        if (eventId !== "") e.id = eventId
        if (backend.saveEvent(e) !== "") close()
    }

    Shortcut { sequence: "Ctrl+Return"; enabled: dialog.visible; onActivated: dialog.save() }

    contentItem: GridLayout {
        columns: 2
        columnSpacing: 12
        rowSpacing: 6
        TextField { id: titleField; Layout.columnSpan: 2; Layout.fillWidth: true; placeholderText: qsTr("Title"); font.pixelSize: 17 }
        Label { text: qsTr("Date"); color: theme.muted }
        TextField { id: dateField; Layout.fillWidth: true; placeholderText: "YYYY-MM-DD" }
        CheckBox { id: allDay; text: qsTr("All day"); Layout.columnSpan: 2 }
        Label { text: qsTr("Time"); color: theme.muted; visible: !allDay.checked }
        RowLayout {
            visible: !allDay.checked
            TextField { id: startField; Layout.preferredWidth: 90; placeholderText: "09:00" }
            Label { text: "–"; color: theme.muted }
            TextField { id: endField; Layout.preferredWidth: 90; placeholderText: "10:00" }
        }
        Label { text: qsTr("Repeat"); color: theme.muted }
        ComboBox { id: repeatBox; Layout.fillWidth: true; model: dialog.repeats.map(function(r) { return r.label }) }
        Label { text: qsTr("Custom rule"); color: theme.muted }
        TextField { id: customRule; Layout.fillWidth: true; placeholderText: "FREQ=WEEKLY;BYDAY=MO,WE;COUNT=10" }
        Label { text: qsTr("Remind"); color: theme.muted }
        ComboBox {
            id: remindBox
            Layout.fillWidth: true
            model: dialog.reminders.map(function(m) { return m < 0 ? qsTr("No reminder") : m === 0 ? qsTr("At start") : qsTr("%1 before").arg(U.duration(m)) })
        }
        Label { text: qsTr("Location"); color: theme.muted }
        TextField { id: locationField; Layout.fillWidth: true }
        Label { text: qsTr("Calendar"); color: theme.muted }
        TextField { id: calendarField; Layout.fillWidth: true; placeholderText: qsTr("Personal") }
        TextArea { id: notesField; Layout.columnSpan: 2; Layout.fillWidth: true; Layout.preferredHeight: 80; placeholderText: qsTr("Notes"); wrapMode: TextEdit.Wrap }
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Button { text: qsTr("Delete"); visible: dialog.eventId !== ""; flat: true; Material.foreground: theme.bad; onClicked: { backend.deleteEvent(dialog.eventId); dialog.close() } }
            Button { text: qsTr("Meeting notes"); visible: dialog.eventId !== ""; flat: true; onClicked: { var id = backend.meetingNotes(dialog.eventId, dateField.text + "T" + startField.text + ":00"); dialog.close(); win.openEntry(id) } }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Cancel"); flat: true; onClicked: dialog.close() }
            Button { text: qsTr("Save"); highlighted: true; onClicked: dialog.save() }
        }
    }
}
