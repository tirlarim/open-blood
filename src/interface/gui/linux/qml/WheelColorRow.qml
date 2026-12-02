import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

// The Wheel row of the Lighting panel. Left Click Programming shows one color per click
// mode of the 1, N, and 3 buttons; Full Key Programming always shows slot 1.
RowLayout {
    id: row

    required property DeviceSettings settings
    property bool clickMode: false
    property int labelWidth: 100

    // Opens a slot's picker for the sample screens, or closes every picker for -1.
    function openPicker(slot) {
        for (let index = 0; index < swatches.count; ++index)
            swatches.itemAt(index).closePicker()
        const swatch = slot >= 0 ? swatches.itemAt(row.clickMode ? slot : 0) : null
        if (swatch)
            swatch.openPicker()
    }

    spacing: 12

    Text { Layout.preferredWidth: row.labelWidth; text: "Wheel"; color: Theme.secondaryText; font.pixelSize: 13 }
    Row {
        spacing: 6
        Repeater {
            id: swatches
            model: row.clickMode ? 3 : 1
            delegate: AbstractButton {
                id: swatch
                required property int index
                readonly property string button: ["1", "N", "3"][index]
                readonly property string hex: row.settings.wheelColors[index] ?? "000000"
                function openPicker() { picker.open() }
                function closePicker() { picker.close() }

                implicitWidth: content.implicitWidth + 18
                implicitHeight: 26
                hoverEnabled: true
                Accessible.name: row.clickMode ? "Wheel color in click mode " + button : "Wheel color"
                onClicked: picker.visible ? picker.close() : picker.open()

                contentItem: Item {
                    Row {
                        id: content
                        anchors.centerIn: parent
                        spacing: 7
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 13; height: 13; radius: 6.5
                            color: "#" + swatch.hex
                            border.color: Qt.rgba(1, 1, 1, 0.3)
                        }
                        Text {
                            visible: row.clickMode
                            anchors.verticalCenter: parent.verticalCenter
                            text: swatch.button
                            color: Theme.text
                            font { pixelSize: 12; weight: Font.DemiBold }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: swatch.hex.toUpperCase()
                            color: Theme.secondaryText
                            font { pixelSize: 11; family: "monospace" }
                        }
                    }
                }
                background: Rectangle {
                    radius: 7
                    color: Qt.rgba(1, 1, 1, picker.visible ? 0.12 : swatch.hovered ? 0.09 : 0.06)
                    border.color: picker.visible ? Theme.accent : Qt.rgba(1, 1, 1, 0.08)
                }

                WheelColorPicker {
                    id: picker
                    settings: row.settings
                    slot: swatch.index
                    title: row.clickMode ? "Wheel · Click mode " + swatch.button : "Wheel"
                    x: (swatch.width - width) / 2
                    y: -height - 8
                }
            }
        }
    }
    Item { Layout.fillWidth: true }
}
