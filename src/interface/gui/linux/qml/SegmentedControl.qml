import QtQuick
import QtQuick.Controls.Basic

// Two or more mutually exclusive options in one rounded control.
Rectangle {
    id: control

    property var options: []
    property int current: 0
    signal selected(int index)

    implicitWidth: row.implicitWidth + 6
    implicitHeight: 28
    radius: 8
    color: Theme.inset
    border.color: Theme.border
    opacity: enabled ? 1 : 0.45

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            model: control.options
            delegate: AbstractButton {
                id: segment
                required property int index
                required property string modelData
                readonly property bool active: index === control.current
                width: label.implicitWidth + 24
                height: 22
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                checkable: true
                checked: active
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData
                onClicked: if (!active) control.selected(index)
                contentItem: Text {
                    id: label
                    text: segment.modelData
                    color: segment.active ? "black" : segment.hovered ? Theme.text : Theme.secondaryText
                    font { pixelSize: 12; weight: Font.DemiBold }
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 6
                    color: segment.active ? Theme.accent : segment.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                    border.color: segment.visualFocus ? Theme.text : "transparent"
                }
            }
        }
    }
}
