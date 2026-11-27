import QtQuick
import QtQuick.Layouts
import OpenBlood

Panel {
    id: panel

    required property DeviceSettings settings
    property int labelWidth: 100
    property int valueWidth: 70

    readonly property var effects: panel.settings.lightingEffects
    readonly property var effect: panel.settings.lightingEffect

    title: "Lighting"
    icon: "bulb"

    RowLayout {
        spacing: 12
        Text { Layout.preferredWidth: panel.labelWidth; text: "Effect"; color: Theme.secondaryText; font.pixelSize: 13 }
        DropDown {
            implicitWidth: 200
            enabled: panel.settings.editableButtons
            Accessible.name: "Lighting effect"
            text: {
                const known = panel.effects.find(e => e.id === panel.effect)
                return known ? known.label : panel.effect ?? "—"
            }
            choices: panel.effects.map(e => ({ title: e.label, value: e.id, current: e.id === panel.effect }))
            onChosen: value => panel.settings.lightingEffect = value
        }
        Item { Layout.fillWidth: true }
    }
    Divider {}
    SettingSlider {
        title: "Brightness"
        steps: panel.settings.brightnessLevels
        value: panel.settings.brightness
        labelWidth: panel.labelWidth
        valueWidth: panel.valueWidth
        onMoved: value => panel.settings.brightness = value
    }
}
