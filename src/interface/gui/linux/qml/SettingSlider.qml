import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A titled slider over fixed steps with its range below and the value at the end.
RowLayout {
    id: row

    property string title
    property var steps: []
    // The current step value, or null when the mouse did not report one.
    property var value
    property string unit: ""
    property int labelWidth: 100
    property int valueWidth: 70
    signal moved(int value)

    function formatted(value) {
        return value === undefined || value === null ? "—" : Theme.number(value) + unit
    }

    spacing: 12
    opacity: enabled ? 1 : 0.5

    Text {
        Layout.preferredWidth: row.labelWidth
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 2
        text: row.title
        color: Theme.secondaryText
        font.pixelSize: 13
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Slider {
            id: slider
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, row.steps.length - 1)
            stepSize: 1
            snapMode: Slider.SnapAlways
            enabled: row.value !== undefined && row.value !== null && row.steps.length > 1
            value: (row.steps.length, Math.max(0, row.steps.indexOf(row.value)))
            implicitHeight: 22
            Accessible.name: row.title
            onMoved: row.moved(row.steps[Math.round(value)])
            background: Item {
                x: slider.leftPadding
                y: slider.topPadding + slider.availableHeight / 2 - 2
                width: slider.availableWidth
                height: 4
                Rectangle { anchors.fill: parent; radius: 2; color: Theme.track }
                Rectangle { width: slider.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
                Repeater {
                    model: row.steps.length <= 20 ? row.steps.length : 0
                    Rectangle {
                        required property int index
                        x: index / Math.max(1, row.steps.length - 1) * (parent.width - 2)
                        y: 9
                        width: 2; height: 2; radius: 1
                        color: Theme.tertiaryText
                    }
                }
            }
            handle: Rectangle {
                x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                y: slider.topPadding + slider.availableHeight / 2 - height / 2
                width: 12; height: 22; radius: 6
                color: "white"
                border.color: slider.visualFocus ? Theme.accent : Qt.rgba(0, 0, 0, 0.25)
                border.width: slider.visualFocus ? 2 : 1
            }
        }
        RowLayout {
            Text { text: row.formatted(row.steps[0]); color: Theme.secondaryText; font.pixelSize: 11 }
            Item { Layout.fillWidth: true }
            Text { text: row.formatted(row.steps[row.steps.length - 1]); color: Theme.secondaryText; font.pixelSize: 11 }
        }
    }
    Text {
        Layout.preferredWidth: row.valueWidth
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 2
        horizontalAlignment: Text.AlignRight
        text: row.formatted(row.value)
        color: Theme.text
        font { pixelSize: 13; weight: Font.DemiBold; features: { "tnum": 1 } }
    }
}
