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
    let limits: CoreLimits.Range
    let writable: Bool
    let savedActive: Int?
    let savedStartup: Int
    let savedPresets: [CpiPreset]
    var presets: [CpiPreset]
    var active: Int?
    var startup: Int
    var selected: Int
    var unlinkedPresets: Set<Int> = []

    init?(_ status: CoreCpi, limits: CoreLimits.Range) {
        guard let table = status.selectedTable, let first = table.presets.first else { return nil }
        self.limits = limits
        self.writable = status.source == .custom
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
        presets = savedPresets
        active = savedActive
        startup = savedStartup
        unlinkedPresets.removeAll()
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
    var brightness: Int?
    var lightingEffect: String?
    var clickActions: [String: ClickAction] = [:]
    var swapsButtons = false
}

@MainActor
@Observable
final class DeviceSettings {
    let limits: CoreLimits
    let resolution: ResolutionSettings?
    let enabledButtonPresets: Int
    let customButtons: Bool
    let customClicks: Bool
    let saved: SettingsDraft
    var draft: SettingsDraft
    var buttonTables: [Int: CoreButtons]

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
        clicks: CoreClickSettings? = nil
    ) {
        self.limits = limits
        self.resolution = resolution
        enabledButtonPresets = buttonPresets?.enabledCount ?? 0
        customButtons = buttons?.custom == true
        customClicks = clicks?.custom?.enabled == true
        buttonTables = buttons.map { [$0.preset: $0] } ?? [:]
        let draft = SettingsDraft(
            buttonPreset: buttons?.preset ?? 1,
            cycleButton: PreviewInput.allCases.first { $0.wireID == trigger?.input },
            reportingRate: rate?.savedHz ?? rate?.activeHz,
            keyResponse: delay?.milliseconds,
            calibrationLevel: calibration?.saved?.level ?? calibration?.active.level,
            brightness: lighting?.savedBrightness ?? lighting?.activeBrightness,
            lightingEffect: lighting?.savedEffect,
            clickActions: customClicks ? clicks?.custom?.assignments ?? [:] : clicks?.factory ?? [:],
            swapsButtons: customClicks && clicks?.custom?.swapped == true
        )
        self.draft = draft
        self.saved = draft
    }

    func action(for input: PreviewInput, preset: Int) -> ButtonAssignment {
        if input == draft.cycleButton { return .presetCycle }
        if let pending = draft.assignments[preset]?[input] { return pending }
        if input == saved.cycleButton { return .unassigned }
        guard let label = buttonTables[preset]?.inputs[input.wireID]?.label else { return .stored("—") }
        return .stored(label)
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
        draft = saved
        resolution?.revert()
    }

    var edits: [CoreCommand] {
        var requests = resolution?.edits ?? []
        for (method, key, current, previous) in [
            ("reportingRate.set", "hertz", draft.reportingRate, saved.reportingRate),
            ("buttonDelay.set", "milliseconds", draft.keyResponse, saved.keyResponse),
            ("calibration.set", "level", draft.calibrationLevel, saved.calibrationLevel),
            ("lighting.setBrightness", "level", draft.brightness, saved.brightness)
        ] where current != previous {
            if let current { requests.append(.init(method, [key: current])) }
        }
        if draft.lightingEffect != saved.lightingEffect, let effect = draft.lightingEffect {
            requests.append(.init("lighting.setEffect", ["effect": effect]))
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
                requests.append(.init("buttons.selectPreset", ["preset": preset]))
                requests += assignments
                selected = preset
            }
        }
        if selected != draft.buttonPreset {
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
