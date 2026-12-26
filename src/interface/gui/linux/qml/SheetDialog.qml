import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Templates as T

// A modal sheet over the dimmed window: title, content, and right-aligned buttons.
Popup {
    id: dialog

    property string title
    property string trailing
    default property alias content: body.data
    property alias buttons: buttonRow.data
    property alias leadingButtons: leadingRow.data

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: 460
    modal: true
    focus: true
    padding: 22
    closePolicy: Popup.CloseOnEscape

    T.Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    background: Rectangle {
        radius: 14
        color: Theme.panel
        border.color: Qt.rgba(1, 1, 1, 0.16)
    }

    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            Text {
                Layout.fillWidth: true
                text: dialog.title
                color: Theme.text
                wrapMode: Text.Wrap
                font { pixelSize: 20; weight: Font.DemiBold }
                Accessible.role: Accessible.Heading
            }
            Text { text: dialog.trailing; color: Theme.secondaryText; font.pixelSize: 12 }
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 12
        }
        RowLayout {
            spacing: 8
            RowLayout { id: leadingRow; spacing: 8 }
            Item { Layout.fillWidth: true }
            RowLayout { id: buttonRow; spacing: 8 }
        }
    }
}
