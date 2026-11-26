import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Red text on a faint red tint: an editable value or a menu.
Button {
    id: control

    property string trailingIcon

    implicitHeight: 26
    leftPadding: 10
    rightPadding: 8
    font.pixelSize: 13
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    contentItem: RowLayout {
        spacing: 6
        Text {
            Layout.fillWidth: true
            text: control.text
            color: Theme.accent
            font: control.font
            elide: Text.ElideRight
        }
        Icon {
            visible: control.trailingIcon !== ""
            name: control.trailingIcon
            color: Theme.secondaryText
            implicitWidth: 13; implicitHeight: 13
        }
    }
    background: Rectangle {
        radius: 6
        color: control.down ? Qt.rgba(1, 0, 0.07, 0.3) : control.hovered ? Theme.accentHover : Theme.accentTint
        border.color: control.visualFocus ? Theme.accent : "transparent"
    }
    opacity: enabled ? 1 : 0.45
}
