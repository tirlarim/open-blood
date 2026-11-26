import QtQuick
import QtQuick.Controls.Basic

// A switch with its label on the left.
Switch {
    id: control
    font.pixelSize: 13
    spacing: 8
    indicator: Rectangle {
        x: control.width - width - control.rightPadding
        y: (control.height - height) / 2
        implicitWidth: 40; implicitHeight: 22; radius: 11
        color: control.checked ? Theme.accent : Theme.track
        opacity: control.enabled ? 1 : 0.45
        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: 2; width: 18; height: 18; radius: 9
            color: "white"
            Behavior on x { NumberAnimation { duration: 120 } }
        }
    }
    contentItem: Text {
        rightPadding: control.indicator.width + control.spacing
        text: control.text
        color: Theme.text
        font: control.font
        verticalAlignment: Text.AlignVCenter
    }
}
