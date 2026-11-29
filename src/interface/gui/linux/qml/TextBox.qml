import QtQuick
import QtQuick.Controls.Basic

// A small dark text field. It shows `display` while it is not being edited and reports
// the typed text when editing ends.
TextField {
    id: box

    property string display
    signal committed(string text)

    implicitWidth: 52
    implicitHeight: 22
    leftPadding: 6
    rightPadding: 6
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    color: Theme.text
    selectionColor: Theme.accent
    selectedTextColor: "white"
    font.pixelSize: 12
    selectByMouse: true
    text: display
    background: Rectangle {
        radius: 5
        color: Theme.inset
        border.color: box.activeFocus ? Theme.accent : Theme.border
    }
    onDisplayChanged: if (!activeFocus) text = display
    onEditingFinished: {
        committed(text)
        text = display
    }
}
