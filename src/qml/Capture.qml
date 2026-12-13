import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

// The quick-capture window: one line in, then it closes. Bound to a global
// Hyprland key so capturing never needs the main window.
ApplicationWindow {
    id: win
    width: 640
    height: 200
    visible: true
    title: "Tidemark capture"
    color: theme.surface
    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius
    property var preview: ({})
    property string done: ""

    Shortcut { sequence: "Escape"; onActivated: Qt.quit() }
    Timer { id: closer; interval: 900; onTriggered: Qt.quit() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10
        RowLayout {
            Image { source: "qrc:/web/icon.svg"; sourceSize.width: 22; sourceSize.height: 22 }
            Label { text: qsTr("Capture an event, task or note"); color: theme.muted }
        }
        TextField {
            id: field
            Layout.fillWidth: true
            focus: true
            font.pixelSize: 18
            placeholderText: qsTr("Call mom sunday 6pm · task: renew passport by friday · note: …")
            onTextChanged: win.preview = text.trim() === "" ? ({}) : backend.previewQuick(text)
            onAccepted: {
                if (text.trim() === "") return
                var r = backend.quickAdd(text)
                if (!r.error) { win.done = "✓ " + r.summary; closer.start() }
            }
            Component.onCompleted: forceActiveFocus()
        }
        Label {
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: win.done !== "" ? theme.good : theme.muted
            text: win.done !== "" ? win.done
                 : !win.preview.kind ? qsTr("Enter saves · Esc closes")
                 : (win.preview.kind === "event" ? "▦ " : win.preview.kind === "task" ? "☑ " : "✎ ") + (win.preview.title || "")
                   + (win.preview.start ? "  ·  " + U.parse(win.preview.start).toLocaleString(Qt.locale(), "ddd d MMM HH:mm") : win.preview.date ? "  ·  " + win.preview.date : "")
                   + (win.preview.rrule ? "  ·  ↻ " + backend.describeRule(win.preview.rrule) : "")
        }
    }
}
