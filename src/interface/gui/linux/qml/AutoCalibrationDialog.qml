import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

// Measures a sensor calibration level the way WorkShop does: hold the left button on the
// area and move the mouse in a Z, then release. The level goes into the draft.
SheetDialog {
    id: dialog

    required property DeviceController controller
    // ready, armed (waiting for the press), measuring, finishing, result, failed
    property string phase: "ready"
    property int level: 0
    property string failure
    signal levelChosen(int level)

    function begin() {
        dialog.phase = "ready"
        dialog.failure = ""
        open()
    }

    title: "Automatic calibration"
    width: 440
    closePolicy: Popup.CloseOnEscape
    onClosed: {
        if (dialog.phase === "measuring")
            dialog.controller.cancelCalibration()
    }

    Connections {
        target: dialog.controller
        function onCalibrationMeasured(level) {
            dialog.level = level
            dialog.phase = "result"
        }
        function onCalibrationFailed(message) {
            dialog.failure = message
            dialog.phase = "failed"
        }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: dialog.phase === "failed" ? Theme.accent : Theme.secondaryText
        font.pixelSize: 13
        text: {
            switch (dialog.phase) {
            case "ready": return "Place the mouse on the surface you use. Measuring replaces the calibration level in your unsaved changes."
            case "armed":
            case "measuring": return "Hold the left button on the area below and move the mouse in a Z across the surface. Release before you stop moving."
            case "finishing": return "Reading the result…"
            case "result": return "The sensor measured this level for the surface."
            default: return dialog.failure
            }
        }
    }

    Rectangle {
        visible: dialog.phase === "armed" || dialog.phase === "measuring" || dialog.phase === "finishing"
        Layout.fillWidth: true
        implicitHeight: 90
        radius: 8
        color: Theme.chrome
        border.color: dialog.phase === "measuring" ? Theme.accent : Theme.border
        Accessible.role: Accessible.Button
        Accessible.name: "Hold to measure"
        RowLayout {
            anchors.centerIn: parent
            spacing: 8
            Spinner { visible: dialog.phase !== "armed" }
            Text {
                text: dialog.phase === "armed" ? "Hold the left button here" : dialog.phase === "measuring" ? "Measuring…" : "Finishing…"
                color: Theme.text
                font { pixelSize: 14; weight: Font.DemiBold }
            }
        }
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            enabled: dialog.phase === "armed" || dialog.phase === "measuring"
            onPressed: {
                dialog.phase = "measuring"
                dialog.controller.startCalibration()
            }
            onReleased: {
                if (dialog.phase !== "measuring")
                    return
                dialog.phase = "finishing"
                dialog.controller.finishCalibration()
            }
            onCanceled: {
                if (dialog.phase === "measuring") {
                    dialog.controller.cancelCalibration()
                    dialog.phase = "armed"
                }
            }
        }
    }

    Text {
        visible: dialog.phase === "result"
        text: "Level " + dialog.level
        color: Theme.text
        font { pixelSize: 22; weight: Font.DemiBold }
    }

    buttons: [
        ActionButton {
            text: "Cancel"
            enabled: dialog.phase !== "finishing"
            onClicked: dialog.close()
        },
        ActionButton {
            visible: dialog.phase === "ready" || dialog.phase === "failed" || dialog.phase === "result"
            prominent: true
            text: dialog.phase === "result" ? "Use Level" : dialog.phase === "failed" ? "Try Again" : "Start"
            onClicked: {
                if (dialog.phase === "result") {
                    dialog.levelChosen(dialog.level)
                    dialog.close()
                } else {
                    dialog.failure = ""
                    dialog.phase = "armed"
                }
            }
        }
    ]
}
