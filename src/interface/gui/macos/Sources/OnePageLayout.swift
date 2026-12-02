import Carbon
import SwiftUI

enum OnePagePalette {
    static let accent = Color(rgb: 0xFF0013)
    static let panel = Color(rgb: 0x1A1A1D)
    static let canvas = Color.black
    static let text = Color.white
    static let secondaryText = text.opacity(0.72)
    static let border = text.opacity(0.14)
    static let overlay = canvas.opacity(0.85)

    static let chromeColor = Color(rgb: 0x101012)

    static var chrome: some View { panel.overlay(overlay) }
}

struct OnePageLayout: View {
    nonisolated static let wideLayoutMinimumWidth: CGFloat = 1100

    @Bindable var settings: DeviceSettings
    let identity: CoreDevice.Identity
    let mode: ProgrammingMode
    let availableFirmware: [RecoveryFirmware]
    let isBusy: Bool
    let onSwitchFirmware: (RecoveryFirmware, Bool) -> Void
    let onInspectPreset: (Int) -> Void
    let onRevert: () -> Void
    let onApply: () -> Void
    let calibration: CalibrationActions

    private struct AssignmentEditor: Identifiable {
        let input: PreviewInput
        let preset: Int?
        var id: PreviewInput { input }
    }

    @State private var pendingFirmware: RecoveryFirmware?
    @State private var installsAnimations = false
    @State private var showsAutoCalibration = false
    @State private var editingInput: AssignmentEditor?
    @State private var editsLighting = false
    @State private var keyboardLayout = KeyboardLayout.current
    private let accent = OnePagePalette.accent
    private let horizontalPadding: CGFloat = 24
    private let columnSpacing: CGFloat = 14
    private let rowSpacing: CGFloat = 12

    var body: some View {
        VStack(spacing: 0) {
            GeometryReader { geometry in
                let settingsPage = page(width: geometry.size.width)
                ViewThatFits(in: .vertical) {
                    settingsPage
                    ScrollView {
                        settingsPage
                    }
                    .defaultScrollAnchor(.top)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .top)
            }

            Divider()
            applyBar
                .padding(.horizontal, horizontalPadding)
                .padding(.vertical, 9)
                .background { OnePagePalette.chrome }
        }
        .background(OnePagePalette.canvas)
        .foregroundStyle(OnePagePalette.text)
        .onReceive(DistributedNotificationCenter.default().publisher(
            for: Notification.Name(kTISNotifySelectedKeyboardInputSourceChanged as String)
        )) { _ in
            keyboardLayout = .current
        }
        .sheet(item: $editingInput) { editor in
            ButtonAssignmentSheet(
                input: editor.input,
                preset: editor.preset,
                original: settings.action(for: editor.input, preset: editor.preset ?? 1),
                layout: keyboardLayout,
                catalog: settings.buttonCatalog
            ) { assignment in
                settings.assign(assignment, to: editor.input, in: editor.preset ?? 1)
            }
        }
        .sheet(isPresented: $editsLighting) {
            if let animation = settings.draft.lightingAnimation {
                LightingEditorSheet(animation: animation, curves: settings.limits.lightingCurves ?? []) { edited in
                    settings.draft.lightingAnimation = edited
                    settings.draft.lightingEffect = Self.animationEffect
                }
            }
        }
        .sheet(isPresented: $showsAutoCalibration) {
            AutoCalibrationSheet(actions: calibration) { level in
                settings.draft.calibrationLevel = level
                settings.draft.usesDefaultCalibration = false
            }
        }
        .sheet(item: $pendingFirmware) { image in
            RecoveryConfirmation(
                model: identity.modelName, image: image, purpose: image == currentFirmware ? .animations : .modeSwitch,
                animations: $installsAnimations
            ) {
                pendingFirmware = nil
                onSwitchFirmware(image, installsAnimations)
            }
        }
    }

    private func page(width: CGFloat) -> some View {
        VStack(spacing: 0) {
            deviceHeader.padding(.vertical, 12)

            if width >= Self.wideLayoutMinimumWidth {
                wideLayout
            } else {
                narrowLayout
            }
        }
        .padding(.horizontal, horizontalPadding)
        .padding(.bottom, 10)
        .fixedSize(horizontal: false, vertical: true)
    }

    private var wideLayout: some View {
        VStack(spacing: rowSpacing) {
            columns(resolution, buttons)
            columns(performance, lighting())
        }
    }

    private var narrowLayout: some View {
        VStack(spacing: rowSpacing) {
            buttons
            resolution
            columns(performance, lighting(compact: true))
        }
    }

    private func columns<Left: View, Right: View>(_ left: Left, _ right: Right) -> some View {
        HStack(alignment: .top, spacing: columnSpacing) {
            left.frame(minWidth: 0, maxWidth: .infinity)
            right.frame(minWidth: 0, maxWidth: .infinity)
        }
        // The tallest panel sets the row height, so a panel that fills its height can match it.
        .fixedSize(horizontal: false, vertical: true)
    }

    private var deviceHeader: some View {
        HStack(spacing: 12) {
            Image(systemName: "computermouse")
                .font(.system(size: 19, weight: .medium))
                .foregroundStyle(accent)
                .frame(width: 40, height: 40)
                .background {
                    RoundedRectangle(cornerRadius: 10)
                        .fill(OnePagePalette.panel)
                }
                .accessibilityHidden(true)

            Text("Bloody \(identity.modelName)")
                .font(.system(size: 22, weight: .semibold))

            Spacer()

            VStack(alignment: .trailing, spacing: 3) {
                if availableFirmware.contains(where: { $0.mode != mode || $0.version != identity.firmwareVersion }) {
                    Menu {
                        ForEach(availableFirmware) { image in
                            if image.mode == mode && image.version == identity.firmwareVersion {
                                Label(image.mode.title, systemImage: "checkmark")
                            } else {
                                Button(image.mode.title) { switchFirmware(to: image, animations: settings.draft.lightingAnimation != nil) }
                                    .disabled(isBusy)
                            }
                        }
                    } label: {
                        Text(mode.title)
                    }
                    .controlSize(.small)
                    .fixedSize()
                    .accessibilityLabel("Programming mode")
                    .accessibilityValue(mode.title)
                } else {
                    Text(mode.title).font(.system(size: 12, weight: .semibold))
                }
                Text("Firmware \(identity.displayVersion)")
                    .font(.caption)
                    .foregroundStyle(OnePagePalette.secondaryText)
            }
        }
    }

    private var resolution: some View {
        DevicePanel("Resolution", icon: "scope") {
            if let resolution = settings.resolution {
                Text("\(resolution.activePreset?.display ?? "—") CPI")
                    .font(.system(size: 26, weight: .semibold))
                    .monospacedDigit()

                HStack(spacing: 5) {
                    ForEach(resolution.presets) { preset in
                        presetButton(preset, resolution: resolution)
                    }
                }

                Rectangle().fill(OnePagePalette.border).frame(height: 1)
                PresetEditor(settings: resolution)
            } else {
                Text("CPI profile unavailable.").foregroundStyle(OnePagePalette.secondaryText)
            }
        }
    }

    private func presetButton(_ preset: CpiPreset, resolution: ResolutionSettings) -> some View {
        let selected = resolution.selected == preset.id
        return Button {
            resolution.selected = preset.id
        } label: {
            VStack(spacing: 3) {
                HStack(spacing: 3) {
                    Text("Preset \(preset.id)")
                    if resolution.savedActive == preset.id {
                        Image(systemName: "circle.fill")
                            .font(.system(size: 5))
                            .foregroundStyle(accent)
                            .accessibilityLabel("Active")
                    }
                }
                .font(.system(size: 10, weight: .medium))
                .foregroundStyle(selected ? OnePagePalette.text : OnePagePalette.secondaryText)

                Text(preset.display)
                    .font(.system(size: 13, weight: .semibold))
                    .monospacedDigit()
                    .lineLimit(1)
                    .minimumScaleFactor(0.60)
            }
            .frame(maxWidth: .infinity, minHeight: 39)
            .modifier(PanelBackground(
                fill: OnePagePalette.overlay,
                stroke: selected ? accent : OnePagePalette.border,
                radius: 6
            ))
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }

    @ViewBuilder
    private var buttons: some View {
        switch mode {
        case .fullKey: fullKeyButtons
        case .leftClick: leftClickButtons
        }
    }

    private var fullKeyButtons: some View {
        DevicePanel("Buttons", icon: "gamecontroller", fillsHeight: true) {
            HStack(spacing: 9) {
                Text("Profile").font(.system(size: 12, weight: .medium))
                Picker("Button profile", selection: Binding(
                    get: { settings.draft.buttonPreset }, set: { onInspectPreset($0) }
                )) {
                    ForEach(1...max(1, settings.enabledButtonPresets), id: \.self) { id in
                        Text("Profile \(id)").tag(id)
                    }
                }
                .labelsHidden()
                .fixedSize()
                Spacer()
            }
            .controlSize(.small)

            Rectangle().fill(OnePagePalette.border).frame(height: 1)

            HStack(alignment: .top, spacing: 14) {
                inputColumn([.left, .right, .middle, .forward, .back])
                inputColumn([.scrollUp, .scrollDown, .one, .n, .three])
            }
        }
    }

    private var leftClickButtons: some View {
        DevicePanel("Buttons", icon: "gamecontroller", fillsHeight: true) {
            HStack(alignment: .top, spacing: 14) {
                inputColumn([.left, .right, .middle, .forward, .back])
                inputColumn([.scrollUp, .scrollDown, .one, .n, .three])
            }

            Spacer(minLength: 0)

            Toggle("Swap left and right buttons", isOn: $settings.draft.swapsButtons)
                .font(.system(size: 12))
                .controlSize(.small)
        }
    }

    // A plain menu whose label is the assignment buttons' bordered look, so both fill the column
    // and the whole label opens the menu. A menu picker or a bordered menu keeps its title's width.
    private func clickActionPicker(_ input: String) -> some View {
        let current = settings.draft.clickActions[input] ?? .unknown
        let choices = ClickAction.editable.contains(current) ? ClickAction.editable : [current] + ClickAction.editable
        return Menu {
            ForEach(choices) { action in
                Toggle(action.title, isOn: Binding {
                    current == action
                } set: { selected in
                    if selected { settings.draft.clickActions[input] = action }
                })
            }
        } label: {
            Button {} label: {
                HStack(spacing: 6) {
                    Text(current.title).font(.system(size: 12)).lineLimit(1)
                    Spacer(minLength: 0)
                    Image(systemName: "chevron.up.chevron.down")
                        .font(.system(size: 9, weight: .medium))
                        .foregroundStyle(OnePagePalette.secondaryText)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .buttonStyle(.bordered)
            .allowsHitTesting(false)
            .contentShape(Rectangle())
        }
        .menuStyle(.button)
        .buttonStyle(.plain)
        .menuIndicator(.hidden)
        .controlSize(.small)
        .accessibilityLabel("Action for \(input)")
        .accessibilityValue(Text(current.title))
    }

    private var buttonAssignmentPreset: Int? {
        mode == .fullKey ? settings.draft.buttonPreset : nil
    }

    private func inputColumn(_ inputs: [PreviewInput]) -> some View {
        VStack(spacing: 2) {
            ForEach(inputs) { input in
                HStack(spacing: 8) {
                    Text(input.rawValue)
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .lineLimit(1)
                        .frame(width: 74, alignment: .leading)
                    Group {
                        switch (mode, input) {
                        case (.leftClick, .one):
                            fixedAssignment("Single click")
                        case (.leftClick, .n):
                            clickActionPicker("N")
                        case (.leftClick, .three):
                            clickActionPicker("3")
                        default:
                            assignmentControl(for: input)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                }
                .font(.system(size: 12))
                .frame(minHeight: 25)
            }
        }
        .frame(maxWidth: .infinity)
    }

    @ViewBuilder
    private func assignmentControl(for input: PreviewInput) -> some View {
        let preset = buttonAssignmentPreset ?? 1
        let label = settings.action(for: input, preset: preset).label(in: keyboardLayout)
        if settings.editableButtons && input.canEdit(in: preset) && input != settings.draft.cycleButton {
            Button {
                editingInput = AssignmentEditor(input: input, preset: buttonAssignmentPreset)
            } label: {
                HStack(spacing: 6) {
                    Text(label).font(.system(size: 12)).lineLimit(1)
                    Spacer(minLength: 0)
                    Image(systemName: "pencil")
                        .font(.system(size: 9, weight: .medium))
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .accessibilityHidden(true)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .buttonStyle(.bordered)
            .controlSize(.small)
            .accessibilityLabel("Edit \(input.rawValue)")
            .accessibilityValue(Text(label))
            .help("\(input.rawValue): \(label)")
        } else {
            fixedAssignment(label)
        }
    }

    private func fixedAssignment(_ label: String) -> some View {
        Text(label)
            .fontWeight(.medium)
            .lineLimit(1)
            .padding(.horizontal, 8)
    }

    private var performance: some View {
        DevicePanel("Performance", icon: "gauge.with.dots.needle.50percent") {
            VStack(spacing: 3) {
                SettingSlider(
                    title: "Polling rate",
                    value: $settings.draft.reportingRate,
                    steps: settings.reportingRates,
                    unit: " Hz",
                    isEnabled: settings.resolution?.writable == true
                )

                Divider()

                SettingSlider(
                    title: "Button delay",
                    value: $settings.draft.keyResponse,
                    steps: Array(settings.limits.buttonDelayMs.values.reversed()),
                    unit: " ms",
                    isEnabled: settings.editableButtons
                )
                .help("Button response delay in milliseconds. Move right for a faster response.")

                Divider()

                // The sensor's default calibration has no level, so the mode comes first
                // and the level appears only in manual mode.
                ViewThatFits(in: .horizontal) {
                    calibration(compact: false)
                    calibration(compact: true)
                }
            }
        }
    }

    private func calibration(compact: Bool) -> some View {
        let writable = settings.resolution?.writable == true
        // Auto Calibrate measures a manual level, so it appears with the level slider.
        let manual = !settings.draft.usesDefaultCalibration
        let autoCalibrate = Button("Auto Calibrate", systemImage: "scope") { showsAutoCalibration = true }
            .font(.system(size: 12))
            .controlSize(.small)
            .disabled(!writable)
        return VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 12) {
                Text("Calibration")
                    .font(.system(size: 12))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .frame(width: SettingSlider.defaultLabelWidth, alignment: .leading)
                Picker("Calibration mode", selection: $settings.draft.usesDefaultCalibration) {
                    Text("Sensor default").tag(true)
                    Text("Manual").tag(false)
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .controlSize(.small)
                .fixedSize()
                .disabled(!writable)
                Spacer(minLength: 8)
                if !compact && manual { autoCalibrate }
            }
            if !manual {
                Text("The sensor uses its built-in calibration. Choose Manual to tune it for this surface.")
                    .font(.system(size: 11))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .fixedSize(horizontal: false, vertical: true)
                    .padding(.leading, SettingSlider.defaultLabelWidth + 12)
            } else {
                SettingSlider(
                    title: "Level",
                    value: $settings.draft.calibrationLevel,
                    steps: settings.limits.calibrationLevel.values,
                    isEnabled: writable
                )
            }
            if compact && manual {
                HStack {
                    Spacer()
                    autoCalibrate
                }
            }
        }
    }

    private func lighting(compact: Bool = false) -> some View {
        let labelWidth = compact ? 70 : SettingSlider.defaultLabelWidth
        return DevicePanel("Lighting", icon: "lightbulb") {
            HStack(spacing: 12) {
                Text("Effect")
                    .font(.system(size: 12))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .frame(width: labelWidth, alignment: .leading)

                Picker("Effect", selection: effectChoice) {
                    if let current = settings.draft.lightingEffect {
                        if !settings.limits.lightingEffects.contains(where: { $0.id == current }) {
                            Text(current).tag(Optional(current))
                        }
                    } else {
                        Text("—").tag(Optional<String>.none)
                    }
                    if settings.draft.lightingAnimation == nil {
                        ForEach(settings.limits.lightingEffects) { effect in
                            Text(effect.label).tag(Optional(effect.id))
                        }
                    } else {
                        // With the animation patch, the Breathing effect plays an animation: a preset or the user's own.
                        ForEach(settings.limits.lightingEffects.filter { $0.id != Self.animationEffect }) { effect in
                            Text(effect.label).tag(Optional(effect.id))
                        }
                        Divider()
                        ForEach(settings.limits.lightingPresets ?? []) { preset in
                            Text(preset.label).tag(Optional(Self.presetTag + preset.id))
                        }
                        Divider()
                        Text("Custom Animation").tag(Optional(Self.customTag))
                    }
                }
                .labelsHidden()
                .controlSize(.small)
                .disabled(!settings.editableButtons)
                Spacer()
            }

            if let animation = shownAnimation {
                HStack(spacing: 12) {
                    Text("Animation")
                        .font(.system(size: 12))
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .frame(width: labelWidth, alignment: .leading)
                    VStack(spacing: 4) {
                        LightingSparkline(animation: animation)
                            .frame(height: 26)
                        LightingColorStrip(animation: animation)
                            .frame(height: 6)
                    }
                    .frame(maxWidth: .infinity)
                    if editableAnimation {
                        Button("Edit…") { editsLighting = true }
                            .controlSize(.small)
                            .disabled(!settings.editableButtons)
                    }
                }
            }

            if settings.draft.wheelColors != nil {
                WheelColorRow(
                    // Reads the draft on every access: the popover keeps this binding while it is open.
                    colors: Binding { settings.draft.wheelColors ?? WheelColor.stock } set: { settings.draft.wheelColors = $0 },
                    mode: mode, labelWidth: labelWidth
                )
                .disabled(isBusy)
            }

            if let current = currentFirmware, let offer = lightingUpdateOffer(current) {
                HStack(spacing: 12) {
                    Text(offer.label)
                        .font(.system(size: 12))
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .frame(width: labelWidth, alignment: .leading)
                    Text(offer.text)
                        .font(.system(size: 11))
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .fixedSize(horizontal: false, vertical: true)
                    Spacer(minLength: 4)
                    Button("Install…") { switchFirmware(to: current, animations: true) }
                        .controlSize(.small)
                        .disabled(isBusy)
                }
            }

            Divider()

            SettingSlider(
                title: "Brightness",
                value: $settings.draft.brightness,
                steps: settings.limits.brightness.values,
                labelWidth: labelWidth,
                valueWidth: compact ? 22 : 64
            )
        }
    }

    private static let animationEffect = "breathing"

    // Offers the lighting firmware patch when the mouse lacks it, or lacks only the wheel colors.
    private func lightingUpdateOffer(_ image: RecoveryFirmware) -> (label: String, text: String)? {
        let update = "need a firmware update, which resets the mouse settings."
        if settings.draft.lightingAnimation == nil, image.supportsAnimations {
            return image.supportsWheelColors
                ? ("Animations", "Presets, the animation editor, and wheel colors \(update)")
                : ("Animations", "Presets and the animation editor \(update)")
        }
        if settings.draft.lightingAnimation != nil, settings.draft.wheelColors == nil, image.supportsWheelColors {
            return ("Wheel", "Wheel colors \(update)")
        }
        return nil
    }

    private var editableAnimation: Bool {
        settings.draft.lightingAnimation != nil && settings.draft.lightingEffect == Self.animationEffect
    }

    // The saved animation, or the curves of a stock effect, which the panel shows without an editor.
    private var shownAnimation: LightingAnimation? {
        if editableAnimation { return settings.draft.lightingAnimation }
        let colors = { (hex: String) in Array(repeating: hex, count: 7) }
        switch settings.draft.lightingEffect {
        // Neon Glare steps through its palette and brightens and dims each color once.
        case "neon-glare": return LightingAnimation(wave: "triangle", speed: 0, palette: settings.neonPalette, channels: [])
        // Without a host color, Constant Light and Breathing use ff ff 00.
        case "constant": return LightingAnimation(wave: LightingAnimation.fade, speed: 0, palette: colors("ffff00"), channels: [])
        case Self.animationEffect: return LightingAnimation(wave: "triangle", speed: 0, palette: colors("ffff00"), channels: [])
        default: return nil
        }
    }

    // A mode switch keeps the animations by default when the mouse has them.
    private func switchFirmware(to image: RecoveryFirmware, animations: Bool) {
        installsAnimations = animations
        pendingFirmware = image
    }

    private var currentFirmware: RecoveryFirmware? {
        availableFirmware.first { $0.mode == mode && $0.version == identity.firmwareVersion }
    }
    private static let presetTag = "preset:"
    private static let customTag = "custom-animation"

    // The Effect menu lists the animation presets and a custom animation in place of Breathing.
    private var effectChoice: Binding<String?> {
        Binding {
            guard settings.draft.lightingEffect == Self.animationEffect, let animation = settings.draft.lightingAnimation else {
                return settings.draft.lightingEffect
            }
            if let preset = settings.limits.lightingPresets?.first(where: { $0.animation.shows(animation) }) {
                return Self.presetTag + preset.id
            }
            return Self.customTag
        } set: { choice in
            guard let choice else { return }
            if choice.hasPrefix(Self.presetTag),
               let preset = settings.limits.lightingPresets?.first(where: { Self.presetTag + $0.id == choice }),
               var animation = settings.draft.lightingAnimation {
                // A preset replaces the half of the animation it uses and keeps the other.
                animation.wave = preset.animation.wave
                animation.speed = preset.animation.speed
                if preset.animation.usesChannels {
                    animation.channels = preset.animation.channels
                } else {
                    animation.palette = preset.animation.palette
                }
                settings.draft.lightingAnimation = animation
                settings.draft.lightingEffect = Self.animationEffect
            } else if choice == Self.customTag {
                settings.draft.lightingEffect = Self.animationEffect
                editsLighting = true
            } else {
                settings.draft.lightingEffect = choice
            }
        }
    }

    private var applyBar: some View {
        ApplyBar(
            hasChanges: settings.hasChanges,
            isBusy: isBusy,
            accent: accent,
            foreground: .white,
            inactiveAppearance: (background: OnePagePalette.panel, foreground: OnePagePalette.secondaryText),
            onRevert: onRevert,
            onApply: onApply
        )
    }
}

private struct SettingSlider: View {
    static let defaultLabelWidth: CGFloat = 94

    let title: String
    @Binding var value: Int?
    let steps: [Int]
    var unit = ""
    var isEnabled = true
    var labelWidth = Self.defaultLabelWidth
    var valueWidth: CGFloat = 64

    var body: some View {
        HStack(alignment: .top, spacing: 12) {
            Text(title)
                .font(.system(size: 12))
                .foregroundStyle(OnePagePalette.secondaryText)
                .frame(width: labelWidth, height: 20, alignment: .leading)
                .accessibilityHidden(true)

            if let first = steps.first, let last = steps.last, steps.count > 1 {
                VStack(spacing: 2) {
                    Slider(value: stepIndex, in: 0...Double(steps.count - 1), step: 1) {
                        Text(title)
                    }
                    .labelsHidden()
                    .controlSize(.small)
                    .disabled(!isEnabled || value == nil)
                    .accessibilityValue(Text(value.map(formatted) ?? "—"))

                    HStack {
                        Text(formatted(first))
                        Spacer(minLength: 4)
                        Text(formatted(last))
                    }
                    .font(.system(size: 10))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .accessibilityHidden(true)
                }
                .frame(maxWidth: .infinity)
            } else {
                Spacer()
            }

            Text(value.map(formatted) ?? "—")
                .font(.system(size: 12, weight: .semibold))
                .monospacedDigit()
                .frame(width: valueWidth, height: 20, alignment: .trailing)
                .accessibilityHidden(true)
        }
    }

    private var stepIndex: Binding<Double> {
        Binding {
            Double(value.flatMap { steps.firstIndex(of: $0) } ?? 0)
        } set: { index in
            let index = Int(index.rounded())
            if steps.indices.contains(index) { value = steps[index] }
        }
    }

    private func formatted(_ value: Int) -> String {
        value.formatted() + unit
    }
}

private struct DevicePanel<Content: View>: View {
    let title: String
    let icon: String
    let fillsHeight: Bool
    let content: Content

    init(_ title: String, icon: String, fillsHeight: Bool = false, @ViewBuilder content: () -> Content) {
        self.title = title
        self.icon = icon
        self.fillsHeight = fillsHeight
        self.content = content()
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 9) {
            Label {
                Text(title)
            } icon: {
                Image(systemName: icon)
                    .foregroundStyle(OnePagePalette.accent)
            }
            .font(.system(size: 14, weight: .semibold))
            .accessibilityAddTraits(.isHeader)
            content
        }
        .frame(maxWidth: .infinity, maxHeight: fillsHeight ? .infinity : nil, alignment: .topLeading)
        .padding(12)
        .modifier(PanelBackground(fill: OnePagePalette.panel, stroke: OnePagePalette.border))
    }
}
