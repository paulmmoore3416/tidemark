import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Util.js" as U

SplitView {
    id: page
    orientation: Qt.Horizontal

    property string currentId: ""
    property var current: ({})
    property bool dirty: false
    property bool preview: false
    property string aiText: ""
    property string filterJournal: ""
    property string filterTag: ""
    property bool filterFavorites: false
    property var list: {
        backend.revision
        return backend.entries({ q: search.text, journal: filterJournal, tag: filterTag, favorite: filterFavorites, limit: 400 })
    }

    function focusSearch() { search.forceActiveFocus() }
    function reload() { if (currentId !== "") open(currentId) }

    function open(id) {
        saveNow()
        currentId = id
        current = backend.entry(id)
        load()
    }
    function create(template) {
        saveNow()
        currentId = ""
        var t = template || {}
        current = { title: t.title || "", body: t.body || "", tags: t.tags ? String(t.tags).split(",") : [], mood: 0, energy: 0,
                    journal: page.filterJournal || "", favorite: 0, encrypted: backend.vaultUnlocked && backend.setting("vault.encrypt_new") === "1" ? 1 : 0,
                    capsule_until: "", created: U.isoDateTime(new Date()), context: {} }
        load()
        body.forceActiveFocus()
    }
    function load() {
        loading = true
        title.text = current.title || ""
        body.text = current.body || ""
        tagsField.text = (current.tags || []).join(", ")
        mood.value = current.mood || 0
        energy.value = current.energy || 0
        location.text = current.location || ""
        journalBox.editText = current.journal || ""
        favorite.checked = current.favorite == 1
        encrypt.checked = current.encrypted == 1
        capsule.text = current.capsule_until ? String(current.capsule_until).substring(0, 10) : ""
        aiText = ""
        dirty = false
        loading = false
    }
    property bool loading: false
    function touch() { if (!loading) { dirty = true; autosave.restart() } }
    function saveNow() {
        autosave.stop()
        if (!dirty || current.locked || current.sealed) return
        if (currentId === "" && body.text.trim() === "" && title.text.trim() === "") { dirty = false; return }
        var entry = {
            title: title.text, body: body.text, tags: tagsField.text, mood: mood.value, energy: energy.value,
            location: location.text, journal: journalBox.editText, favorite: favorite.checked ? 1 : 0,
            encrypt: encrypt.checked, capsule_until: capsule.text
        }
        if (currentId !== "") entry.id = currentId
        else entry.created = current.created
        var id = backend.saveEntry(entry)
        if (id !== "") { currentId = id; dirty = false }
    }

    Timer { id: autosave; interval: 1200; onTriggered: page.saveNow() }
    Shortcut { sequence: "Ctrl+S"; enabled: win.page === 1; onActivated: page.saveNow() }

    Connections {
        target: backend
        function onAiResult(kind, text, error) { if (kind === "reflect") page.aiText = error !== "" ? "⚠ " + error : text }
        function onVaultChanged() { if (page.currentId !== "" && !page.dirty) page.open(page.currentId) }
    }

    // ---- list
    Rectangle {
        SplitView.preferredWidth: 360
        SplitView.minimumWidth: 260
        color: Qt.darker(theme.background, 1.06)
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                TextField { id: search; Layout.fillWidth: true; placeholderText: qsTr("Search the journal") }
                ToolButton {
                    text: "＋"
                    font.pixelSize: 18
                    onClicked: templateMenu.open()
                    ToolTip.visible: hovered; ToolTip.text: qsTr("New entry from a template")
                    Menu {
                        id: templateMenu
                        Repeater {
                            model: backend.templates()
                            MenuItem { text: modelData.name; onTriggered: page.create(modelData) }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                ComboBox {
                    Layout.fillWidth: true
                    model: { backend.revision; return [qsTr("All journals")].concat(backend.journals()) }
                    onActivated: (i) => page.filterJournal = i === 0 ? "" : model[i]
                }
                ToolButton { text: page.filterFavorites ? "★" : "☆"; onClicked: page.filterFavorites = !page.filterFavorites; ToolTip.visible: hovered; ToolTip.text: qsTr("Favorites only") }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: { backend.revision; return backend.tags().slice(0, 14) }
                    Rectangle {
                        radius: Math.min(4, theme.radius)
                        color: page.filterTag === modelData.tag ? theme.accent : Qt.rgba(1, 1, 1, 0.06)
                        implicitWidth: tl.implicitWidth + 12; implicitHeight: tl.implicitHeight + 6
                        Label { id: tl; anchors.centerIn: parent; text: "#" + modelData.tag; font.pixelSize: 11; color: page.filterTag === modelData.tag ? theme.accentForeground : theme.foreground }
                        MouseArea { anchors.fill: parent; onClicked: page.filterTag = page.filterTag === modelData.tag ? "" : modelData.tag }
                    }
                }
            }
            ListView {
                id: listView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: page.list
                spacing: 2
                delegate: ItemDelegate {
                    width: listView.width
                    highlighted: modelData.id === page.currentId
                    onClicked: page.open(modelData.id)
                    contentItem: ColumnLayout {
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: (modelData.favorite ? "★ " : "") + (modelData.sealed ? "⏳ " : modelData.locked ? "🔒 " : "") + modelData.title; color: theme.foreground; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: U.mood(modelData.mood); visible: modelData.mood > 0 }
                        }
                        Label { text: modelData.excerpt; color: theme.muted; font.pixelSize: 12; maximumLineCount: 2; wrapMode: Text.Wrap; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label {
                            text: { translator.language; var d = U.parse(modelData.created); return d ? d.toLocaleString(Qt.locale(), "ddd d MMM yyyy · HH:mm") : "" }
                            color: theme.muted; font.pixelSize: 11; opacity: 0.8
                        }
                    }
                }
                Label { anchors.centerIn: parent; visible: listView.count === 0; text: search.text ? qsTr("No matches") : qsTr("No entries yet — press Ctrl+N"); color: theme.muted }
            }
            Label { text: qsTr("%n entries", "", listView.count); color: theme.muted; font.pixelSize: 11 }
        }
    }

    // ---- editor
    Item {
        SplitView.fillWidth: true
        Label {
            anchors.centerIn: parent
            visible: page.currentId === "" && !page.dirty && page.current.created === undefined
            text: qsTr("Select an entry, or press Ctrl+N to write")
            color: theme.muted
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 10
            visible: page.currentId !== "" || page.current.created !== undefined

            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: title
                    Layout.fillWidth: true
                    placeholderText: qsTr("Title")
                    font.pixelSize: 22
                    enabled: !page.current.locked && !page.current.sealed
                    onTextEdited: page.touch()
                }
                ToolButton { id: favorite; checkable: true; text: checked ? "★" : "☆"; font.pixelSize: 18; onToggled: page.touch(); ToolTip.visible: hovered; ToolTip.text: qsTr("Favorite") }
                ToolButton { text: page.preview ? "✎" : "👁"; onClicked: page.preview = !page.preview; ToolTip.visible: hovered; ToolTip.text: page.preview ? qsTr("Edit") : qsTr("Preview Markdown") }
                ToolButton {
                    text: "⋯"
                    onClicked: moreMenu.open()
                    Menu {
                        id: moreMenu
                        MenuItem { text: qsTr("Reflect with AI"); enabled: backend.aiConfigured() && !backend.aiBusy; onTriggered: backend.aiReflect(body.text) }
                        MenuItem { text: qsTr("Delete entry"); enabled: page.currentId !== ""; onTriggered: confirmDelete.open() }
                    }
                }
            }
            Label {
                text: {
                    translator.language
                    var d = U.parse(page.current.created)
                    var parts = [d ? d.toLocaleString(Qt.locale(), "dddd d MMMM yyyy · HH:mm") : ""]
                    if (page.current.word_count) parts.push(qsTr("%n words", "", page.current.word_count))
                    if (page.current.weather) parts.push(page.current.weather)
                    parts.push(page.dirty ? qsTr("editing…") : (page.currentId !== "" ? qsTr("saved") : ""))
                    return parts.filter(function(p) { return p !== "" }).join("  ·  ")
                }
                color: theme.muted; font.pixelSize: 12
            }

            Flow {
                Layout.fillWidth: true
                spacing: 10
                enabled: !page.current.locked && !page.current.sealed
                MoodPicker { id: mood; label: qsTr("Mood"); onPicked: page.touch() }
                MoodPicker { id: energy; label: qsTr("Energy"); faces: ["▁", "▂", "▄", "▆", "█"]; onPicked: page.touch() }
                ComboBox {
                    id: journalBox
                    editable: true
                    width: 150
                    model: { backend.revision; return backend.journals() }
                    onEditTextChanged: page.touch()
                }
                TextField { id: tagsField; width: 200; placeholderText: qsTr("tags, comma separated"); onTextEdited: page.touch() }
                TextField { id: location; width: 160; placeholderText: qsTr("Location"); onTextEdited: page.touch() }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.surface
                radius: theme.radius
                Label {
                    anchors.centerIn: parent
                    visible: page.current.locked === true || page.current.sealed === true
                    width: parent.width - 60
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    color: theme.muted
                    text: page.current.sealed ? qsTr("⏳ This time capsule is sealed until %1.\nIt will open on that day.").arg(String(page.current.capsule_until).substring(0, 10))
                                              : qsTr("🔒 This entry is encrypted. Unlock the vault to read it.")
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.verticalCenter
                    anchors.topMargin: 40
                    visible: page.current.locked === true && !page.current.sealed
                    text: qsTr("Unlock")
                    onClicked: unlockDialog.open()
                }
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 4
                    visible: !page.current.locked && !page.current.sealed
                    TextArea {
                        id: body
                        visible: !page.preview
                        wrapMode: TextEdit.Wrap
                        font.pixelSize: 16
                        placeholderText: qsTr("Write freely. Markdown works. Link entries with [[Title]] and people with @Name.")
                        background: null
                        onTextChanged: page.touch()
                    }
                }
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 16
                    visible: page.preview && !page.current.locked && !page.current.sealed
                    Label {
                        width: parent.width
                        text: body.text
                        textFormat: Text.MarkdownText
                        wrapMode: Text.Wrap
                        color: theme.foreground
                        font.pixelSize: 16
                        onLinkActivated: (link) => Qt.openUrlExternally(link)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                CheckBox {
                    id: encrypt
                    text: "🔒 " + qsTr("Encrypt")
                    enabled: backend.vaultUnlocked
                    onToggled: page.touch()
                    ToolTip.visible: hovered && !backend.vaultUnlocked
                    ToolTip.text: qsTr("Set up or unlock the vault in Settings to encrypt entries")
                }
                Label { text: "⏳ " + qsTr("Seal until"); color: theme.muted }
                TextField {
                    id: capsule
                    Layout.preferredWidth: 130
                    placeholderText: "YYYY-MM-DD"
                    inputMask: ""
                    onTextEdited: page.touch()
                    ToolTip.visible: activeFocus
                    ToolTip.text: qsTr("Time capsule: the entry stays sealed until this date")
                }
                Item { Layout.fillWidth: true }
                Label { text: qsTr("Drop files here to attach"); color: theme.muted; font.pixelSize: 11 }
            }

            // Context threads: links, backlinks, people, meeting.
            Card {
                Layout.fillWidth: true
                visible: page.currentId !== "" && (ctx.hasAny || page.aiText !== "")
                property var c: page.current.context || {}
                id: ctxCard
                ColumnLayout {
                    id: ctx
                    width: parent.width
                    spacing: 6
                    property bool hasAny: (ctxCard.c.backlinks || []).length + (ctxCard.c.outgoing || []).length + (ctxCard.c.people || []).length > 0 || ctxCard.c.event !== undefined
                    SectionTitle { text: qsTr("Context threads"); visible: ctx.hasAny }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: ctx.hasAny
                        Repeater {
                            model: ctxCard.c.outgoing || []
                            Button { flat: true; text: "→ " + modelData.title; enabled: modelData.id !== ""; onClicked: page.open(modelData.id) }
                        }
                        Repeater {
                            model: (ctxCard.c.backlinks || []).slice(0, 6)
                            Button { flat: true; text: "← " + modelData.title + " · " + String(modelData.created).substring(5, 10); onClicked: page.open(modelData.id) }
                        }
                        Label {
                            visible: (ctxCard.c.backlinks || []).length > 6
                            text: qsTr("+%1 more linking here").arg((ctxCard.c.backlinks || []).length - 6)
                            color: theme.muted; topPadding: 12
                        }
                        Repeater {
                            model: ctxCard.c.people || []
                            Button { flat: true; text: "@" + modelData; onClicked: { search.text = "@" + modelData } }
                        }
                        Button { flat: true; visible: ctxCard.c.event !== undefined; text: "▦ " + (ctxCard.c.event ? ctxCard.c.event.title : "") }
                    }
                    Label { visible: page.aiText !== ""; text: page.aiText; textFormat: Text.MarkdownText; wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.foreground }
                    BusyIndicator { visible: backend.aiBusy; running: visible; Layout.preferredHeight: 28; Layout.preferredWidth: 28 }
                }
            }
        }
    }

    Dialog {
        id: confirmDelete
        anchors.centerIn: Overlay.overlay
        modal: true
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
        title: qsTr("Delete this entry?")
        standardButtons: Dialog.Yes | Dialog.No
        background: Rectangle { color: theme.surface; radius: theme.radius }
        Label { text: qsTr("It will be removed on all synced devices."); color: theme.muted }
        onAccepted: { backend.deleteEntry(page.currentId); page.currentId = ""; page.current = ({}); page.dirty = false }
    }
}
