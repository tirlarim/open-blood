import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The window's own dark title bar. The desktop's decorations follow the system color
// scheme and stayed light on a light GNOME, so the window draws its frame itself.
Rectangle {
    id: bar

    required property Window window
    readonly property bool maximized: window.visibility === Window.Maximized || window.visibility === Window.FullScreen

    function toggleMaximized() {
        maximized ? window.showNormal() : window.showMaximized()
    }

    implicitHeight: 38
    color: Theme.chrome

    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: if (active) bar.window.startSystemMove()
    }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onDoubleTapped: bar.toggleMaximized()
    }

    Text {
        anchors.centerIn: parent
        text: bar.window.title
        color: Theme.secondaryText
        font { pixelSize: 13; weight: Font.DemiBold }
    }

    Row {
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 10
        Repeater {
            model: [
                { icon: "windowMinimize", name: "Minimize" },
                { icon: bar.maximized ? "windowRestore" : "windowMaximize", name: bar.maximized ? "Restore" : "Maximize" },
                { icon: "close", name: "Close" }
            ]
            delegate: Button {
                id: control
                required property var modelData
                required property int index
                implicitWidth: 24
                implicitHeight: 24
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                Accessible.name: modelData.name
                onClicked: {
                    if (index === 0) bar.window.showMinimized()
                    else if (index === 1) bar.toggleMaximized()
                    else bar.window.close()
                }
                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        name: control.modelData.icon
                        color: Theme.text
                        implicitWidth: 13; implicitHeight: 13
                        lineWidth: 2
                    }
                }
                background: Rectangle {
                    radius: 12
                    color: control.down ? Qt.rgba(1, 1, 1, 0.22) : control.hovered ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(1, 1, 1, 0.09)
                }
            }
        }
    }

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
}
