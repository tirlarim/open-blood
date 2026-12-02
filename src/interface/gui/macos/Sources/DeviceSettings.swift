import Foundation
import Observation

struct CpiPreset: Decodable, Identifiable, Equatable {
    struct Axes: Decodable, Equatable {
        var x: Double
        var y: Double
    }

    let number: Int
    let enabled: Bool?
    var axes: Axes?

    var id: Int { number }
    var display: String {
        guard let axes else { return "—" }
        return axes.x == axes.y ? Int(axes.x).formatted() : "\(Int(axes.x).formatted()) × \(Int(axes.y).formatted())"
    }
}

@MainActor
@Observable
final class ResolutionSettings {
    private struct Draft {
        let presets: [CpiPreset]
        let active: Int?
        let startup: Int
        let unlinkedPresets: Set<Int>
    }

    let limits: CoreLimits.Range
    let writable: Bool
    private(set) var savedActive: Int?
    private var savedStartup: Int
    private var savedPresets: [CpiPreset]
    private var submitted: Draft?
    var presets: [CpiPreset]
    var active: Int?
    var startup: Int
    var selected: Int
    var unlinkedPresets: Set<Int> = []

    init?(_ status: CoreCpi, limits: CoreLimits.Range) {
        guard let table = status.selectedTable, let first = table.presets.first else { return nil }
        self.limits = limits
        // The engine creates the custom record from the factory one on the first edit.
        self.writable = status.source != .unknown
        savedActive = status.activePreset
        savedStartup = table.startupPreset
        savedPresets = table.presets
        presets = table.presets
        active = status.activePreset
        startup = table.startupPreset
        selected = table.presets.first { $0.number == status.activePreset }?.number ?? first.number
    }

    var activePreset: CpiPreset? { savedPresets.first { $0.number == savedActive } }

    var selectedPreset: CpiPreset? { presets.first { $0.number == selected } }

    func updateAxes(_ axes: CpiPreset.Axes) {
        if let index = presets.firstIndex(where: { $0.number == selected }) {
            presets[index].axes = axes
        }
    }

    func makeActive() {
        active = selected
        if writable { startup = selected }
    }

    func revert() {
        if let submitted {
            presets = submitted.presets
            active = submitted.active
            startup = submitted.startup
            unlinkedPresets = submitted.unlinkedPresets
        } else {
            presets = savedPresets
            active = savedActive
            startup = savedStartup
            unlinkedPresets.removeAll()
        }
    }

    private var draft: Draft {
        Draft(presets: presets, active: active, startup: startup, unlinkedPresets: unlinkedPresets)
    }

    var hasNewEdits: Bool {
        guard let submitted else { return false }
        return presets != submitted.presets || active != submitted.active || startup != submitted.startup
    }

    func beginApply() { submitted = draft }

    func finishApply(readback: ResolutionSettings?) {
        defer { submitted = nil }
        guard let submitted, let readback else { return }

        let submittedAxes = Dictionary(uniqueKeysWithValues: submitted.presets.map { ($0.number, $0.axes) })
        let edited = Dictionary(uniqueKeysWithValues: presets.compactMap { preset in
            preset.axes != submittedAxes[preset.number, default: nil] ? (preset.number, preset) : nil
        })
        savedPresets = readback.savedPresets
        presets = savedPresets.map { saved in
            var preset = saved
            if let edited = edited[saved.number] { preset.axes = edited.axes }
            return preset
        }
        savedActive = readback.savedActive
        savedStartup = readback.savedStartup
        if active == submitted.active { active = savedActive }
        if startup == submitted.startup { startup = savedStartup }
        if selectedPreset == nil { selected = readback.selected }
    }

    var edits: [CoreCommand] {
        var requests = [CoreCommand]()
        for (preset, previous) in zip(presets, savedPresets) where preset.axes != previous.axes {
            if let axes = preset.axes {
                requests.append(.init("cpi.set", ["preset": preset.number, "x": Int(axes.x), "y": Int(axes.y)]))
            }
        }
        if startup != savedStartup {
            requests.append(.init("cpi.setStartup", ["preset": startup]))
        }
        if active != savedActive, let active {
            requests.append(.init("cpi.select", ["preset": active]))
        }
        return requests
    }
}

enum ClickAction: String, CaseIterable, Decodable, Identifiable {
    case double = "double-hit"
    case triple = "triple-hit"
    case four = "four-combos"
    case right = "right-click"
    case none
    case unknown

    static let editable: [Self] = [.double, .triple, .four, .right]
    var id: Self { self }
    var title: String {
        switch self {
        case .double: "Double click"
        case .triple: "Triple click"
        case .four: "Four clicks"
        case .right: "Right click"
        case .none: "No action"
        case .unknown: "Unknown"
        }
    }
}

struct SettingsDraft: Equatable {
    var buttonPreset = 1
    var cycleButton: PreviewInput?
    var assignments: [Int: [PreviewInput: ButtonAssignment]] = [:]
    var reportingRate: Int?
    var keyResponse: Int?
    var calibrationLevel: Int?
    var usesDefaultCalibration = false
    var brightness: Int?
    var lightingEffect: String?
    // Only with the smooth-palette firmware patch.
    var lightingAnimation: LightingAnimation?
    // Only with the wheel-color firmware patch: slots 1, 2, and 3.
    var wheelColors: [WheelColor]?
    var clickActions: [String: ClickAction] = [:]
    var swapsButtons = false
}

@MainActor
@Observable
final class DeviceSettings {
    let limits: CoreLimits
    // The service's rates up to the highest rate of this mouse.
    let reportingRates: [Int]
    private(set) var resolution: ResolutionSettings?
    private(set) var enabledButtonPresets: Int
    // Only Full Key Programming has button profiles to select.
    let usesButtonPresets: Bool
    // The engine creates the custom button record on the first edit in either mode, so the
    // buttons, Key Response, lighting, and click assignments are editable with factory settings.
    private(set) var editableButtons: Bool
    private(set) var customClicks: Bool
    private var saved: SettingsDraft
    private var submitted: SettingsDraft?
    var draft: SettingsDraft
    var buttonTables: [Int: CoreButtons]
    let buttonCatalog: ButtonCatalog
    // The colors Neon Glare cycles through: the firmware's palette, or the profile colors with a palette patch.
    let neonPalette: [String]
    static let stockNeonPalette = ["ff0000", "00ff00", "ffff00", "0000ff", "00ffff", "ff00ff", "ffffff"]

    init(
        limits: CoreLimits,
        resolution: ResolutionSettings? = nil,
        buttons: CoreButtons? = nil,
        buttonPresets: CoreButtonPresets? = nil,
        trigger: CoreButtonTrigger? = nil,
        rate: CoreReportingRate? = nil,
        delay: CoreButtonDelay? = nil,
        calibration: CoreCalibration? = nil,
        lighting: CoreLighting? = nil,
        clicks: CoreClickSettings? = nil,
        buttonCatalog: CoreButtonCatalog? = nil
    ) {
        self.limits = limits
        self.buttonCatalog = buttonCatalog.map(ButtonCatalog.init) ?? .empty
        neonPalette = lighting?.smoothPalettePatch == true ? lighting?.savedPalette ?? Self.stockNeonPalette : Self.stockNeonPalette
        reportingRates = limits.reportingRates.filter { $0 <= (rate?.maxHz ?? Int.max) }
        self.resolution = resolution
        enabledButtonPresets = buttonPresets?.enabledCount ?? 0
        usesButtonPresets = buttonPresets != nil
        editableButtons = buttons != nil
        let customClicks = clicks?.custom?.enabled == true
        self.customClicks = customClicks
        buttonTables = buttons.map { [$0.preset: $0] } ?? [:]
        let draft = SettingsDraft(
            buttonPreset: buttons?.preset ?? 1,
            cycleButton: PreviewInput.allCases.first { $0.wireID == trigger?.input },
            reportingRate: rate?.savedHz ?? rate?.activeHz,
            keyResponse: delay?.milliseconds,
            calibrationLevel: calibration?.saved?.level ?? calibration?.active.level,
            usesDefaultCalibration: (calibration?.saved ?? calibration?.active)?.manual == false,
            brightness: lighting?.savedBrightness ?? lighting?.activeBrightness,
            lightingEffect: lighting?.savedEffect,
            lightingAnimation: lighting.flatMap { LightingAnimation($0, presets: limits.lightingPresets ?? []) },
            wheelColors: lighting?.wheelColorPatch == true ? lighting?.wheelColors.flatMap(Self.wheelColors) : nil,
            clickActions: customClicks ? clicks?.custom?.assignments ?? [:] : clicks?.factory ?? [:],
            swapsButtons: customClicks && clicks?.custom?.swapped == true
        )
        self.draft = draft
        self.saved = draft
    }

    private static func wheelColors(_ hex: [String]) -> [WheelColor]? {
        let colors = hex.compactMap(WheelColor.init(hex:))
        return colors.count == WheelSlot.allCases.count ? colors : nil
    }

    func action(for input: PreviewInput, preset: Int) -> ButtonAssignment {
        if input == draft.cycleButton { return .presetCycle }
        if let pending = draft.assignments[preset]?[input] { return pending }
        if input == saved.cycleButton { return .unassigned }
        guard let binding = buttonTables[preset]?.inputs[input.wireID] else { return .stored("—") }
        if let usage = binding.keyboardUsage {
            return .keyboard(KeyboardBinding(key: KeyboardKey(usage: usage)))
        }
        if let shortcut = binding.keyboardShortcut {
            return .keyboard(KeyboardBinding(
                key: KeyboardKey(usage: shortcut.usage), modifiers: KeyboardModifiers(wireNames: shortcut.modifiers)
            ))
        }
        if let cpiAction = binding.cpiAction,
           let command = AssignmentCategory.sensitivity.commands.first(where: { $0.id == cpiAction }) {
            return command.assignment
        }
        return .stored(binding.label)
    }

    func assign(_ action: ButtonAssignment, to input: PreviewInput, in preset: Int) {
        if action == .presetCycle {
            draft.cycleButton = input
            for key in Array(draft.assignments.keys) {
                draft.assignments[key]?[input] = nil
            }
        } else {
            draft.assignments[preset, default: [:]][input] = action
        }
    }

    func revert() {
        draft = submitted ?? saved
        resolution?.revert()
    }

    var hasChanges: Bool {
        guard let submitted else { return !edits.isEmpty }
        return draft != submitted || resolution?.hasNewEdits == true
    }

    var presetSelectedDuringApply: Int? {
        guard let submitted, submitted.buttonPreset != draft.buttonPreset else { return nil }
        return draft.buttonPreset
    }

    func beginApply() {
        submitted = draft
        resolution?.beginApply()
    }

    func finishApply(readback: DeviceSettings?) {
        resolution?.finishApply(readback: readback?.resolution)
        defer { submitted = nil }
        guard let submitted, let readback else { return }

        // Keep edits made after submission and use the device readback for everything else.
        var updated = readback.draft
        func keepNewValue<Value: Equatable>(_ key: WritableKeyPath<SettingsDraft, Value>) {
            if draft[keyPath: key] != submitted[keyPath: key] {
                updated[keyPath: key] = draft[keyPath: key]
            }
        }
        keepNewValue(\.cycleButton)
        keepNewValue(\.reportingRate)
        keepNewValue(\.keyResponse)
        keepNewValue(\.calibrationLevel)
        keepNewValue(\.usesDefaultCalibration)
        keepNewValue(\.brightness)
        keepNewValue(\.lightingEffect)
        keepNewValue(\.lightingAnimation)
        keepNewValue(\.wheelColors)
        keepNewValue(\.swapsButtons)
        for (input, action) in draft.clickActions where action != submitted.clickActions[input] {
            updated.clickActions[input] = action
        }
        for (preset, bindings) in draft.assignments {
            for (input, action) in bindings where action != submitted.assignments[preset]?[input] {
                updated.assignments[preset, default: [:]][input] = action
            }
        }

        if resolution?.writable != readback.resolution?.writable { resolution = readback.resolution }
        enabledButtonPresets = readback.enabledButtonPresets
        editableButtons = readback.editableButtons
        customClicks = readback.customClicks
        buttonTables = readback.buttonTables
        saved = readback.saved
        draft = updated
    }

    var edits: [CoreCommand] {
        var requests = resolution?.edits ?? []
        func number(_ method: String, _ key: String, _ current: Int?, _ previous: Int?) {
            if current != previous, let current { requests.append(.init(method, [key: current])) }
        }
        number("reportingRate.set", "hertz", draft.reportingRate, saved.reportingRate)
        number("buttonDelay.set", "milliseconds", draft.keyResponse, saved.keyResponse)
        if draft.usesDefaultCalibration {
            if !saved.usesDefaultCalibration { requests.append(.init("calibration.setDefault")) }
        } else {
            // Leaving default mode writes the level even when it matches the decoded default.
            number("calibration.set", "level", draft.calibrationLevel,
                   saved.usesDefaultCalibration ? nil : saved.calibrationLevel)
        }
        number("lighting.setBrightness", "level", draft.brightness, saved.brightness)
        // The animation selects Breathing, so a different effect chosen afterwards comes next.
        if let animation = draft.lightingAnimation, let previous = saved.lightingAnimation, !animation.shows(previous) {
            requests.append(.init("lighting.setAnimation", animation.params))
        }
        if draft.lightingEffect != saved.lightingEffect, let effect = draft.lightingEffect {
            requests.append(.init("lighting.setEffect", ["effect": effect]))
        }
        if draft.wheelColors != saved.wheelColors, let colors = draft.wheelColors {
            requests.append(.init("lighting.setWheelColors", ["colors": colors.map(\.wireHex)]))
        }
        if draft.cycleButton != saved.cycleButton, let input = draft.cycleButton {
            requests.append(.init("buttons.setTrigger", ["input": input.wireID]))
        }
        var selected = saved.buttonPreset
        for (preset, bindings) in draft.assignments.sorted(by: { $0.key < $1.key }) {
            let assignments = PreviewInput.allCases.compactMap { input -> CoreCommand? in
                guard let action = bindings[input]?.wireAction else { return nil }
                return .init("buttons.assign", ["input": input.wireID, "action": action])
            }
            if !assignments.isEmpty {
                if usesButtonPresets { requests.append(.init("buttons.selectPreset", ["preset": preset])) }
                requests += assignments
                selected = preset
            }
        }
        if usesButtonPresets && selected != draft.buttonPreset {
            requests.append(.init("buttons.selectPreset", ["preset": draft.buttonPreset]))
        }
        for input in ["N", "3"] {
            if let action = draft.clickActions[input], action != saved.clickActions[input] {
                requests.append(.init("click.assign", ["input": input, "action": action.rawValue]))
            }
        }
        if draft.swapsButtons != saved.swapsButtons {
            requests.append(.init("click.swap", ["enabled": draft.swapsButtons]))
        }
        return requests
    }
}
