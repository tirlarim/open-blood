import QtQuick
import QtQuick.Layouts

SheetDialog {
    id: dialog

    property string message

    function show(title, message) {
        dialog.title = title
        dialog.message = message
        open()
    }

    width: 420
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: dialog.message
        color: Theme.secondaryText
        font.pixelSize: 13
    }
    buttons: ActionButton { text: "OK"; prominent: true; onClicked: dialog.close() }
}
