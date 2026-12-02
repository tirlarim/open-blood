import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

// Picks a scroll wheel color. The wheel LED has a red and a green die and no blue, so the
// pad is a red × green square: green grows to the right, along the longer side, since the eye
// tells green shades apart best, and red grows upwards.
Popup {
    id: picker

    required property DeviceSettings settings
    property int slot: 0
    property string title: "Wheel"

    // The color while a drag runs. Each settings change updates the whole window, so a drag
    // updates only the picker and commits when it ends.
    property string dragged: ""
    readonly property string hex: dragged !== "" ? dragged : picker.settings.wheelColors[picker.slot] ?? "000000"
    readonly property int red: parseInt(hex.substring(0, 2), 16)
    readonly property int green: parseInt(hex.substring(2, 4), 16)
    readonly property string stock: ["ff0000", "00ff00", "ffff00"][picker.slot]
    readonly property var presets: [
        { name: "Red", hex: "ff0000" }, { name: "Orange", hex: "ff4000" }, { name: "Amber", hex: "ff9000" },
        { name: "Yellow", hex: "ffff00" }, { name: "Lime", hex: "90ff00" }, { name: "Green", hex: "00ff00" }
    ]

    function channel(value) {
        return Math.round(Math.min(255, Math.max(0, value))).toString(16).padStart(2, "0")
    }
    function setColor(red, green) {
        picker.dragged = ""
        picker.settings.setWheelColor(picker.slot, channel(red) + channel(green) + "00")
    }
    function drag(red, green) {
        picker.dragged = channel(red) + channel(green) + "00"
    }
    function commit() {
        if (picker.dragged !== "") {
            const value = picker.dragged
            picker.dragged = ""
            picker.settings.setWheelColor(picker.slot, value)
        }
    }

    onClosed: commit()

    width: 296
    padding: 14
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    background: Rectangle {
        radius: 10
        color: Theme.popup
        border.color: Theme.border
    }

    contentItem: ColumnLayout {
        spacing: 12

        RowLayout {
            spacing: 8
            Text { text: picker.title; color: Theme.text; font { pixelSize: 13; weight: Font.DemiBold } }
            Item { Layout.fillWidth: true }
            TextBox {
                implicitWidth: 74
                font.family: "monospace"
                display: picker.hex.toUpperCase()
                Accessible.name: "Wheel color as RRGG00"
                onCommitted: text => {
                    const value = text.trim().replace(/^#/, "").toLowerCase()
                    if (/^[0-9a-f]{4}(00)?$/.test(value))
                        picker.settings.setWheelColor(picker.slot, value.substring(0, 4) + "00")
                }
            }
        }

        Item {
            id: pad
            Layout.fillWidth: true
            implicitHeight: 168

            Canvas {
                id: square
                anchors.fill: parent
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const context = getContext("2d")
                    context.reset()
                    context.beginPath()
                    context.roundedRect(0, 0, width, height, 8, 8)
                    context.clip()
                    // Each column runs from its green alone at the bottom to green with full red at the top.
                    for (let x = 0; x < width; ++x) {
                        const green = Math.round(x / Math.max(1, width - 1) * 255)
                        const gradient = context.createLinearGradient(0, 0, 0, height)
                        gradient.addColorStop(0, Qt.rgba(1, green / 255, 0, 1))
                        gradient.addColorStop(1, Qt.rgba(0, green / 255, 0, 1))
                        context.fillStyle = gradient
                        context.fillRect(x, 0, 1, height)
                    }
                }
            }
            Rectangle {
                anchors.fill: parent
                radius: 8
                color: "transparent"
                border.color: Qt.rgba(1, 1, 1, 0.12)
            }
            Rectangle {
                x: picker.green / 255 * pad.width - width / 2
                y: (1 - picker.red / 255) * pad.height - height / 2
                width: 18; height: 18; radius: 9
                color: "#" + picker.hex
                border { color: "white"; width: 2.5 }
            }
            MouseArea {
                anchors.fill: parent
                Accessible.name: "Wheel color"
                function pick(mouse) {
                    picker.drag((1 - mouse.y / height) * 255, mouse.x / width * 255)
                }
                onPressed: mouse => pick(mouse)
                onPositionChanged: mouse => pick(mouse)
                onReleased: picker.commit()
                onCanceled: picker.commit()
            }
        }

        Repeater {
            model: [{ name: "Red", tint: "#ff3b30" }, { name: "Green", tint: "#34c759" }]
            delegate: RowLayout {
                id: channelRow
                required property var modelData
                required property int index
                readonly property int value: index === 0 ? picker.red : picker.green
                function set(value, dragging) {
                    const red = index === 0 ? value : picker.red
                    const green = index === 0 ? picker.green : value
                    if (dragging)
                        picker.drag(red, green)
                    else
                        picker.setColor(red, green)
                }
                spacing: 10
                Text {
                    Layout.preferredWidth: 40
                    text: channelRow.modelData.name
                    color: Theme.secondaryText
                    font.pixelSize: 12
                }
                Slider {
                    id: slider
                    Layout.fillWidth: true
                    from: 0; to: 255; stepSize: 1
                    value: channelRow.value
                    implicitHeight: 20
                    Accessible.name: channelRow.modelData.name
                    onMoved: channelRow.set(value, true)
                    onPressedChanged: if (!pressed) picker.commit()
                    background: Item {
                        x: slider.leftPadding
                        y: slider.topPadding + slider.availableHeight / 2 - 2
                        width: slider.availableWidth
                        height: 4
                        Rectangle { anchors.fill: parent; radius: 2; color: Theme.track }
                        Rectangle { width: slider.visualPosition * parent.width; height: 4; radius: 2; color: channelRow.modelData.tint }
                    }
                    handle: Rectangle {
                        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                        y: slider.topPadding + slider.availableHeight / 2 - height / 2
                        width: 12; height: 20; radius: 6
                        color: "white"
                        border.color: slider.visualFocus ? Theme.accent : Qt.rgba(0, 0, 0, 0.25)
                    }
                }
                TextBox {
                    implicitWidth: 46
                    horizontalAlignment: TextInput.AlignRight
                    display: String(channelRow.value)
                    Accessible.name: channelRow.modelData.name + " level"
                    onCommitted: text => {
                        const number = parseInt(text.trim(), 10)
                        if (!isNaN(number))
                            channelRow.set(number, false)
                    }
                }
            }
        }

        RowLayout {
            spacing: 8
            Repeater {
                model: picker.presets
                delegate: AbstractButton {
                    id: preset
                    required property var modelData
                    readonly property bool current: picker.hex === modelData.hex
                    implicitWidth: 20; implicitHeight: 20
                    Accessible.name: modelData.name
                    ToolTip.visible: hovered
                    ToolTip.text: modelData.name
                    hoverEnabled: true
                    onClicked: picker.settings.setWheelColor(picker.slot, modelData.hex)
                    background: Rectangle {
                        radius: 10
                        color: "#" + preset.modelData.hex
                        border { color: preset.current ? "white" : Qt.rgba(1, 1, 1, 0.2); width: preset.current ? 2 : 1 }
                    }
                }
            }
            Item { Layout.fillWidth: true }
            TintButton {
                text: "Stock"
                enabled: picker.hex !== picker.stock
                ToolTip.visible: hovered
                ToolTip.text: "The color the stock firmware shows: " + picker.stock.toUpperCase()
                onClicked: picker.settings.setWheelColor(picker.slot, picker.stock)
            }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "The wheel has red and green LEDs only. Brightness dims it with the rest of the mouse."
            color: Theme.secondaryText
            font.pixelSize: 11
        }
    }
}
