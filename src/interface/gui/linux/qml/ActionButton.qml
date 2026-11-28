import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A neutral or prominent (red) push button.
Button {
    id: control

    property bool prominent: false
    property string iconName

    implicitHeight: 32
    leftPadding: 14
    rightPadding: 14
    hoverEnabled: true
    font { pixelSize: 13; weight: control.prominent ? Font.DemiBold : Font.Medium }

    contentItem: RowLayout {
        spacing: 7
        Icon {
            visible: control.iconName !== ""
            name: control.iconName
            color: control.prominent && control.enabled ? "white" : control.enabled ? Theme.text : Theme.tertiaryText
            implicitWidth: 15; implicitHeight: 15
        }
        Text {
            Layout.fillWidth: true
            text: control.text
            font: control.font
            color: !control.enabled ? Theme.tertiaryText : control.prominent ? "white" : Theme.text
            horizontalAlignment: Text.AlignHCenter
        }
    }
    background: Rectangle {
        radius: 6
        color: !control.enabled ? Theme.panel
             : control.prominent ? (control.down ? "#d60010" : control.hovered ? "#ff2a3a" : Theme.accent)
             : (control.down ? "#2c2c2f" : control.hovered ? "#46464a" : Theme.button)
        border.color: control.visualFocus ? Theme.text : "transparent"
    }
}
