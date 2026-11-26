import QtQuick
import QtQuick.Layouts

// A titled settings panel.
Rectangle {
    id: panel

    property string title
    property string icon
    default property alias content: body.data

    implicitHeight: column.implicitHeight + 24
    radius: 12
    color: Theme.panel
    border.color: Theme.border

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 9

        RowLayout {
            spacing: 8
            Icon { name: panel.icon; color: Theme.accent; implicitWidth: 18; implicitHeight: 18 }
            Text {
                text: panel.title
                color: Theme.text
                font { pixelSize: 15; weight: Font.DemiBold }
                Accessible.role: Accessible.Heading
            }
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 9
        }
    }
}
