import QtQuick
import QtQuick.Layouts
import OpenBlood

// Left Click Programming: the left button follows the click mode that 1, N, and 3 select.
// 1 sends a single click, N and 3 send the click series chosen here, and the other inputs
// keep their ordinary assignments.
Panel {
    id: panel

    required property DeviceSettings settings
    signal editRequested(string input)

    title: "Buttons"
    icon: "buttons"

    RowLayout {
        spacing: 16
        Repeater {
            model: [["left", "right", "middle", "forward", "back"], ["scroll-up", "scroll-down", "1", "N", "3"]]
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
                        readonly property bool clickMode: ["1", "N", "3"].includes(modelData)
                        readonly property string label: clickMode ? ""
                            : (panel.settings.revision, panel.settings.assignmentLabel(modelData))
                        readonly property bool editable: !clickMode
                            && (panel.settings.revision, panel.settings.canEdit(modelData))
                        readonly property string clickAction: clickMode && modelData !== "1"
                            ? (panel.settings.revision, panel.settings.clickAction(modelData)) : ""
                        Layout.fillWidth: true
                        Layout.minimumHeight: 28
                        spacing: 8
                        Text {
                            Layout.preferredWidth: 84
                            text: inputRow.clickMode ? inputRow.modelData : Catalog.inputTitle(inputRow.modelData)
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
                        DropDown {
                            visible: inputRow.clickMode && inputRow.modelData !== "1"
                            // Shrinks with the column, so narrow windows keep the card's edge.
                            Layout.fillWidth: true
                            Layout.minimumWidth: 80
                            Layout.maximumWidth: 160
                            text: Catalog.clickActionTitle(inputRow.clickAction)
                            Accessible.name: "Action for " + inputRow.modelData
                            choices: Catalog.clickActionChoices(inputRow.clickAction).map(choice => ({
                                title: choice.title, value: choice.id, current: choice.id === inputRow.clickAction
                            }))
                            onChosen: value => panel.settings.setClickAction(inputRow.modelData, value)
                        }
                        Text {
                            visible: !inputRow.editable && !(inputRow.clickMode && inputRow.modelData !== "1")
                            Layout.fillWidth: true
                            leftPadding: 10
                            text: inputRow.clickMode ? "Single click" : inputRow.label
                            color: Theme.text
                            font { pixelSize: 13; weight: Font.Medium }
                            elide: Text.ElideRight
                        }
                        Item {
                            visible: inputRow.clickMode && inputRow.modelData !== "1"
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
    CheckField {
        text: "Swap left and right buttons"
        checked: panel.settings.swapsButtons
        onToggled: panel.settings.swapsButtons = checked
    }
}
