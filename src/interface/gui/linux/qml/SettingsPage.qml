import QtQuick
import QtQuick.Layouts
import OpenBlood

// The connected mouse: header, settings panels, and the apply bar. Two columns from 1000
// points, one below. Left Click Programming replaces the button profile and the 1, N, and 3
// assignments with its click controls.
Item {
    id: page

    required property DeviceController controller
    readonly property DeviceSettings settings: controller.settings
    readonly property bool wide: width >= 1000
    readonly property bool fullKey: controller.mode === "key"
    // Opens a scroll wheel picker for the sample screens, or closes it for -1.
    function openWheelPicker(slot) {
        panelsLoader.item?.openWheelPicker(slot)
    }

    signal editRequested(string input)
    // `animations` keeps or adds the lighting animation patch.
    signal firmwareRequested(int index, bool animations)
    signal lightingEditRequested()
    signal menuRequested(Item anchor)
    signal autoCalibrationRequested()

    Flickable {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: applyBar.top }
        contentHeight: column.implicitHeight + 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        enabled: !page.controller.blocksWindow

        ColumnLayout {
            id: column
            x: 24
            width: page.width - 48
            spacing: 12

            DeviceHeader {
                Layout.fillWidth: true
                Layout.topMargin: 12
                Layout.bottomMargin: 2
                controller: page.controller
                onFirmwareRequested: index => page.firmwareRequested(index, page.settings !== null && page.settings.hasAnimations)
                onMenuRequested: anchor => page.menuRequested(anchor)
            }

            // The panels exist only while there are settings to show.
            Loader {
                id: panelsLoader
                Layout.fillWidth: true
                active: page.settings !== null
                sourceComponent: panels
            }
        }
    }

    ApplyBar {
        id: applyBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        controller: page.controller
    }

    Component {
        id: panels

        GridLayout {
            function openWheelPicker(slot) {
                lightingPanel.openWheelPicker(slot)
            }

            columns: 2
            columnSpacing: 14
            rowSpacing: 12

            ResolutionPanel {
                settings: page.settings
                Layout.row: page.wide ? 0 : 1
                Layout.column: 0
                Layout.columnSpan: page.wide ? 1 : 2
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
            }
            ButtonsPanel {
                visible: page.fullKey
                controller: page.controller
                settings: page.settings
                Layout.row: 0
                Layout.column: page.wide ? 1 : 0
                Layout.columnSpan: page.wide ? 1 : 2
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: page.wide
                onEditRequested: input => page.editRequested(input)
            }
            ClickButtonsPanel {
                visible: !page.fullKey
                settings: page.settings
                Layout.row: 0
                Layout.column: page.wide ? 1 : 0
                Layout.columnSpan: page.wide ? 1 : 2
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: page.wide
                onEditRequested: input => page.editRequested(input)
            }
            PerformancePanel {
                settings: page.settings
                labelWidth: page.wide ? 100 : 76
                onAutoCalibrationRequested: page.autoCalibrationRequested()
                Layout.row: page.wide ? 1 : 2
                Layout.column: 0
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
            }
            LightingPanel {
                id: lightingPanel
                settings: page.settings
                clickMode: !page.fullKey
                currentImage: page.controller.firmwareImages.find(image => image.current) ?? null
                busy: page.controller.busy
                onEditRequested: page.lightingEditRequested()
                onInstallRequested: index => page.firmwareRequested(index, true)
                labelWidth: page.wide ? 100 : 76
                valueWidth: page.wide ? 70 : 24
                Layout.row: page.wide ? 1 : 2
                Layout.column: 1
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
            }
        }
    }
}
