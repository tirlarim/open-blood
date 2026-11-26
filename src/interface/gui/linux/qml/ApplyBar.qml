import QtQuick
import QtQuick.Layouts
import OpenBlood

// Unsaved-changes status with Revert and Apply.
Rectangle {
    id: bar

    required property DeviceController controller
    readonly property bool hasChanges: controller.settings !== null && controller.settings.hasChanges

    implicitHeight: 52
    color: Theme.chrome

    Rectangle { width: parent.width; height: 1; color: Theme.border }

    RowLayout {
        anchors { fill: parent; leftMargin: 24; rightMargin: 24 }
        spacing: 10
        Spinner { visible: bar.controller.busy }
        Text {
            visible: bar.controller.busy && !bar.hasChanges
            text: bar.controller.calibrating ? "Calibrating…"
                : bar.controller.writing ? "Writing to the mouse…" : "Reading the mouse…"
            color: Theme.secondaryText
            font { pixelSize: 12; weight: Font.Medium }
        }
        Rectangle {
            visible: bar.hasChanges
            implicitWidth: 7; implicitHeight: 7; radius: 3.5
            color: Theme.accent
        }
        Text {
            visible: bar.hasChanges
            text: "Unsaved changes"
            color: Theme.secondaryText
            font { pixelSize: 12; weight: Font.Medium }
        }
        Item { Layout.fillWidth: true }
        TintButton {
            text: "Revert"
            enabled: bar.hasChanges
            implicitHeight: 32
            leftPadding: 14; rightPadding: 14
            onClicked: bar.controller.revert()
        }
        ActionButton {
            text: "Apply changes"
            prominent: true
            enabled: bar.controller.canApply
            onClicked: bar.controller.apply()
        }
    }
}
