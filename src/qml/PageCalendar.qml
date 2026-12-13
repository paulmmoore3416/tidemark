import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

Item {
    id: page
    property date cursor: new Date()
    property date selected: new Date()
    property bool weekMode: false
    property date gridStart: U.startOfWeek(new Date(cursor.getFullYear(), cursor.getMonth(), 1))
    property date weekStart: U.startOfWeek(selected)
    property var events: {
        backend.revision
        var from = weekMode ? weekStart : gridStart
        var to = U.addDays(from, weekMode ? 7 : 42)
        return backend.eventsBetween(U.isoDate(from) + "T00:00:00", U.isoDate(to) + "T00:00:00")
    }
    property var weekPlanned: {
        backend.revision
        if (!weekMode) return []
        var out = []
        for (var i = 0; i < 7; ++i) {
            var a = backend.agenda(U.isoDate(U.addDays(weekStart, i)))
            out = out.concat(a.planned)
        }
        return out
    }
    function eventsOn(day) {
        var key = U.isoDate(day)
        return events.filter(function(e) { return String(e.start_at).substring(0, 10) === key || (e.all_day == 1 && String(e.start_at).substring(0, 10) <= key && String(e.end_at).substring(0, 10) >= key) })
    }
    function shift(n) {
        if (weekMode) { selected = U.addDays(selected, 7 * n); cursor = selected }
        else cursor = new Date(cursor.getFullYear(), cursor.getMonth() + n, 1)
    }

    EventDialog { id: eventDialog }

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
                title: { translator.language; return page.weekMode ? qsTr("Week of %1").arg(page.weekStart.toLocaleDateString(Qt.locale(), "d MMM")) : page.cursor.toLocaleDateString(Qt.locale(), "MMMM yyyy") }
                Button { text: "‹"; flat: true; onClicked: page.shift(-1) }
                Button { text: qsTr("Today"); flat: true; onClicked: { page.cursor = new Date(); page.selected = new Date() } }
                Button { text: "›"; flat: true; onClicked: page.shift(1) }
                Button { text: page.weekMode ? qsTr("Month") : qsTr("Week"); onClicked: page.weekMode = !page.weekMode }
                Button { text: qsTr("New event"); highlighted: true; onClicked: eventDialog.edit(null, page.selected) }
            }

            // Weekday header
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Item { visible: page.weekMode; Layout.preferredWidth: 44 }
                Repeater {
                    model: 7
                    Label {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        horizontalAlignment: Text.AlignHCenter
                        color: theme.muted
                        font.pixelSize: 12
                        text: { translator.language; var d = U.addDays(page.weekMode ? page.weekStart : page.gridStart, index); return page.weekMode ? d.toLocaleDateString(Qt.locale(), "ddd d") : Qt.locale().dayName((index + 1) % 7, Locale.ShortFormat) }
                    }
                }
            }

            // Month grid
            GridLayout {
                visible: !page.weekMode
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 7
                rowSpacing: 4
                columnSpacing: 4
                Repeater {
                    model: 42
                    Rectangle {
                        property date day: U.addDays(page.gridStart, index)
                        property var dayEvents: page.eventsOn(day)
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 1
                        radius: Math.min(6, theme.radius)
                        color: U.sameDay(day, page.selected) ? Qt.rgba(1, 1, 1, 0.08) : theme.surface
                        opacity: day.getMonth() === page.cursor.getMonth() ? 1 : 0.45
                        border.color: U.sameDay(day, new Date()) ? theme.accent : "transparent"
                        MouseArea {
                            anchors.fill: parent
                            onClicked: page.selected = parent.day
                            onDoubleClicked: eventDialog.edit(null, parent.day)
                        }
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 2
                            Label { text: day.getDate(); color: U.sameDay(day, new Date()) ? theme.accent : theme.foreground; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Repeater {
                                model: dayEvents.slice(0, 3)
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: 18
                                    radius: 3
                                    color: Qt.rgba(Qt.color(theme.accent).r, Qt.color(theme.accent).g, Qt.color(theme.accent).b, 0.22)
                                    Label {
                                        anchors.fill: parent; anchors.leftMargin: 4
                                        verticalAlignment: Text.AlignVCenter
                                        text: (modelData.all_day == 1 ? "" : U.time(modelData.start_at) + " ") + modelData.title
                                        font.pixelSize: 11; color: theme.foreground; elide: Text.ElideRight
                                    }
                                    MouseArea { anchors.fill: parent; onClicked: eventDialog.edit(modelData, null) }
                                }
                            }
                            Label { visible: dayEvents.length > 3; text: qsTr("+%1 more").arg(dayEvents.length - 3); font.pixelSize: 10; color: theme.muted }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }

            // Week time grid
            ScrollView {
                id: weekScroll
                visible: page.weekMode
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                property int hourHeight: 48
                Component.onCompleted: ScrollBar.vertical.position = 7 / 24
                Item {
                    width: weekScroll.availableWidth
                    height: 24 * weekScroll.hourHeight
                    Repeater {
                        model: 24
                        Item {
                            y: index * weekScroll.hourHeight
                            width: parent.width
                            height: weekScroll.hourHeight
                            Label { text: U.pad(index) + ":00"; color: theme.muted; font.pixelSize: 10; width: 40 }
                            Rectangle { x: 44; width: parent.width - 44; height: 1; color: Qt.rgba(1, 1, 1, 0.05) }
                        }
                    }
                    Repeater {
                        model: 7
                        Item {
                            id: col
                            property date day: U.addDays(page.weekStart, index)
                            property real colWidth: (parent.width - 48) / 7
                            x: 48 + index * colWidth
                            width: colWidth - 4
                            height: parent.height
                            Rectangle { anchors.fill: parent; color: U.sameDay(col.day, new Date()) ? Qt.rgba(1, 1, 1, 0.03) : "transparent" }
                            MouseArea {
                                anchors.fill: parent
                                onDoubleClicked: (m) => {
                                    var h = Math.floor(m.y / weekScroll.hourHeight)
                                    var d = new Date(col.day.getFullYear(), col.day.getMonth(), col.day.getDate(), h, 0)
                                    eventDialog.edit({ start_at: U.isoDateTime(d), end_at: U.isoDateTime(new Date(d.getTime() + 3600000)) }, null)
                                }
                            }
                            Repeater {
                                model: page.eventsOn(col.day).filter(function(e) { return e.all_day != 1 }).concat(
                                           page.weekPlanned.filter(function(p) { return String(p.start).substring(0, 10) === U.isoDate(col.day) }).map(function(p) { return { title: "▸ " + p.title, start_at: p.start, end_at: p.end, planned: true } }))
                                Rectangle {
                                    property var s: U.parse(modelData.start_at)
                                    y: (s.getHours() + s.getMinutes() / 60) * weekScroll.hourHeight
                                    height: Math.max(18, U.minutesBetween(modelData.start_at, modelData.end_at) / 60 * weekScroll.hourHeight - 2)
                                    width: parent.width
                                    radius: Math.min(4, theme.radius)
                                    color: modelData.planned ? Qt.rgba(Qt.color(theme.good).r, Qt.color(theme.good).g, Qt.color(theme.good).b, 0.25)
                                                             : Qt.rgba(Qt.color(theme.accent).r, Qt.color(theme.accent).g, Qt.color(theme.accent).b, 0.3)
                                    border.color: modelData.planned ? theme.good : theme.accent
                                    clip: true
                                    Label {
                                        anchors.fill: parent; anchors.margins: 4
                                        text: U.time(modelData.start_at) + " " + modelData.title
                                        wrapMode: Text.Wrap; font.pixelSize: 11; color: theme.foreground
                                    }
                                    MouseArea { anchors.fill: parent; enabled: !modelData.planned; onClicked: eventDialog.edit(modelData, null) }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Selected day
        Card {
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            property var agenda: { backend.revision; return backend.agenda(U.isoDate(page.selected)) }
            id: dayCard
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
                Label { text: { translator.language; return page.selected.toLocaleDateString(Qt.locale(), "dddd d MMMM") } font.pixelSize: 17; font.weight: Font.DemiBold; color: theme.foreground }
                SectionTitle { text: qsTr("Events") }
                Label { visible: dayCard.agenda.events.length === 0; text: qsTr("No events. Double-click a day to add one."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true }
                Repeater {
                    model: dayCard.agenda.events
                    ItemDelegate {
                        Layout.fillWidth: true
                        onClicked: eventDialog.edit(modelData, null)
                        contentItem: ColumnLayout {
                            spacing: 0
                            Label { text: modelData.title; color: theme.foreground; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: (modelData.all_day == 1 ? qsTr("All day") : U.time(modelData.start_at) + "–" + U.time(modelData.end_at)) + (modelData.recurring ? "  ↻ " + modelData.repeat_text : ""); color: theme.muted; font.pixelSize: 11 }
                        }
                    }
                }
                SectionTitle { text: qsTr("Tasks due"); visible: dayCard.agenda.tasks.length > 0 }
                Repeater {
                    model: dayCard.agenda.tasks
                    CheckDelegate { Layout.fillWidth: true; text: modelData.title; onClicked: backend.toggleTask(modelData.id) }
                }
                SectionTitle { text: qsTr("Journal"); visible: dayCard.agenda.entries.length > 0 }
                Repeater {
                    model: dayCard.agenda.entries
                    ItemDelegate { Layout.fillWidth: true; text: U.mood(modelData.mood) + " " + modelData.title; onClicked: win.openEntry(modelData.id) }
                }
                Item { Layout.fillHeight: true }
                Button { Layout.fillWidth: true; text: qsTr("Write about this day"); onClicked: win.newEntry({ title: page.selected.toLocaleDateString(Qt.locale(), "d MMMM yyyy") }) }
            }
        }
    }
}
