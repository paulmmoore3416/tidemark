import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property string lastExport: ""

    component SettingField: RowLayout {
        property string key
        property string fallback
        property string label
        property string hint
        Layout.fillWidth: true
        Label { text: label; color: theme.foreground; Layout.preferredWidth: 200 }
        TextField {
            Layout.fillWidth: true
            text: backend.setting(key, fallback)
            placeholderText: hint
            onEditingFinished: backend.setSetting(key, text)
        }
    }

    ColumnLayout {
        width: page.availableWidth
        spacing: 16
        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Settings")
            subtitle: qsTr("Tidemark %1 · data in %2").arg(backend.version).arg("~/.local/share/tidemark")
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            Layout.bottomMargin: 28
            columns: page.width > 1100 ? 2 : 1
            columnSpacing: 16
            rowSpacing: 16

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 8
                    SectionTitle { text: qsTr("Vault (end-to-end encryption)") }
                    Label { text: qsTr("AES-256-GCM, key derived from your passphrase with PBKDF2 (600,000 rounds). The passphrase is never stored or synced; lose it and encrypted entries cannot be recovered."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12 }
                    ColumnLayout {
                        visible: !backend.vaultConfigured
                        Layout.fillWidth: true
                        TextField { id: p1; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("New passphrase (8+ characters)") }
                        TextField { id: p2; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Repeat passphrase") }
                        Button {
                            text: qsTr("Set up vault"); highlighted: true
                            enabled: p1.text.length >= 8 && p1.text === p2.text
                            onClicked: { if (backend.setupVault(p1.text)) { p1.text = ""; p2.text = "" } }
                        }
                    }
                    ColumnLayout {
                        visible: backend.vaultConfigured
                        Layout.fillWidth: true
                        RowLayout {
                            Label { text: backend.vaultUnlocked ? "🔓 " + qsTr("Unlocked") : "🔒 " + qsTr("Locked"); color: theme.foreground; Layout.fillWidth: true }
                            Button { text: backend.vaultUnlocked ? qsTr("Lock now") : qsTr("Unlock"); onClicked: backend.vaultUnlocked ? backend.lock() : unlockDialog.open() }
                        }
                        CheckBox { text: qsTr("Encrypt new entries"); checked: backend.setting("vault.encrypt_new") === "1"; onToggled: backend.setSetting("vault.encrypt_new", checked ? "1" : "0") }
                        RowLayout {
                            Label { text: qsTr("Auto-lock after (minutes, 0 = never)"); color: theme.foreground; Layout.fillWidth: true }
                            SpinBox { from: 0; to: 240; value: parseInt(backend.setting("vault.auto_lock", "15")); onValueModified: backend.setSetting("vault.auto_lock", "" + value) }
                        }
                        Button { text: qsTr("Encrypt all existing entries"); enabled: backend.vaultUnlocked; onClicked: backend.encryptAll() }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: oldPass; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Current passphrase") }
                            TextField { id: newPass; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("New passphrase") }
                            Button { text: qsTr("Change"); enabled: newPass.text.length >= 8; onClicked: { if (backend.changePassphrase(oldPass.text, newPass.text)) { oldPass.text = ""; newPass.text = "" } } }
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("Planner") }
                    SettingField { label: qsTr("Workday starts"); key: "plan.day_start"; fallback: "09:00"; hint: "HH:mm" }
                    SettingField { label: qsTr("Workday ends"); key: "plan.day_end"; fallback: "17:30"; hint: "HH:mm" }
                    SettingField { label: qsTr("Peak energy from"); key: "plan.peak_start"; fallback: "09:00"; hint: "HH:mm" }
                    SettingField { label: qsTr("Peak energy until"); key: "plan.peak_end"; fallback: "12:00"; hint: "HH:mm" }
                    SettingField { label: qsTr("Workdays (1=Mon … 7=Sun)"); key: "plan.workdays"; fallback: "1,2,3,4,5"; hint: "1,2,3,4,5" }
                    SettingField { label: qsTr("Buffer between blocks (min)"); key: "plan.buffer"; fallback: "10" }
                    SettingField { label: qsTr("Longest block (min)"); key: "plan.max_chunk"; fallback: "90" }
                    SettingField { label: qsTr("Plan ahead (days)"); key: "plan.horizon"; fallback: "7" }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("Reminders") }
                    CheckBox { text: qsTr("Desktop notifications"); checked: backend.setting("remind.enabled", "1") === "1"; onToggled: backend.setSetting("remind.enabled", checked ? "1" : "0") }
                    SettingField { label: qsTr("Default event reminder (min)"); key: "remind.default"; fallback: "10" }
                    SettingField { label: qsTr("Daily journaling nudge"); key: "remind.journal_at"; fallback: "21:00"; hint: qsTr("HH:mm, empty to turn off") }
                    SettingField { label: qsTr("Device name"); key: "device_name"; fallback: backend.deviceName() }
                    SettingField { label: qsTr("Sync interval (min)"); key: "sync.interval"; fallback: "5" }
                    SettingField { label: qsTr("Server port"); key: "sync.port"; fallback: "47390" }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("Local AI copilot") }
                    Label { text: qsTr("Optional. Point it at an OpenAI-compatible server — Ollama, llama.cpp, LM Studio — ideally on this machine or your tailnet."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12 }
                    SettingField { id: endpoint; label: qsTr("Endpoint"); key: "ai.endpoint"; hint: "http://localhost:11434/v1" }
                    SettingField { label: qsTr("Model"); key: "ai.model"; fallback: "llama3.2"; hint: "llama3.2" }
                    SettingField { label: qsTr("API key (if needed)"); key: "ai.key" }
                    Label {
                        visible: backend.aiConfigured() && !backend.aiLocal()
                        text: qsTr("⚠ This endpoint is not on your machine or network. Entries you send to it leave your device.")
                        color: theme.warn; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.columnSpan: parent.columns
                ColumnLayout {
                    width: parent.width
                    spacing: 8
                    SectionTitle { text: qsTr("Import & export") }
                    Label { text: qsTr("Import by dropping a file or folder onto the window: .ics calendars (Google, Apple, Outlook, Thunderbird), Day One .zip/.json, Tidemark backups, or Markdown (Obsidian, Joplin, Journey exports)."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    RowLayout {
                        TextField { id: importField; Layout.fillWidth: true; placeholderText: qsTr("…or paste a path here and press Enter"); onAccepted: { backend.importPath("file://" + text); text = "" } }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Button { text: qsTr("Full backup (.json)"); onClicked: page.lastExport = backend.exportAs("json") }
                        Button { text: qsTr("Markdown files"); onClicked: page.lastExport = backend.exportAs("md") }
                        Button { text: qsTr("Calendar (.ics)"); onClicked: page.lastExport = backend.exportAs("ics") }
                        Button { text: qsTr("Printable book (.html)"); onClicked: page.lastExport = backend.exportAs("html") }
                        Button { text: qsTr("Open export folder"); flat: true; visible: page.lastExport !== ""; onClicked: backend.openPath(page.lastExport.substring(0, page.lastExport.lastIndexOf("/"))) }
                    }
                    Label { text: page.lastExport; visible: text !== ""; color: theme.muted; font.pixelSize: 11 }
                }
            }
        }
    }
}
