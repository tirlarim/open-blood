import QtQuick
import QtQuick.Layouts
import OpenBlood

// Left Click Programming: buttons N and 3 send a click series, and the main buttons can
// be swapped.
Panel {
    id: panel

    required property DeviceSettings settings

    title: "Buttons"
    icon: "buttons"

    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: "Button 1 always sends a single left click. N and 3 send the click series chosen below."
        color: Theme.secondaryText
        font.pixelSize: 12
    }
    Divider {}
    Repeater {
        model: ["1", "N", "3"]
        delegate: RowLayout {
            id: clickRow
            required property string modelData
            readonly property string action: (panel.settings.revision, panel.settings.clickAction(modelData))
            Layout.minimumHeight: 28
            spacing: 8
            Text { Layout.preferredWidth: 84; text: clickRow.modelData; color: Theme.secondaryText; font.pixelSize: 13 }
            Text {
                visible: clickRow.modelData === "1"
                leftPadding: 10
                text: "Single click"
                color: Theme.text
                font { pixelSize: 13; weight: Font.Medium }
            }
            DropDown {
                visible: clickRow.modelData !== "1"
                implicitWidth: 160
                enabled: panel.settings.customClicks
                text: Catalog.clickActionTitle(clickRow.action)
                Accessible.name: "Action for " + clickRow.modelData
                choices: Catalog.clickActionChoices(clickRow.action).map(choice => ({
                    title: choice.title, value: choice.id, current: choice.id === clickRow.action
                }))
                onChosen: value => panel.settings.setClickAction(clickRow.modelData, value)
            }
        }
    }
    Divider {}
    CheckField {
        text: "Swap left and right buttons"
        enabled: panel.settings.customClicks
        checked: panel.settings.swapsButtons
        onToggled: panel.settings.swapsButtons = checked
    }
}
