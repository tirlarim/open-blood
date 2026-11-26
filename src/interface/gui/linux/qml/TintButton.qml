import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Red text on a faint red tint: an editable value or a menu.
Button {
    id: control

    property string leadingIcon
    property string trailingIcon

    implicitHeight: 26
    leftPadding: 10
    rightPadding: 8
    // The Basic style's vertical padding leaves less height than one line of text in
    // compact buttons, which pushed the text down.
    topPadding: 0
    bottomPadding: 0
    font.pixelSize: 13
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    contentItem: RowLayout {
        spacing: 6
        Icon {
            visible: control.leadingIcon !== ""
            name: control.leadingIcon
            color: Theme.accent
            implicitWidth: 14; implicitHeight: 14
        }
        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            verticalAlignment: Text.AlignVCenter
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
