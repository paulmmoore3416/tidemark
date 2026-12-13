import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property bool reveal: false
    property string mesh: { backend.syncStatus; return backend.meshSecret() }
    property var peerList: { backend.syncStatus; backend.revision; return backend.peers() }
    property string pairing: { backend.syncStatus; return backend.pairingUrl() }
    property string browserUrl: { backend.syncStatus; return backend.companionUrl() }

    ColumnLayout {
        width: page.availableWidth
        spacing: 16
        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Devices & sync")
            subtitle: qsTr("Peer-to-peer and end-to-end encrypted. No account, no cloud: your devices talk to each other directly.")
            Button { text: qsTr("Sync now"); enabled: backend.syncRunning && page.mesh !== ""; onClicked: backend.syncNow() }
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
                    SectionTitle { text: qsTr("This device") }
                    RowLayout {
                        Layout.fillWidth: true
                        Switch { checked: backend.syncRunning; onToggled: backend.setSyncEnabled(checked) }
                        Label { text: backend.syncRunning ? qsTr("Sync and companion server on") : qsTr("Sync and companion server off"); color: theme.foreground; Layout.fillWidth: true }
                    }
                    Label { text: backend.syncStatus; color: theme.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true; visible: text !== "" }
                    Label { text: qsTr("Name: %1 · Port %2").arg(backend.deviceName()).arg(backend.setting("sync.port", "47390")); color: theme.muted; font.pixelSize: 12 }
                    Label { text: qsTr("Addresses: %1").arg(backend.addresses().join(", ")); color: theme.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { text: qsTr("With a firewall (UFW), allow TCP 47390 and UDP 47391 from your LAN or tailnet — see the sync guide."); color: theme.muted; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 8
                    SectionTitle { text: qsTr("Sync mesh") }
                    Label {
                        visible: page.mesh === ""
                        text: qsTr("Create a mesh on your first computer, then join it from the others with the same code.")
                        color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true
                    }
                    Button { visible: page.mesh === ""; text: qsTr("Create a new mesh"); highlighted: true; onClicked: backend.createMesh() }
                    RowLayout {
                        visible: page.mesh === ""
                        Layout.fillWidth: true
                        TextField { id: joinCode; Layout.fillWidth: true; placeholderText: "TM-XXXX-XXXX-…" }
                        Button { text: qsTr("Join"); onClicked: backend.joinMesh(joinCode.text) }
                    }
                    RowLayout {
                        visible: page.mesh !== ""
                        Layout.fillWidth: true
                        Label { text: page.reveal ? page.mesh : "TM-••••-••••-••••-••••"; font.family: "monospace"; color: theme.foreground; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
                        Button { text: page.reveal ? qsTr("Hide") : qsTr("Show"); flat: true; onClicked: page.reveal = !page.reveal }
                    }
                    Label { visible: page.mesh !== ""; text: qsTr("Anyone with this code can sync with your devices. Treat it like a password."); color: theme.warn; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 6
                    SectionTitle { text: qsTr("Peers") }
                    Label { visible: page.peerList.length === 0; text: qsTr("Devices in the same mesh on your network appear here automatically. Add others (for example over Tailscale) by address."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Repeater {
                        model: page.peerList
                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label { text: (modelData.last_error ? "⚠ " : "● ") + modelData.name; color: modelData.last_error ? theme.warn : theme.foreground }
                                Label { text: modelData.host + ":" + modelData.port + (modelData.last_sync ? " · " + qsTr("last sync %1").arg(String(modelData.last_sync).replace("T", " ").substring(0, 16)) : "") + (modelData.last_error ? " · " + modelData.last_error : ""); color: theme.muted; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                            }
                            ToolButton { text: "✕"; onClicked: backend.removePeer(modelData.id) }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: host; Layout.fillWidth: true; placeholderText: qsTr("Host or IP (e.g. 100.64.0.2)") }
                        TextField { id: port; Layout.preferredWidth: 80; text: "47390" }
                        Button { text: qsTr("Add"); enabled: host.text !== "" && page.mesh !== ""; onClicked: { backend.addPeer(host.text, parseInt(port.text)); host.text = "" } }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                ColumnLayout {
                    width: parent.width
                    spacing: 8
                    SectionTitle { text: qsTr("Phone") }
                    Label { text: qsTr("Install the Tidemark Android app, then scan this code with it. It links to this computer and keeps working offline, syncing when it can reach it."); color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { visible: !backend.syncRunning; text: qsTr("Turn the server on (above) so the phone can connect."); color: theme.warn; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    RowLayout {
                        spacing: 16
                        ColumnLayout {
                            Image { source: backend.qr(page.pairing); Layout.preferredWidth: 180; Layout.preferredHeight: 180; fillMode: Image.PreserveAspectFit; smooth: false }
                            Label { text: qsTr("Android app"); color: theme.muted; font.pixelSize: 11; Layout.alignment: Qt.AlignHCenter }
                        }
                        ColumnLayout {
                            Image { source: backend.qr(page.browserUrl); Layout.preferredWidth: 180; Layout.preferredHeight: 180; fillMode: Image.PreserveAspectFit; smooth: false }
                            Label { text: qsTr("Any browser"); color: theme.muted; font.pixelSize: 11; Layout.alignment: Qt.AlignHCenter }
                        }
                    }
                    TextField { Layout.fillWidth: true; readOnly: true; text: page.browserUrl; selectByMouse: true; font.pixelSize: 11 }
                    RowLayout {
                        Label { text: qsTr("Address for the phone"); color: theme.muted }
                        ComboBox {
                            Layout.fillWidth: true
                            model: backend.addresses()
                            currentIndex: Math.max(0, model.indexOf(backend.setting("companion.host", model[0] || "")))
                            onActivated: (i) => backend.setSetting("companion.host", model[i])
                        }
                    }
                    Button { text: qsTr("Revoke phone access (new token)"); flat: true; Material.foreground: theme.bad; onClicked: backend.rotateToken() }
                }
            }
        }
    }
}
