import QtQuick
import QtQuick.Layouts
import OpenBlood

Panel {
    id: panel

    required property DeviceSettings settings

    title: "Resolution"
    icon: "crosshair"

    Text {
        visible: !panel.settings.hasResolution
        text: "CPI profile unavailable."
        color: Theme.secondaryText
        font.pixelSize: 13
    }

    ColumnLayout {
        visible: panel.settings.hasResolution
        Layout.fillWidth: true
        spacing: 9

        Text {
            text: panel.settings.activeCpiDisplay + " CPI"
            color: Theme.text
            font { pixelSize: 28; weight: Font.DemiBold; features: { "tnum": 1 } }
        }
        RowLayout {
            spacing: 5
            Repeater {
                model: panel.settings.cpiPresets
                delegate: Rectangle {
                    id: tile
                    required property var modelData
                    readonly property bool selected: panel.settings.selectedCpiPreset === modelData.number
                    Layout.fillWidth: true
                    implicitHeight: 42
                    radius: 6
                    color: Theme.inset
                    border.color: selected ? Theme.accent : Theme.border
                    opacity: modelData.enabled ? 1 : 0.45
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: "Preset " + modelData.number + ", " + modelData.display + " CPI" + (modelData.active ? ", active" : "")
                    Accessible.checked: selected
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2
                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 4
                            Text {
                                text: "Preset " + tile.modelData.number
                                color: tile.selected ? Theme.text : Theme.secondaryText
                                font { pixelSize: 11; weight: Font.Medium }
                            }
                            Rectangle {
                                visible: tile.modelData.active
                                implicitWidth: 5; implicitHeight: 5; radius: 2.5
                                color: Theme.accent
                            }
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: tile.modelData.display
                            color: Theme.text
                            font { pixelSize: 14; weight: Font.DemiBold; features: { "tnum": 1 } }
                        }
                    }
                    TapHandler { onTapped: panel.settings.selectedCpiPreset = tile.modelData.number }
                }
            }
        }
        Divider {}
        RowLayout {
            Text {
                text: "Preset " + panel.settings.selectedCpiPreset
                color: Theme.text
                font { pixelSize: 17; weight: Font.DemiBold }
            }
            Item { Layout.fillWidth: true }
            ToggleSwitch {
                visible: panel.settings.resolutionWritable && panel.settings.hasSelectedAxes
                text: "Link X/Y"
                checked: panel.settings.cpiLinked
                onToggled: panel.settings.cpiLinked = checked
            }
        }
        CpiSlider {
            visible: panel.settings.resolutionWritable && panel.settings.hasSelectedAxes
            label: panel.settings.cpiLinked ? "X/Y" : "X"
            value: panel.settings.selectedX
            minimum: panel.settings.cpiMin
            maximum: panel.settings.cpiMax
            step: panel.settings.cpiStep
            onMoved: value => panel.settings.setSelectedAxes(value, panel.settings.cpiLinked ? value : panel.settings.selectedY)
        }
        CpiSlider {
            visible: panel.settings.resolutionWritable && panel.settings.hasSelectedAxes && !panel.settings.cpiLinked
            label: "Y"
            value: panel.settings.selectedY
            minimum: panel.settings.cpiMin
            maximum: panel.settings.cpiMax
            step: panel.settings.cpiStep
            onMoved: value => panel.settings.setSelectedAxes(panel.settings.selectedX, value)
        }
        RowLayout {
            Text {
                text: panel.settings.selectedCpiDisplay + " CPI"
                color: Theme.text
                font { pixelSize: 14; weight: Font.DemiBold; family: "monospace" }
            }
            Item { Layout.fillWidth: true }
            TintButton {
                text: "Make active"
                enabled: panel.settings.canMakeActive
                onClicked: panel.settings.makeActive()
            }
        }
    }
}
