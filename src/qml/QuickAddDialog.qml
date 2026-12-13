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
    width: Math.min(640, parent.width - 80)
    padding: 20
    Material.roundedScale: theme.radius
    property var preview: ({})
    onOpened: { field.text = ""; field.forceActiveFocus() }

    function submit() {
        if (field.text.trim() === "") return
        backend.quickAdd(field.text)
        dialog.close()
    }

    background: Rectangle { color: theme.surface; radius: theme.radius; border.color: theme.accent }

    contentItem: ColumnLayout {
        spacing: 12
        TextField {
            id: field
            Layout.fillWidth: true
            placeholderText: qsTr("Lunch with Sam tomorrow 1pm for 1h @Cafe #social")
            font.pixelSize: 17
            onTextChanged: dialog.preview = text.trim() === "" ? ({}) : backend.previewQuick(text)
            Keys.onReturnPressed: dialog.submit()
            Keys.onEnterPressed: dialog.submit()
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            visible: dialog.preview.kind !== undefined
            Repeater {
                model: {
                    var p = dialog.preview, chips = []
                    if (!p.kind) return chips
                    chips.push((p.kind === "event" ? "▦ " + qsTr("Event") : p.kind === "task" ? "☑ " + qsTr("Task") : "✎ " + qsTr("Note")))
                    if (p.title) chips.push("“" + p.title + "”")
                    if (p.start) chips.push("🕑 " + U.parse(p.start).toLocaleString(Qt.locale(), "ddd d MMM HH:mm") + "–" + U.time(p.end))
                    else if (p.date) chips.push("📅 " + U.parse(p.date).toLocaleDateString(Qt.locale(), "ddd d MMM"))
                    if (p.rrule) chips.push("↻ " + backend.describeRule(p.rrule))
                    if (p.location) chips.push("📍 " + p.location)
                    if (p.priority > 0) chips.push(["", "!low", "!medium", "!high"][p.priority])
                    if (p.estimate_min > 0) chips.push("~" + U.duration(p.estimate_min))
                    if (p.energy) chips.push("⚡ " + p.energy)
                    if (p.project) chips.push("+" + p.project)
                    if (p.remind_min >= 0) chips.push("🔔 " + U.duration(p.remind_min) + " " + qsTr("before"))
                    for (var i = 0; i < (p.tags || []).length; ++i) chips.push("#" + p.tags[i])
                    return chips
                }
                Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: index === 0 ? theme.accent : Qt.rgba(1, 1, 1, 0.07)
                    implicitWidth: chip.implicitWidth + 14
                    implicitHeight: chip.implicitHeight + 8
                    Label { id: chip; anchors.centerIn: parent; text: modelData; color: index === 0 ? theme.accentForeground : theme.foreground; font.pixelSize: 12 }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: theme.muted
            font.pixelSize: 12
            text: qsTr("Enter to add · Esc to cancel · start with “task:” or “note:” to choose the kind")
        }
    }
}
