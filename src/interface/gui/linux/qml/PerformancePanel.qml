import QtQuick
import QtQuick.Layouts
import OpenBlood

Panel {
    id: panel

    required property DeviceSettings settings
    property int labelWidth: 100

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
        enabled: panel.settings.customButtons
        onMoved: value => panel.settings.keyResponse = value
    }
    Divider {}
    SettingSlider {
        title: "Calibration"
        steps: panel.settings.calibrationLevels
        value: panel.settings.calibrationLevel
        labelWidth: panel.labelWidth
        enabled: panel.settings.resolutionWritable
        onMoved: value => panel.settings.calibrationLevel = value
    }
}
