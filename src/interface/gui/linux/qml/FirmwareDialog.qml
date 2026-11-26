import QtQuick
import QtQuick.Layouts

// Confirms a factory firmware install: recovery from the bootloader or a mode switch.
SheetDialog {
    id: dialog

    property bool recovery: false
    property string model
    property var images: []
    property int index: 0
    signal confirmed(int index)

    function ask(index) {
        dialog.index = index
        open()
    }

    title: recovery ? "Restore factory firmware?" : "Switch programming mode?"
    FirmwareDetails { model: dialog.model; images: dialog.images; selected: dialog.index }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: dialog.recovery
            ? "Recovery resets the mouse to factory settings. Keep it connected until it restarts."
            : "Switching modes installs factory firmware and resets the mouse settings. Keep the mouse connected until it restarts."
        color: Theme.secondaryText
        font.pixelSize: 13
    }
    buttons: [
        ActionButton { text: "Cancel"; onClicked: dialog.close() },
        ActionButton {
            text: dialog.recovery ? "Restore Firmware" : "Switch Mode"
            prominent: true
            onClicked: {
                dialog.close()
                dialog.confirmed(dialog.index)
            }
        }
    ]
}
