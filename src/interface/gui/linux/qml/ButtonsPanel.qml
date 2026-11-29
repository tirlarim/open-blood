import QtQuick
import QtQuick.Layouts
import OpenBlood

// Full Key Programming: the button preset and an action for every input.
Panel {
    id: panel

    required property DeviceController controller
    required property DeviceSettings settings
    signal editRequested(string input)

    title: "Buttons"
    icon: "buttons"

    RowLayout {
        spacing: 10
        Text { text: "Profile"; color: Theme.text; font { pixelSize: 13; weight: Font.Medium } }
        DropDown {
            implicitWidth: 96
            text: "Profile " + panel.settings.buttonPreset
            Accessible.name: "Button profile"
            choices: Array.from({ length: Math.max(1, panel.settings.enabledButtonPresets) }, (_, i) => ({
                title: "Profile " + (i + 1), value: i + 1, current: i + 1 === panel.settings.buttonPreset
            }))
            onChosen: value => panel.controller.inspectPreset(value)
        }
        Item { Layout.fillWidth: true }
    }
    Divider {}
    RowLayout {
        spacing: 16
        Repeater {
            model: [["left", "right", "middle", "forward", "back"], ["scroll-up", "scroll-down", "1", "n", "3"]]
            delegate: ColumnLayout {
                id: column
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 3
                Repeater {
                    model: column.modelData
                    delegate: RowLayout {
                        id: inputRow
                        required property string modelData
                        readonly property string label: (panel.settings.revision, panel.settings.assignmentLabel(modelData))
                        readonly property bool editable: (panel.settings.revision, panel.settings.canEdit(modelData))
                        Layout.fillWidth: true
                        Layout.minimumHeight: 28
                        spacing: 8
                        Text {
                            Layout.preferredWidth: 84
                            text: Catalog.inputTitle(inputRow.modelData)
                            color: Theme.secondaryText
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }
                        TintButton {
                            visible: inputRow.editable
                            Layout.fillWidth: true
                            text: inputRow.label
                            trailingIcon: "pencil"
                            Accessible.name: "Edit " + Catalog.inputTitle(inputRow.modelData) + ", " + inputRow.label
                            onClicked: panel.editRequested(inputRow.modelData)
                        }
                        Text {
                            visible: !inputRow.editable
                            Layout.fillWidth: true
                            leftPadding: 10
                            text: inputRow.label
                            color: Theme.text
                            font { pixelSize: 13; weight: Font.Medium }
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
    // Keeps the rows at the top when the panel stretches to the row height.
    Item { Layout.fillHeight: true }
}
