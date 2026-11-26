import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A dark popup menu of choices. Each choice is {title, value, current, enabled, shortcut};
// a choice without a title is a separator.
Menu {
    id: menu

    property var choices: []
    signal chosen(var value)

    padding: 5
    // The control that opens the menu also closes it, so a press on it must not close
    // the menu before its click reopens it.
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    // Opens the menu below `anchor`, or closes it when it is already open.
    function toggle(anchor, x, y) {
        if (visible) {
            close()
        } else {
            parent = anchor
            popup(x, y)
        }
    }
    implicitWidth: Math.max(200, contentItem.implicitWidth + 10)
    background: Rectangle {
        radius: 10
        color: Theme.popup
        border.color: Theme.border
    }

    Instantiator {
        model: menu.choices
        delegate: MenuItem {
            id: item
            required property var modelData
            readonly property bool separator: modelData.title === undefined
            text: modelData.title ?? ""
            enabled: !separator && modelData.enabled !== false
            height: separator ? 9 : 30
            hoverEnabled: true
            onTriggered: menu.chosen(modelData.value)
            contentItem: RowLayout {
                visible: !item.separator
                spacing: 8
                Item {
                    implicitWidth: 14; implicitHeight: 14
                    Icon { anchors.fill: parent; visible: item.modelData.current === true; name: "check"; color: Theme.accent }
                }
                Text {
                    Layout.fillWidth: true
                    text: item.text
                    color: item.enabled ? Theme.text : Theme.tertiaryText
                    font.pixelSize: 13
                }
                Text { text: item.modelData.shortcut ?? ""; color: Theme.tertiaryText; font.pixelSize: 12 }
            }
            background: Rectangle {
                radius: 6
                color: item.separator ? "transparent" : item.highlighted ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                Rectangle {
                    visible: item.separator
                    anchors.centerIn: parent
                    width: parent.width - 12; height: 1
                    color: Theme.border
                }
            }
        }
        onObjectAdded: (index, object) => menu.insertItem(index, object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }
}
