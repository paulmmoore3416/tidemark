import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

ApplicationWindow {
    id: win
    width: 1280
    height: 820
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Tidemark"
    color: theme.background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property int page: 0
    readonly property var pages: [
        { name: qsTr("Today"), icon: "◉", key: "1" },
        { name: qsTr("Journal"), icon: "✎", key: "2" },
        { name: qsTr("Calendar"), icon: "▦", key: "3" },
        { name: qsTr("Tasks"), icon: "☑", key: "4" },
        { name: qsTr("Planner"), icon: "⧗", key: "5" },
        { name: qsTr("Insights"), icon: "∿", key: "6" },
        { name: qsTr("Habits"), icon: "✦", key: "7" },
        { name: qsTr("Devices"), icon: "⇄", key: "8" },
        { name: qsTr("Settings"), icon: "⚙", key: "9" }
    ]

    function go(index) { page = index }
    function openEntry(id) { page = 1; journalPage.open(id) }
    function newEntry(template) { page = 1; journalPage.create(template) }
    function showToast(text) { toast.show(text) }

    Connections {
        target: backend
        function onToast(message) { toast.show(message) }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequences: ["Ctrl+Q"]; context: Qt.ApplicationShortcut; onActivated: win.close() }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !win.activeFocusItem || !("text" in win.activeFocusItem); onActivated: win.close() }
    Shortcut { sequences: ["Ctrl+K", "Space"]; context: Qt.ApplicationShortcut; onActivated: quick.open() }
    Shortcut { sequence: "Ctrl+N"; context: Qt.ApplicationShortcut; onActivated: win.newEntry(null) }
    Shortcut { sequence: "Ctrl+F"; context: Qt.ApplicationShortcut; onActivated: { win.page = 1; journalPage.focusSearch() } }
    Shortcut { sequence: "Ctrl+L"; context: Qt.ApplicationShortcut; onActivated: backend.lock() }
    Shortcut { sequence: "Ctrl+T"; context: Qt.ApplicationShortcut; onActivated: win.page = 0 }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Repeater {
        model: 9
        Item {
            Shortcut { sequence: "Ctrl+" + (index + 1); context: Qt.ApplicationShortcut; onActivated: win.page = index }
        }
    }

    // Files dropped anywhere are imported (calendars, backups, Day One, Markdown).
    DropArea {
        anchors.fill: parent
        onDropped: (drop) => {
            if (win.page === 1 && journalPage.currentId !== "") {
                for (var i = 0; i < drop.urls.length; ++i) backend.attachFile(journalPage.currentId, drop.urls[i])
                journalPage.reload()
            } else {
                for (var j = 0; j < drop.urls.length; ++j) backend.importPath(drop.urls[j])
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Sidebar
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 212
                color: Qt.darker(theme.background, 1.18)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 4

                    RowLayout {
                        spacing: 10
                        Layout.bottomMargin: 14
                        Image { source: "qrc:/web/icon.svg"; sourceSize.width: 30; sourceSize.height: 30 }
                        ColumnLayout {
                            spacing: 0
                            Label { text: "Tidemark"; font.pixelSize: 18; font.weight: Font.DemiBold; color: theme.foreground }
                            Label { text: qsTr("journal · schedule"); font.pixelSize: 11; color: theme.muted }
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        text: qsTr("Quick add") + "   ⌃K"
                        highlighted: true
                        onClicked: quick.open()
                    }
                    Item { height: 8 }

                    Repeater {
                        model: win.pages
                        delegate: ItemDelegate {
                            Layout.fillWidth: true
                            height: 38
                            highlighted: win.page === index
                            onClicked: win.page = index
                            contentItem: RowLayout {
                                spacing: 12
                                Label { text: modelData.icon; color: win.page === index ? theme.accent : theme.muted; font.pixelSize: 15; Layout.preferredWidth: 18; horizontalAlignment: Text.AlignHCenter }
                                Label { text: modelData.name; color: win.page === index ? theme.foreground : Qt.lighter(theme.muted, 1.4); Layout.fillWidth: true }
                                Label { text: "⌃" + modelData.key; color: theme.muted; font.pixelSize: 10; opacity: 0.7 }
                            }
                            background: Rectangle {
                                radius: Math.min(6, theme.radius)
                                color: win.page === index ? Qt.rgba(1, 1, 1, 0.06) : (parent.hovered ? Qt.rgba(1, 1, 1, 0.03) : "transparent")
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: statusCol.implicitHeight + 16
                        radius: Math.min(6, theme.radius)
                        color: Qt.rgba(1, 1, 1, 0.03)
                        ColumnLayout {
                            id: statusCol
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 4
                            Label {
                                text: backend.vaultConfigured ? (backend.vaultUnlocked ? "🔓 " + qsTr("Vault unlocked") : "🔒 " + qsTr("Vault locked")) : "○ " + qsTr("No vault")
                                color: theme.muted; font.pixelSize: 11
                                MouseArea { anchors.fill: parent; onClicked: backend.vaultUnlocked ? backend.lock() : (backend.vaultConfigured ? unlockDialog.open() : win.page = 8) }
                            }
                            Label {
                                text: (backend.syncRunning ? "● " : "○ ") + (backend.syncRunning ? qsTr("Sync on") : qsTr("Sync off"))
                                color: backend.syncRunning ? theme.good : theme.muted; font.pixelSize: 11
                            }
                            Label { text: qsTr("Press ? for shortcuts"); color: theme.muted; font.pixelSize: 11; opacity: 0.7 }
                        }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.page

                PageToday { }
                PageJournal { id: journalPage }
                PageCalendar { }
                PageTasks { }
                PagePlanner { }
                PageInsights { }
                PageHabits { }
                PageDevices { }
                PageSettings { }
            }
        }
    }

    QuickAddDialog { id: quick }
    UnlockDialog { id: unlockDialog }
    HelpOverlay { visible: win.helpVisible; onClose: win.helpVisible = false }
    ToastBar { id: toast }
}
