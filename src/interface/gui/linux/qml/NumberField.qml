import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A labelled number with a unit and − / + steps.
RowLayout {
    id: field

    property string title
    property real value
    property string unit
    property int fieldWidth: 52
    property bool steppers: true
    signal edited(real value)
    // −1 or +1. By default a step changes the value by `step`.
    signal stepped(int direction)
    property real step: 1

    spacing: 6
    onStepped: direction => field.edited(field.value + direction * field.step)

    Text {
        Layout.preferredWidth: 40
        text: field.title
        color: Theme.secondaryText
        font.pixelSize: 11
    }
    TextBox {
        implicitWidth: field.fieldWidth
        display: Number(field.value).toLocaleString(Qt.locale("C"), "g", 4)
        Accessible.name: field.title
        onCommitted: text => {
            const number = Number(text.trim().replace(",", "."))
            if (text.trim() !== "" && !isNaN(number))
                field.edited(number)
        }
    }
    Text {
        visible: field.unit !== ""
        Layout.preferredWidth: 40
        text: field.unit
        color: Theme.secondaryText
        font.pixelSize: 11
    }
    Row {
        visible: field.steppers
        spacing: 2
        Repeater {
            model: [-1, 1]
            delegate: AbstractButton {
                id: stepButton
                required property int modelData
                width: 20; height: 20
                hoverEnabled: true
                Accessible.name: (modelData < 0 ? "Decrease " : "Increase ") + field.title
                onClicked: field.stepped(modelData)
                contentItem: Text {
                    text: stepButton.modelData < 0 ? "−" : "+"
                    color: Theme.text
                    font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 5
                    color: stepButton.pressed ? Qt.rgba(1, 1, 1, 0.16) : stepButton.hovered ? Qt.rgba(1, 1, 1, 0.1) : Theme.button
                }
            }
        }
    }
}
