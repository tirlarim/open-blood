import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenBlood

// Chooses a button action: categories on the left, the category's choices on the right.
// Assignments are the maps that Catalog and DeviceSettings exchange.
SheetDialog {
    id: dialog

    property string input
    property int preset: 1
    property var original: ({})
    property var pending: ({})
    property string category: "keyboard"
    property bool recording: false
    property string feedback
    property int heldModifier: 0
    signal assigned(string input, var assignment)

    function edit(input, preset, original) {
        dialog.input = input
        dialog.preset = preset
        dialog.original = original
        dialog.pending = original
        dialog.category = original.category ?? "keyboard"
        stopRecording()
        open()
    }

    function choose(category) {
        if (category === dialog.category)
            return
        stopRecording()
        dialog.category = category
        if (category === "none")
            dialog.pending = Catalog.noAction()
        else
            dialog.pending = dialog.original.category === category ? dialog.original : ({})
    }

    function startRecording() {
        dialog.recording = true
        dialog.feedback = ""
        dialog.heldModifier = 0
        recorder.forceActiveFocus()
    }

    function stopRecording() {
        dialog.recording = false
        dialog.feedback = ""
        dialog.heldModifier = 0
    }

    function record(usage, modifiers) {
        dialog.pending = Catalog.keyboardAssignment(usage, modifiers ?? [])
        stopRecording()
    }

    // The toggles change the modifiers of the recorded key. A modifier key is assigned alone.
    readonly property bool modifiersEditable: !recording && pending.kind === "keyboard" && !Catalog.isModifier(pending.usage)

    function toggleModifier(name, enabled) {
        const modifiers = (dialog.pending.modifiers ?? []).filter(modifier => modifier !== name)
        if (enabled)
            modifiers.push(name)
        dialog.pending = Catalog.keyboardAssignment(dialog.pending.usage, modifiers)
    }

    readonly property var defaultAssignment: Catalog.defaultAssignment(input)

    title: "Assign " + Catalog.inputTitle(input)
    // Left Click Programming has no button profiles and passes 0.
    trailing: preset > 0 ? "Profile " + preset : ""
    width: 580
    closePolicy: recording ? Popup.NoAutoClose : Popup.CloseOnEscape
    onClosed: stopRecording()

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 262
        radius: 10
        color: Theme.chrome
        border.color: Theme.border

        RowLayout {
            anchors.fill: parent
            spacing: 0

            ColumnLayout {
                Layout.preferredWidth: 190
                Layout.fillWidth: false
                Layout.fillHeight: true
                Layout.margins: 8
                spacing: 2
                Repeater {
                    model: Catalog.categories(dialog.input)
                    delegate: Rectangle {
                        id: categoryRow
                        required property var modelData
                        readonly property bool current: modelData.id === dialog.category
                        Layout.fillWidth: true
                        implicitHeight: 31
                        radius: 6
                        color: current ? Qt.rgba(1, 0, 0.07, 0.13) : categoryHover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData.title
                        Accessible.selected: current
                        RowLayout {
                            anchors { fill: parent; leftMargin: 9; rightMargin: 9 }
                            spacing: 9
                            Icon {
                                name: categoryRow.modelData.icon
                                color: categoryRow.current ? Theme.accent : Theme.secondaryText
                                implicitWidth: 16; implicitHeight: 16
                            }
                            Text {
                                Layout.fillWidth: true
                                text: categoryRow.modelData.title
                                color: Theme.text
                                font { pixelSize: 13; weight: categoryRow.current ? Font.DemiBold : Font.Medium }
                            }
                        }
                        HoverHandler { id: categoryHover }
                        TapHandler { onTapped: dialog.choose(categoryRow.modelData.id) }
                    }
                }
                Item { Layout.fillHeight: true }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: Theme.border }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // Keyboard: records a key with the modifiers held.
                ColumnLayout {
                    visible: dialog.category === "keyboard"
                    anchors { fill: parent; margins: 15 }
                    spacing: 10
                    Text { text: "Keyboard"; color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
                    Rectangle {
                        id: recorder
                        Layout.fillWidth: true
                        implicitHeight: 44
                        radius: 8
                        color: Theme.panel
                        border.color: dialog.recording ? Theme.accent : Theme.border
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: dialog.recording ? "Press a key or shortcut" : "Record a key or shortcut"
                        Accessible.description: dialog.pending.kind === "keyboard" ? Catalog.label(dialog.pending) : ""

                        RowLayout {
                            anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                            spacing: 10
                            Icon { name: "keyboard"; color: Theme.accent; implicitWidth: 18; implicitHeight: 18 }
                            Text {
                                Layout.fillWidth: true
                                text: dialog.recording ? "Press a key or shortcut…"
                                    : dialog.pending.kind === "keyboard" ? Catalog.label(dialog.pending) : "Record a key or shortcut"
                                color: Theme.text
                                elide: Text.ElideRight
                                font { pixelSize: 16; weight: Font.DemiBold }
                            }
                            Text {
                                text: dialog.recording ? "Stop" : dialog.pending.kind === "keyboard" ? "Record again" : ""
                                color: Theme.secondaryText
                                font.pixelSize: 11
                            }
                        }
                        TapHandler { onTapped: dialog.recording ? dialog.stopRecording() : dialog.startRecording() }
                        Keys.onSpacePressed: event => {
                            if (!dialog.recording) {
                                dialog.startRecording()
                                event.accepted = true
                            } else {
                                event.accepted = false
                            }
                        }
                        Keys.onPressed: event => {
                            if (!dialog.recording)
                                return
                            event.accepted = true
                            if (event.isAutoRepeat)
                                return
                            const usage = Catalog.usageForScanCode(event.nativeScanCode)
                            if (Catalog.isModifier(usage)) {
                                // A modifier alone is recorded when it is released without a key.
                                dialog.heldModifier = dialog.heldModifier === 0 ? usage : -1
                                return
                            }
                            dialog.heldModifier = -1
                            if (usage === 0) {
                                dialog.feedback = "The mouse cannot send this key. Try another key or choose Special keys."
                                return
                            }
                            dialog.record(usage, Catalog.eventModifiers(event.modifiers))
                        }
                        Keys.onReleased: event => {
                            if (!dialog.recording)
                                return
                            event.accepted = true
                            if (event.isAutoRepeat)
                                return
                            const usage = Catalog.usageForScanCode(event.nativeScanCode)
                            if (Catalog.isModifier(usage) && usage === dialog.heldModifier)
                                dialog.record(usage)
                            else if (event.modifiers === Qt.NoModifier)
                                dialog.heldModifier = 0
                        }
                        onActiveFocusChanged: if (!activeFocus) dialog.stopRecording()
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: dialog.feedback !== "" ? dialog.feedback
                            : "Record a key with its modifiers, or adjust them below."
                        color: dialog.feedback !== "" ? Theme.accent : Theme.secondaryText
                        font.pixelSize: 12
                    }
                    ColumnLayout {
                        spacing: 5
                        Text { text: "Modifiers"; color: Theme.secondaryText; font.pixelSize: 12 }
                        Row {
                            spacing: 5
                            Repeater {
                                model: Catalog.modifierChoices()
                                delegate: AbstractButton {
                                    id: modifierToggle
                                    required property var modelData
                                    // Not checkable: a click would replace this binding with its own state.
                                    readonly property bool on: dialog.pending.kind === "keyboard"
                                                               && (dialog.pending.modifiers ?? []).includes(modelData.name)
                                    width: modifierLabel.implicitWidth + 22
                                    height: 26
                                    enabled: dialog.modifiersEditable
                                    opacity: enabled ? 1 : 0.45
                                    hoverEnabled: true
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.role: Accessible.CheckBox
                                    Accessible.name: modelData.title
                                    Accessible.checkable: true
                                    Accessible.checked: on
                                    onClicked: dialog.toggleModifier(modelData.name, !on)
                                    contentItem: Text {
                                        id: modifierLabel
                                        text: modifierToggle.modelData.title
                                        color: modifierToggle.on ? Theme.accent : Theme.text
                                        font { pixelSize: 12; weight: Font.DemiBold }
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    background: Rectangle {
                                        radius: 6
                                        color: modifierToggle.on ? Theme.accentTint
                                             : modifierToggle.hovered ? "#46464a" : Theme.button
                                        border.color: modifierToggle.on || modifierToggle.visualFocus ? Theme.accent : "transparent"
                                    }
                                }
                            }
                        }
                    }
                    DropDown {
                        text: "Special keys"
                        trailingIcon: "chevronDown"
                        implicitWidth: 130
                        enabled: !dialog.recording
                        choices: Catalog.specialKeys().map(key => ({ title: key.title, value: key.usage }))
                        // A special key keeps the chosen modifiers unless it is a modifier itself.
                        onChosen: value => dialog.pending = Catalog.keyboardAssignment(value,
                            dialog.pending.kind === "keyboard" && !Catalog.isModifier(value) ? dialog.pending.modifiers ?? [] : [])
                    }
                    Item { Layout.fillHeight: true }
                }

                // No action
                ColumnLayout {
                    visible: dialog.category === "none"
                    anchors { fill: parent; margins: 15 }
                    spacing: 6
                    Text { text: "No action"; color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
                    Text { text: "This input will do nothing."; color: Theme.secondaryText; font.pixelSize: 13 }
                    Item { Layout.fillHeight: true }
                }

                // Command lists
                ListView {
                    visible: dialog.category !== "keyboard" && dialog.category !== "none"
                    anchors { fill: parent; margins: 8 }
                    clip: true
                    spacing: 2
                    boundsBehavior: Flickable.StopAtBounds
                    model: visible ? Catalog.commands(dialog.input, dialog.category, dialog.preset > 0) : []
                    delegate: Rectangle {
                        id: commandRow
                        required property var modelData
                        readonly property bool selected: Catalog.same(dialog.pending, modelData.assignment)
                        width: ListView.view.width
                        height: 30
                        radius: 6
                        color: selected ? Qt.rgba(1, 1, 1, 0.08) : commandHover.hovered ? Qt.rgba(1, 1, 1, 0.04) : "transparent"
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData.label
                        Accessible.checked: selected
                        RowLayout {
                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                            spacing: 10
                            Icon {
                                name: commandRow.modelData.icon
                                color: commandRow.selected ? Theme.accent : Theme.secondaryText
                                implicitWidth: 16; implicitHeight: 16
                            }
                            Text { Layout.fillWidth: true; text: commandRow.modelData.label; color: Theme.text; font.pixelSize: 13 }
                            Icon { visible: commandRow.selected; name: "check"; color: Theme.accent; implicitWidth: 15; implicitHeight: 15 }
                        }
                        HoverHandler { id: commandHover }
                        TapHandler { onTapped: dialog.pending = commandRow.modelData.assignment }
                    }
                }
            }
        }
    }

    leadingButtons: ActionButton {
        text: "Restore Default"
        enabled: !Catalog.same(dialog.pending, dialog.defaultAssignment)
        onClicked: {
            dialog.stopRecording()
            dialog.category = dialog.defaultAssignment.category
            dialog.pending = dialog.defaultAssignment
        }
    }
    buttons: [
        ActionButton { text: "Cancel"; onClicked: dialog.close() },
        ActionButton {
            text: "Assign"
            prominent: true
            enabled: dialog.pending.kind !== undefined && !Catalog.same(dialog.pending, dialog.original)
                     && Catalog.writable(dialog.pending)
            onClicked: {
                dialog.assigned(dialog.input, dialog.pending)
                dialog.close()
            }
        }
    ]
}
