import QtQuick
import QtQuick.Layouts
import OpenBlood

Panel {
    id: panel

    required property DeviceSettings settings
    // The firmware image the mouse runs, from DeviceController.firmwareImages, if known.
    property var currentImage: null
    property bool busy: false
    property int labelWidth: 100
    property int valueWidth: 70
    signal editRequested()
    signal installRequested(int index)

    readonly property var shown: panel.settings.shownAnimation

    title: "Lighting"
    icon: "bulb"

    RowLayout {
        spacing: 12
        Text { Layout.preferredWidth: panel.labelWidth; text: "Effect"; color: Theme.secondaryText; font.pixelSize: 13 }
        DropDown {
            implicitWidth: 200
            enabled: panel.settings.editableButtons
            Accessible.name: "Lighting effect"
            text: panel.settings.effectTitle
            choices: panel.settings.effectChoices
            onChosen: value => {
                if (panel.settings.chooseEffect(value))
                    panel.editRequested()
            }
        }
        Item { Layout.fillWidth: true }
    }
    RowLayout {
        visible: panel.shown.wave !== undefined
        spacing: 12
        Text { Layout.preferredWidth: panel.labelWidth; text: "Animation"; color: Theme.secondaryText; font.pixelSize: 13 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            LightingGraph {
                Layout.fillWidth: true
                implicitHeight: 26
                kind: LightingGraph.Sparkline
                animation: panel.shown
            }
            LightingGraph {
                Layout.fillWidth: true
                implicitHeight: 6
                kind: LightingGraph.Strip
                animation: panel.shown
            }
        }
        ActionButton {
            visible: panel.settings.editableAnimation
            text: "Edit…"
            implicitHeight: 26
            enabled: panel.settings.editableButtons
            onClicked: panel.editRequested()
        }
    }
    RowLayout {
        visible: !panel.settings.hasAnimations && panel.currentImage !== null && panel.currentImage.supportsAnimations === true
        spacing: 12
        Text { Layout.preferredWidth: panel.labelWidth; text: "Animations"; color: Theme.secondaryText; font.pixelSize: 13 }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Presets and the animation editor need a firmware update, which resets the mouse settings."
            color: Theme.secondaryText
            font.pixelSize: 12
        }
        ActionButton {
            text: "Install…"
            implicitHeight: 26
            enabled: !panel.busy
            onClicked: panel.installRequested(panel.currentImage.index)
        }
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
