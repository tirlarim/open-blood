import QtQuick
import QtQuick.Controls.Basic

CheckBox {
    id: control
    font.pixelSize: 13
    spacing: 8
    padding: 0
    indicator: Rectangle {
        x: control.leftPadding
        y: (control.height - height) / 2
        implicitWidth: 18; implicitHeight: 18; radius: 5
        color: control.checked ? Theme.accent : Theme.inset
        border.color: control.checked ? Theme.accent : Qt.rgba(1, 1, 1, 0.3)
        opacity: control.enabled ? 1 : 0.45
        Icon { anchors.centerIn: parent; visible: control.checked; name: "check"; color: "white"; implicitWidth: 13; implicitHeight: 13; lineWidth: 2.4 }
    }
    contentItem: Text {
        leftPadding: control.indicator.width + control.spacing
        text: control.text
        color: control.enabled ? Theme.text : Theme.tertiaryText
        font: control.font
        verticalAlignment: Text.AlignVCenter
    }
}
