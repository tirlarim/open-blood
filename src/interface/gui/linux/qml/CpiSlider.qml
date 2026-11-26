import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One CPI axis between the limits, in the mouse's step.
RowLayout {
    id: row

    property string label
    property int value
    property int minimum
    property int maximum
    property int step: 50
    signal moved(int value)

    spacing: 8
    Text { text: row.label; color: Theme.text; font.pixelSize: 12; Layout.preferredWidth: 26 }
    Text { text: Theme.number(row.minimum); color: Theme.secondaryText; font.pixelSize: 11 }
    Slider {
        id: slider
        Layout.fillWidth: true
        from: row.minimum; to: row.maximum; stepSize: row.step
        snapMode: Slider.SnapAlways
        // Depends on the range, so the value is applied again once the limits arrive.
        value: (row.minimum, row.maximum, row.value)
        implicitHeight: 22
        Accessible.name: row.label + " CPI"
        onMoved: row.moved(Math.round(value / row.step) * row.step)
        background: Item {
            x: slider.leftPadding
            y: slider.topPadding + slider.availableHeight / 2 - 2
            width: slider.availableWidth; height: 4
            Rectangle { anchors.fill: parent; radius: 2; color: Theme.track }
            Rectangle { width: slider.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: slider.topPadding + slider.availableHeight / 2 - height / 2
            width: 22; height: 22; radius: 11; color: "white"
            border.color: slider.visualFocus ? Theme.accent : "transparent"
            border.width: 2
        }
    }
    Text { text: Theme.number(row.maximum); color: Theme.secondaryText; font.pixelSize: 11 }
}
