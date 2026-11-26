import QtQuick
import QtQuick.Layouts
import OpenBlood

// Model name, programming mode with its firmware switch, firmware version, and the
// app menu.
RowLayout {
    id: header

    required property DeviceController controller
    signal firmwareRequested(int index)
    signal menuRequested(Item anchor)

    spacing: 12

    Rectangle {
        implicitWidth: 40; implicitHeight: 40; radius: 10
        color: Theme.panel
        Icon { anchors.centerIn: parent; name: "mouse"; color: Theme.accent; implicitWidth: 22; implicitHeight: 22 }
    }
    Text {
        Layout.fillWidth: true
        text: "Bloody " + header.controller.modelName
        color: Theme.text
        font { pixelSize: 24; weight: Font.DemiBold }
        elide: Text.ElideRight
    }
    ColumnLayout {
        spacing: 3
        DropDown {
            visible: header.controller.canSwitchFirmware
            Layout.alignment: Qt.AlignRight
            text: header.controller.modeTitle
            trailingIcon: "chevronDown"
            font.pixelSize: 12
            implicitHeight: 22
            enabled: !header.controller.busy
            Accessible.name: "Programming mode, " + header.controller.modeTitle
            choices: header.controller.firmwareImages.map(image => ({
                title: image.modeTitle, value: image.index, current: image.current, enabled: !image.current
            }))
            onChosen: value => header.firmwareRequested(value)
        }
        Text {
            visible: !header.controller.canSwitchFirmware
            Layout.alignment: Qt.AlignRight
            text: header.controller.modeTitle
            color: Theme.text
            font { pixelSize: 12; weight: Font.DemiBold }
        }
        Text {
            Layout.alignment: Qt.AlignRight
            text: "Firmware " + header.controller.firmwareVersion
            color: Theme.secondaryText
            font.pixelSize: 11
        }
    }
    MenuButton {
        Layout.alignment: Qt.AlignTop
        onClicked: header.menuRequested(this)
    }
}
