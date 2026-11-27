import QtQuick
import QtQuick.Layouts
import OpenBlood

Panel {
    id: panel

    required property DeviceSettings settings
    property int labelWidth: 100
    // Wide enough for the mode and Auto Calibrate on one row.
    readonly property bool roomy: width >= 470
    signal autoCalibrationRequested()

    title: "Performance"
    icon: "gauge"

    SettingSlider {
        title: "Polling rate"
        steps: panel.settings.reportingRates
        value: panel.settings.reportingRate
        unit: " Hz"
        labelWidth: panel.labelWidth
        enabled: panel.settings.resolutionWritable
        onMoved: value => panel.settings.reportingRate = value
    }
    Divider {}
    SettingSlider {
        title: "Button delay"
        steps: panel.settings.buttonDelays
        value: panel.settings.keyResponse
        unit: " ms"
        labelWidth: panel.labelWidth
        enabled: panel.settings.editableButtons
        onMoved: value => panel.settings.keyResponse = value
    }
    Divider {}
    // The sensor's default calibration has no level, so the mode comes first and the
    // level appears only in manual mode.
    RowLayout {
        spacing: 12
        Text { Layout.preferredWidth: panel.labelWidth; text: "Calibration"; color: Theme.secondaryText; font.pixelSize: 13 }
        SegmentedControl {
            enabled: panel.settings.resolutionWritable
            options: ["Sensor default", "Manual"]
            current: panel.settings.calibrationDefault ? 0 : 1
            Accessible.name: "Calibration mode"
            onSelected: index => panel.settings.calibrationDefault = index === 0
        }
        Item { Layout.fillWidth: true }
        // Auto Calibrate measures a manual level, so it appears with the level slider.
        TintButton {
            visible: panel.roomy && !panel.settings.calibrationDefault
            text: "Auto Calibrate"
            leadingIcon: "crosshair"
            enabled: panel.settings.resolutionWritable
            onClicked: panel.autoCalibrationRequested()
        }
    }
    SettingSlider {
        visible: !panel.settings.calibrationDefault
        title: "Level"
        steps: panel.settings.calibrationLevels
        value: panel.settings.calibrationLevel
        labelWidth: panel.labelWidth
        enabled: panel.settings.resolutionWritable
        onMoved: value => panel.settings.calibrationLevel = value
    }
    Text {
        visible: panel.settings.calibrationDefault
        Layout.fillWidth: true
        Layout.leftMargin: panel.labelWidth + 12
        wrapMode: Text.Wrap
        color: Theme.secondaryText
        font.pixelSize: 12
        text: "The sensor uses its built-in calibration. Choose Manual to tune it for this surface."
    }
    TintButton {
        visible: !panel.roomy && !panel.settings.calibrationDefault
        Layout.alignment: Qt.AlignRight
        text: "Auto Calibrate"
        leadingIcon: "crosshair"
        enabled: panel.settings.resolutionWritable
        onClicked: panel.autoCalibrationRequested()
    }
}
