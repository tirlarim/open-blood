import QtQuick
import QtQuick.Layouts

// A centered card for states without device settings.
Rectangle {
    id: panel

    property string icon
    property string title
    property string message
    property bool busy: false
    default property alias content: extra.data
    // Buttons, centered in a row below the content.
    property alias actions: actionRow.data

    anchors.centerIn: parent
    width: Math.min(parent.width - 48, 470)
    implicitHeight: column.implicitHeight + 56
    radius: 12
    color: Theme.panel
    border.color: Theme.border

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
        spacing: 12

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 56; implicitHeight: 56; radius: 14
            color: Theme.chrome
            Icon { anchors.centerIn: parent; name: panel.icon; color: Theme.accent; implicitWidth: 28; implicitHeight: 28 }
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: panel.title
            color: Theme.text
            font { pixelSize: 22; weight: Font.DemiBold }
            Accessible.role: Accessible.Heading
        }
        Text {
            visible: panel.message !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: panel.message
            color: Theme.secondaryText
            font.pixelSize: 13
            lineHeight: 1.15
        }
        ColumnLayout {
            id: extra
            Layout.fillWidth: true
            spacing: 12
        }
        RowLayout {
            id: actionRow
            visible: children.length > 0
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
        }
        Spinner {
            visible: panel.busy
            Layout.alignment: Qt.AlignHCenter
        }
    }
}
