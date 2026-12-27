import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

ApplicationWindow {
    id: window

    property string buildNumber
    property date buildDate
    // Set by --render: the page fills the window without the title bar.
    property bool rendering: false

    // Opens the dialog of a rendered sample screen; see ScreenRenderer.
    function showSample(dialog) {
        const settings = controller.settings
        if (dialog.kind === "assign") {
            assignmentDialog.edit(dialog.input, settings.usesButtonPresets ? settings.buttonPreset : 0, settings.assignment(dialog.input))
            if (dialog.category)
                assignmentDialog.category = dialog.category
        } else if (dialog.kind === "switch-mode") {
            const image = controller.firmwareImages.find(image => !image.current)
            if (image)
                modeDialog.ask(image.index, true)
        } else if (dialog.kind === "lighting") {
            if (settings.hasAnimations)
                lightingDialog.edit(dialog.preset ? settings.presetAnimation(dialog.preset) : settings.lightingAnimation, dialog.color)
        } else if (dialog.kind === "calibrate") {
            calibrationDialog.begin()
        } else if (dialog.kind === "recover") {
            recoveryDialog.ask(recoveryDetails.selected)
        } else if (dialog.kind === "wheel") {
            settingsPage.openWheelPicker(dialog.slot - 1)
        } else if (dialog.kind === "about") {
            aboutDialog.open()
        }
    }

    function closeSamples() {
        for (const dialog of [assignmentDialog, lightingDialog, modeDialog, recoveryDialog, calibrationDialog, messageDialog, aboutDialog, appMenu])
            dialog.close()
        settingsPage.openWheelPicker(-1)
    }

    width: 1100
    height: 700
    minimumWidth: 620
    minimumHeight: 420
    visible: true
    title: "OpenBlood"
    // The window draws its own dark title bar; see TitleBar.
    flags: Qt.Window | Qt.FramelessWindowHint
    color: Theme.canvas
    font.pixelSize: 13

    DeviceController {
        id: controller
        onErrorOccurred: message => messageDialog.show("OpenBlood", message)
        Component.onCompleted: refresh()
    }

    // Closing waits for a running write, then quits.
    onClosing: close => {
        if (!controller.requestQuit()) {
            close.accepted = false
            window.title = "OpenBlood — finishing the write…"
        }
    }

    Shortcut { sequences: ["Ctrl+R", StandardKey.Refresh]; enabled: controller.canRefresh; onActivated: controller.refresh() }
    Shortcut { sequence: "Ctrl+S"; enabled: controller.canApply; onActivated: controller.apply() }
    Shortcut { sequences: [StandardKey.Quit]; onActivated: window.close() }

    TitleBar {
        id: titleBar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        window: window
        visible: !window.rendering
    }

    Item {
        anchors { left: parent.left; right: parent.right; top: window.rendering ? parent.top : titleBar.bottom; bottom: parent.bottom }

        SettingsPage {
            id: settingsPage
            anchors.fill: parent
            visible: controller.screen === "connected"
            controller: controller
            onEditRequested: input => {
                const settings = controller.settings
                assignmentDialog.edit(input, settings.usesButtonPresets ? settings.buttonPreset : 0, settings.assignment(input))
            }
            onFirmwareRequested: (index, animations) => modeDialog.ask(index, animations)
            onLightingEditRequested: lightingDialog.edit(controller.settings.lightingAnimation, 0)
            onMenuRequested: anchor => appMenu.toggle(anchor, anchor.width - appMenu.width, anchor.height + 6)
            onAutoCalibrationRequested: calibrationDialog.begin()
        }

        StatusPanel {
            visible: controller.screen === "loading"
            icon: "mouse"
            title: "Reading mouse settings…"
            busy: true
        }
        StatusPanel {
            visible: controller.screen === "disconnected"
            icon: "plug"
            title: "No mouse connected"
            message: "Connect a supported Bloody mouse. OpenBlood finds it automatically."
        }
        StatusPanel {
            visible: controller.screen === "multipleDevices"
            icon: "mouse"
            title: "Multiple mice detected"
            message: "Connect one supported mouse at a time."
        }
        StatusPanel {
            visible: controller.screen === "detected"
            icon: "lock"
            title: "Allow access to the mouse"
            message: "Linux lets only root open the mouse until the OpenBlood udev rule is installed."
            actions: [
                ActionButton {
                    text: AccessRule.installing ? "Installing…" : "Install Access Rule"
                    iconName: "lock"
                    prominent: true
                    enabled: !AccessRule.installing
                    onClicked: AccessRule.install()
                },
                ActionButton { text: "Try Again"; iconName: "refresh"; enabled: controller.canRefresh; onClicked: controller.refresh() }
            ]
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: "Asks for your password to add /etc/udev/rules.d/70-open-blood.rules, then reconnects the mouse."
                color: Theme.tertiaryText
                font.pixelSize: 12
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: controller.detail
                color: Theme.tertiaryText
                font.pixelSize: 12
            }
        }
        Connections {
            target: AccessRule
            function onFinished(message) {
                if (message !== "")
                    messageDialog.show("Access rule not installed", message)
                else
                    controller.refresh()
            }
        }
        StatusPanel {
            visible: controller.screen === "serviceUnavailable"
            icon: "warning"
            title: "OpenBlood service unavailable"
            message: controller.detail
            actions: ActionButton { text: "Try Again"; iconName: "refresh"; enabled: controller.canRefresh; onClicked: controller.refresh() }
        }
        StatusPanel {
            visible: controller.screen === "error"
            icon: "warning"
            title: "Unable to read mouse settings"
            message: controller.detail
            actions: ActionButton { text: "Try Again"; iconName: "refresh"; enabled: controller.canRefresh; onClicked: controller.refresh() }
        }
        StatusPanel {
            visible: controller.screen === "recovery"
            icon: "chip"
            title: "Mouse in bootloader mode"
            message: "The mouse is waiting for firmware. Restore a verified factory image to use it again."
            busy: controller.busy
            FirmwareDetails {
                id: recoveryDetails
                model: "Bloody " + controller.modelName
                images: controller.firmwareImages
                choosable: !controller.busy
            }
            actions: ActionButton {
                text: "Restore Firmware"
                iconName: "refresh"
                prominent: true
                enabled: !controller.busy
                onClicked: recoveryDialog.ask(recoveryDetails.selected)
            }
        }
        StatusPanel {
            visible: controller.screen === "unknownBootloader"
            icon: "chip"
            title: "Mouse model not identified"
            message: controller.detail
        }
    }

    ChoiceMenu {
        id: appMenu
        width: 230
        choices: [
            { title: "Refresh", value: "refresh", shortcut: "Ctrl+R", enabled: controller.canRefresh },
            { title: "Apply Changes", value: "apply", shortcut: "Ctrl+S", enabled: controller.canApply },
            {},
            { title: "About OpenBlood", value: "about" },
            { title: "Quit", value: "quit", shortcut: "Ctrl+Q" }
        ]
        onChosen: value => {
            if (value === "refresh") controller.refresh()
            else if (value === "apply") controller.apply()
            else if (value === "about") aboutDialog.open()
            else if (value === "quit") window.close()
        }
    }
    AssignmentDialog {
        id: assignmentDialog
        onAssigned: (input, assignment) => controller.settings.assign(input, assignment)
    }
    FirmwareDialog {
        id: modeDialog
        model: "Bloody " + controller.modelName
        images: controller.firmwareImages
        onConfirmed: (index, animations) => controller.installFirmware(index, animations)
    }
    LightingEditorDialog {
        id: lightingDialog
        curves: controller.settings ? controller.settings.lightingCurves : []
        onSaved: animation => controller.settings.setLightingAnimation(animation)
    }
    FirmwareDialog {
        id: recoveryDialog
        recovery: true
        model: "Bloody " + controller.modelName
        images: controller.firmwareImages
        onConfirmed: index => controller.installFirmware(index)
    }
    AutoCalibrationDialog {
        id: calibrationDialog
        controller: controller
        onLevelChosen: level => controller.settings.calibrationLevel = level
    }
    MessageDialog { id: messageDialog }
    AboutDialog { id: aboutDialog; buildNumber: window.buildNumber; buildDate: window.buildDate }

    ResizeEdges { window: window; z: 10 }
}
