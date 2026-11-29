import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A labelled number with a unit and − / + steps.
RowLayout {
    id: field

    property string title
    // Says the channel, since every card has the same fields.
    property string accessibleName: title
    property real value
    property string unit
    property int fieldWidth: 52
    property bool steppers: true
    signal edited(real value)
    // −1 or +1, after the value has changed by `step`, unless `stepsValue` is false.
    signal stepped(int direction)
    property real step: 1
    // Off for a field whose `stepped` handler makes its own change.
    property bool stepsValue: true

    spacing: 6

    Text {
        Layout.preferredWidth: 40
        text: field.title
        color: Theme.secondaryText
        font.pixelSize: 11
    }
    TextBox {
        implicitWidth: field.fieldWidth
        display: Number(field.value).toLocaleString(Qt.locale("C"), "g", 4)
        Accessible.name: field.accessibleName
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
                Accessible.name: (modelData < 0 ? "Decrease " : "Increase ") + field.accessibleName
                onClicked: {
                    if (field.stepsValue)
                        field.edited(field.value + stepButton.modelData * field.step)
                    field.stepped(stepButton.modelData)
                }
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
