import QtQuick
import QtQuick.Layouts

// Confirms a firmware install: recovery from the bootloader, a mode switch, or the same
// firmware with the lighting animation patch.
SheetDialog {
    id: dialog

    property bool recovery: false
    property string model
    property var images: []
    property int index: 0
    // Whether to install the lighting animation patch, when the image takes it.
    property bool installsAnimations: false
    readonly property var image: images[index] ?? ({})
    readonly property bool addsAnimations: !recovery && image.current === true
    signal confirmed(int index, bool animations)

    function ask(index, animations) {
        dialog.index = index
        dialog.installsAnimations = animations === true
        open()
    }

    title: recovery ? "Restore factory firmware?" : addsAnimations ? "Install lighting animations?" : "Switch programming mode?"
    FirmwareDetails { model: dialog.model; images: dialog.images; selected: dialog.index }
    ColumnLayout {
        visible: !dialog.recovery && !dialog.addsAnimations && dialog.image.supportsAnimations === true
        Layout.fillWidth: true
        spacing: 4
        ToggleSwitch {
            Layout.fillWidth: true
            leftPadding: 0
            rightPadding: 0
            text: "Lighting animations"
            checked: dialog.installsAnimations
            onToggled: dialog.installsAnimations = checked
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Adds the animation presets and editor to the Effect menu. The animations run on the mouse's processor."
            color: Theme.secondaryText
            font.pixelSize: 12
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: dialog.recovery
            ? "Recovery resets the mouse to factory settings. Keep it connected until it restarts."
            : dialog.addsAnimations
            ? "This installs the same firmware with lighting animations and resets the mouse settings. Keep the mouse connected until it restarts."
            : "Switching modes installs factory firmware and resets the mouse settings. Keep the mouse connected until it restarts."
        color: Theme.secondaryText
        font.pixelSize: 13
    }
    buttons: [
        ActionButton { text: "Cancel"; onClicked: dialog.close() },
        ActionButton {
            text: dialog.recovery ? "Restore Firmware" : dialog.addsAnimations ? "Install" : "Switch Mode"
            prominent: true
            onClicked: {
                dialog.close()
                dialog.confirmed(dialog.index, !dialog.recovery && (dialog.addsAnimations || dialog.installsAnimations))
            }
        }
    ]
}
