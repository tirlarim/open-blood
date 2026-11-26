import QtQuick
import QtQuick.Controls.Basic

// Opens the app menu.
Button {
    id: control
    implicitWidth: 34
    implicitHeight: 34
    hoverEnabled: true
    Accessible.name: "Main menu"
    contentItem: Item {
        Icon { anchors.centerIn: parent; name: "menu"; color: Theme.text; implicitWidth: 18; implicitHeight: 18 }
    }
    background: Rectangle {
        radius: 8
        color: control.down ? Theme.track : control.hovered ? "#26262a" : Theme.panel
        border.color: control.visualFocus ? Theme.accent : "transparent"
    }
}
