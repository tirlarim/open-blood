import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

// The lighting animation as three channel graphs over time. Palette mode edits the seven
// colors, one point per color in each graph; channel mode edits each channel's curve with
// handles.
SheetDialog {
    id: dialog

    property var curves: []
    signal saved(var animation)

    readonly property int sideWidth: 190
    readonly property var channelNames: ["Red", "Green", "Blue"]
    readonly property var channelColors: ["#ff453a", "#32d74b", "#0a84ff"]
    readonly property var paletteWaves: ["fade", "sine", "log", "steps", "sawtooth"]

    function edit(animation, selectedColor) {
        animationEditor.begin(animation, selectedColor ?? 0)
        open()
    }

    function capitalized(text) {
        return text.charAt(0).toUpperCase() + text.slice(1)
    }

    LightingEditor { id: animationEditor }

    title: "Lighting Animation"
    width: 840

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: -8
        spacing: 12
        Text {
            Layout.fillWidth: true
            text: animationEditor.usesChannels
                ? "Drag ○ to set the range and cycle length, ◆ to shift a curve in time."
                : "Drag a point to change one channel of a color, or click a color to select it."
            color: Theme.secondaryText
            font.pixelSize: 12
        }
        SegmentedControl {
            options: ["Palette", "Channels"]
            current: animationEditor.usesChannels ? 1 : 0
            Accessible.name: "Mode"
            onSelected: index => animationEditor.usesChannels = index === 1
        }
    }

    // Palette colors and the wave between them.
    ColumnLayout {
        visible: !animationEditor.usesChannels
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.rightMargin: 10
        spacing: 10
        RowLayout {
            spacing: 12
            ColumnLayout {
                Layout.preferredWidth: dialog.sideWidth
                spacing: 6
                Text { text: "Colors"; color: Theme.text; font { pixelSize: 12; weight: Font.DemiBold } }
                RowLayout {
                    spacing: 6
                    Text { text: "Color " + (animationEditor.selectedColor + 1); color: Theme.secondaryText; font.pixelSize: 11 }
                    TextBox {
                        implicitWidth: 70
                        display: animationEditor.selectedHex
                        font.family: "monospace"
                        Accessible.name: "Color " + (animationEditor.selectedColor + 1) + " hex"
                        onCommitted: text => animationEditor.setSelectedHex(text)
                    }
                }
            }
            Item {
                id: swatches
                Layout.fillWidth: true
                implicitHeight: 44
                readonly property real step: (width - 26 - 10) / animationEditor.palette.length
                Repeater {
                    model: animationEditor.palette
                    delegate: AbstractButton {
                        id: swatch
                        required property int index
                        required property string modelData
                        readonly property bool selected: index === animationEditor.selectedColor
                        x: 26 + swatches.step * index - width / 2
                        width: 34; height: 44
                        Accessible.name: "Color " + (index + 1)
                        Accessible.selected: selected
                        onClicked: animationEditor.selectedColor = index
                        contentItem: Column {
                            spacing: 3
                            Rectangle {
                                width: 34; height: 24; radius: 6
                                color: "#" + swatch.modelData
                                border.color: swatch.selected ? "white" : Qt.rgba(1, 1, 1, 0.25)
                                border.width: swatch.selected ? 2 : 1
                            }
                            Text {
                                width: 34
                                horizontalAlignment: Text.AlignHCenter
                                text: swatch.index + 1
                                color: swatch.selected ? Theme.text : Theme.secondaryText
                                font { pixelSize: 10; weight: swatch.selected ? Font.Bold : Font.Normal }
                            }
                        }
                        background: null
                    }
                }
            }
        }
        RowLayout {
            spacing: 12
            Text {
                Layout.preferredWidth: dialog.sideWidth
                text: "Between colors"
                color: Theme.secondaryText
                font.pixelSize: 12
            }
            SegmentedControl {
                options: dialog.paletteWaves.map(wave => dialog.capitalized(wave))
                current: dialog.paletteWaves.indexOf(animationEditor.wave)
                Accessible.name: "Between colors"
                onSelected: index => animationEditor.wave = dialog.paletteWaves[index]
            }
            Item { Layout.fillWidth: true }
        }
    }

    Repeater {
        model: 3
        delegate: Rectangle {
            id: card
            required property int index
            readonly property var settings: animationEditor.channels[index]
            Layout.fillWidth: true
            implicitHeight: cardRow.implicitHeight + 20
            radius: 9
            color: Theme.chrome
            border.color: Theme.border

            RowLayout {
                id: cardRow
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 12
                ColumnLayout {
                    Layout.preferredWidth: dialog.sideWidth
                    Layout.maximumWidth: dialog.sideWidth
                    Layout.alignment: Qt.AlignTop
                    spacing: 6
                    RowLayout {
                        spacing: 6
                        Rectangle { implicitWidth: 9; implicitHeight: 9; radius: 4.5; color: dialog.channelColors[card.index] }
                        Text {
                            Layout.fillWidth: true
                            text: dialog.channelNames[card.index]
                            color: Theme.text
                            font { pixelSize: 13; weight: Font.DemiBold }
                        }
                        DropDown {
                            visible: animationEditor.usesChannels
                            implicitWidth: 100
                            implicitHeight: 22
                            font.pixelSize: 12
                            text: dialog.capitalized(card.settings.curve)
                            Accessible.name: dialog.channelNames[card.index] + " curve"
                            choices: dialog.curves.map(curve => ({
                                title: dialog.capitalized(curve), value: curve, current: curve === card.settings.curve
                            }))
                            onChosen: value => animationEditor.setCurve(card.index, value)
                        }
                    }
                    // Palette: the selected color's value in this channel.
                    NumberField {
                        visible: !animationEditor.usesChannels
                        title: "Color " + (animationEditor.selectedColor + 1)
                        accessibleName: dialog.channelNames[card.index] + " value"
                        value: card.settings.component
                        onEdited: value => animationEditor.setComponent(card.index, Math.round(value))
                    }
                    NumberField {
                        visible: animationEditor.usesChannels && card.settings.constant
                        title: "Level"
                        accessibleName: dialog.channelNames[card.index] + " level"
                        value: card.settings.high
                        onEdited: value => animationEditor.setLevel(card.index, Math.round(value))
                    }
                    Text {
                        visible: animationEditor.usesChannels && card.settings.constant
                        text: "A constant channel has no cycle."
                        color: Theme.secondaryText
                        font.pixelSize: 10
                    }
                    NumberField {
                        visible: animationEditor.usesChannels && !card.settings.constant
                        title: "Cycle"
                        accessibleName: dialog.channelNames[card.index] + " cycle"
                        value: card.settings.cycle
                        unit: card.settings.cycle === 0 ? "still" : "breaths"
                        onEdited: value => animationEditor.setCycle(card.index, value)
                        // A longer cycle is a smaller speed, one step at a time.
                        stepsValue: false
                        onStepped: direction => animationEditor.stepCycle(card.index, direction)
                    }
                    NumberField {
                        visible: animationEditor.usesChannels && !card.settings.constant
                        title: "Shift"
                        accessibleName: dialog.channelNames[card.index] + " shift"
                        value: card.settings.shift
                        unit: "°"
                        step: 15
                        onEdited: value => animationEditor.setShift(card.index, Math.round(value))
                    }
                    RowLayout {
                        visible: animationEditor.usesChannels && !card.settings.constant
                        spacing: 6
                        Text { Layout.preferredWidth: 40; text: "Range"; color: Theme.secondaryText; font.pixelSize: 11 }
                        TextBox {
                            implicitWidth: 44
                            display: card.settings.low
                            Accessible.name: dialog.channelNames[card.index] + " low"
                            onCommitted: text => { if (text.trim() !== "" && !isNaN(Number(text))) animationEditor.setLow(card.index, Math.round(Number(text))) }
                        }
                        Text { text: "–"; color: Theme.secondaryText; font.pixelSize: 12 }
                        TextBox {
                            implicitWidth: 44
                            display: card.settings.high
                            Accessible.name: dialog.channelNames[card.index] + " high"
                            onCommitted: text => { if (text.trim() !== "" && !isNaN(Number(text))) animationEditor.setHigh(card.index, Math.round(Number(text))) }
                        }
                    }
                }
                LightingGraph {
                    Layout.fillWidth: true
                    implicitHeight: animationEditor.usesChannels ? 118 : 104
                    editor: animationEditor
                    channel: card.index
                    Accessible.role: Accessible.Graphic
                    Accessible.name: dialog.channelNames[card.index] + " over time"
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.rightMargin: 10
        spacing: 12
        ColumnLayout {
            Layout.preferredWidth: dialog.sideWidth
            spacing: 2
            Text { text: "Mixed color"; color: Theme.text; font { pixelSize: 12; weight: Font.DemiBold } }
            Text { text: "Rear-centre LED"; color: Theme.secondaryText; font.pixelSize: 10 }
        }
        LightingGraph {
            Layout.fillWidth: true
            implicitHeight: 22
            kind: LightingGraph.Strip
            editor: animationEditor
            plotLeading: 26
            plotTrailing: 10
        }
    }
    Divider {}

    leadingButtons: [
        Text { text: "Speed"; color: Theme.secondaryText; font.pixelSize: 12 },
        Slider {
            id: speed
            implicitWidth: 220
            implicitHeight: 22
            from: 1
            to: animationEditor.speedCount
            stepSize: 1
            snapMode: Slider.SnapAlways
            value: animationEditor.speedPosition
            Accessible.name: "Speed"
            onMoved: animationEditor.speedPosition = Math.round(value)
            background: Rectangle {
                x: speed.leftPadding
                y: speed.topPadding + speed.availableHeight / 2 - 2
                width: speed.availableWidth
                height: 4
                radius: 2
                color: Theme.track
                Rectangle { width: speed.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
            }
            handle: Rectangle {
                x: speed.leftPadding + speed.visualPosition * (speed.availableWidth - width)
                y: speed.topPadding + speed.availableHeight / 2 - height / 2
                width: 12; height: 20; radius: 6
                color: "white"
                border.color: speed.visualFocus ? Theme.accent : Qt.rgba(0, 0, 0, 0.25)
                border.width: speed.visualFocus ? 2 : 1
            }
        },
        Text {
            text: animationEditor.speedPosition + " of " + animationEditor.speedCount
            color: Theme.text
            font { pixelSize: 12; weight: Font.DemiBold; features: { "tnum": 1 } }
        }
    ]
    buttons: [
        ActionButton { text: "Cancel"; onClicked: dialog.close() },
        ActionButton {
            text: "Use Animation"
            prominent: true
            enabled: animationEditor.edited
            onClicked: {
                dialog.close()
                dialog.saved(animationEditor.animation)
            }
        }
    ]
}
