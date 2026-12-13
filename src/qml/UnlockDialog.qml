import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    modal: true
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    anchors.centerIn: Overlay.overlay
    width: 420
    title: qsTr("Unlock vault")
    standardButtons: Dialog.Ok | Dialog.Cancel
    onOpened: { pass.text = ""; pass.forceActiveFocus() }
    onAccepted: backend.unlock(pass.text)
    background: Rectangle { color: theme.surface; radius: theme.radius }
    ColumnLayout {
        anchors.fill: parent
        Label { text: qsTr("Encrypted entries open only with your passphrase. It never leaves this device."); wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.muted }
        TextField { id: pass; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Passphrase"); onAccepted: dialog.accept() }
    }
}
