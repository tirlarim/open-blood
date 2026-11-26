import QtQuick
import QtQuick.Layouts

// The model, firmware image, and file that a recovery or mode switch installs. With
// several images, the firmware row chooses one.
Rectangle {
    id: details

    property string model
    property var images: []
    property int selected: 0
    property bool choosable: false
    readonly property var image: images[selected] ?? ({})

    Layout.fillWidth: true
    implicitHeight: grid.implicitHeight + 24
    radius: 8
    color: Theme.inset
    border.color: Theme.border

    GridLayout {
        id: grid
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        columns: 2
        rowSpacing: 8
        columnSpacing: 12

        Text { text: "Detected model"; color: Theme.secondaryText; font.pixelSize: 13 }
        Text { Layout.alignment: Qt.AlignRight; text: details.model; color: Theme.text; font.pixelSize: 13 }
        Text { text: "Firmware"; color: Theme.secondaryText; font.pixelSize: 13 }
        DropDown {
            visible: details.choosable && details.images.length > 1
            Layout.alignment: Qt.AlignRight
            implicitWidth: 260
            text: details.image.title ?? ""
            choices: details.images.map((image, index) => ({ title: image.title, value: index, current: index === details.selected }))
            onChosen: value => details.selected = value
        }
        Text {
            visible: !(details.choosable && details.images.length > 1)
            Layout.alignment: Qt.AlignRight
            text: details.image.title ?? ""
            color: Theme.text
            font.pixelSize: 13
        }
        Text { text: "Image"; color: Theme.secondaryText; font.pixelSize: 13 }
        Text {
            Layout.alignment: Qt.AlignRight
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideMiddle
            text: details.image.filename ?? ""
            color: Theme.text
            font { pixelSize: 12; family: "monospace" }
        }
    }
}
