import SwiftUI

enum AssignmentCategory: String, CaseIterable, Identifiable {
    case keyboard = "Keyboard"
    case mouse = "Mouse"
    case sensitivity = "Sensitivity"
    case windowsShortcuts = "Win shortcuts"
    case media = "Media"
    case sniper = "Sniper presets"
    case unassigned = "No action"

    var id: Self { self }

    var icon: String {
        switch self {
        case .keyboard: "keyboard"
        case .mouse: "computermouse"
        case .sensitivity: "scope"
        case .windowsShortcuts: "command"
        case .media: "speaker.wave.2"
        case .sniper: "target"
        case .unassigned: "minus.circle"
        }
    }

    var commands: [ButtonCommand] {
        switch self {
        case .mouse:
            options([
                ("left", "Left click", "cursorarrow.click"),
                ("right", "Right click", "cursorarrow.click"),
                ("middle", "Middle click", "cursorarrow.click"),
                ("back", "Back", "arrow.backward"),
                ("forward", "Forward", "arrow.forward"),
                ("scroll-up", "Scroll up", "arrow.up"),
                ("scroll-down", "Scroll down", "arrow.down")
            ])
        case .sensitivity:
            [
                ButtonCommand(id: "up", label: "CPI Up", category: self, icon: "plus.circle", editorLabel: "Next CPI preset"),
                ButtonCommand(id: "down", label: "CPI Down", category: self, icon: "minus.circle", editorLabel: "Previous CPI preset"),
                ButtonCommand(id: "cycle", label: "Cycle CPI presets", category: self, icon: "arrow.clockwise")
            ]
        case .windowsShortcuts, .media:
            // The service lists these in buttons.catalog. See ButtonCatalog.
            []
        case .sniper:
            options((1...6).map { (String($0), "Sniper Rifle \($0)", "target") })
        case .keyboard, .unassigned:
            []
        }
    }

    private func options(_ entries: [(id: String, label: String, icon: String)]) -> [ButtonCommand] {
        entries.map { ButtonCommand(id: $0.id, label: $0.label, category: self, icon: $0.icon) }
    }
}

// The Office Hot Keys and media actions that the service lists in buttons.catalog.
struct ButtonCatalog: Equatable {
    var shortcuts: [ButtonCommand] = []
    var mouseClickPresets: [ButtonCommand] = []
    var media: [ButtonCommand] = []

    static let empty = Self()

    init() {}

    init(_ catalog: CoreButtonCatalog) {
        for action in catalog.office {
            let category: AssignmentCategory = action.menu == "mouse" ? .mouse : .windowsShortcuts
            let command = ButtonCommand(
                id: action.name, label: action.label, category: category,
                icon: Self.icons[action.name] ?? category.icon, isOfficeAction: true
            )
            if category == .mouse { mouseClickPresets.append(command) } else { shortcuts.append(command) }
        }
        media = catalog.media.map {
            ButtonCommand(id: $0.name, label: $0.label, category: .media, icon: Self.icons[$0.name] ?? AssignmentCategory.media.icon)
        }
    }

    private static let icons = [
        "cut": "scissors", "copy": "doc.on.doc", "paste": "clipboard", "delete": "delete.right",
        "search": "magnifyingglass", "select-all": "selection.pin.in.out", "undo": "arrow.uturn.backward",
        "redo": "arrow.uturn.forward", "new-file": "doc.badge.plus", "open-file": "folder",
        "save-file": "tray.and.arrow.down", "print": "printer", "all-minimum": "rectangle.compress.vertical",
        "double-click": "2.circle", "triple-click": "3.circle", "triple-fire": "burst",
        "play-pause": "playpause", "previous-track": "backward.end", "next-track": "forward.end",
        "playback-stop": "stop", "mute": "speaker.slash", "volume-up": "speaker.wave.3", "volume-down": "speaker.wave.1",
        "browser-back": "arrow.backward", "browser-forward": "arrow.forward", "browser-stop": "xmark.circle",
        "browser-refresh": "arrow.clockwise", "browser-search": "magnifyingglass", "browser-favorites": "star",
        "browser-home": "house", "email": "envelope", "media-player": "play.rectangle",
        "calculator": "plus.forwardslash.minus", "my-computer": "desktopcomputer", "sleep": "moon", "shutdown": "power"
    ]
}

struct ButtonCommand: Equatable, Identifiable {
    let id: String
    let label: String
    let category: AssignmentCategory
    let icon: String
    let editorLabel: String
    // Office Hot Keys actions include the click macros listed with the mouse actions.
    let isOfficeAction: Bool

    init(
        id: String, label: String, category: AssignmentCategory, icon: String,
        editorLabel: String? = nil, isOfficeAction: Bool = false
    ) {
        self.id = id
        self.label = label
        self.category = category
        self.icon = icon
        self.editorLabel = editorLabel ?? label
        self.isOfficeAction = isOfficeAction
    }

    static let cycleButtonPresets = Self(
        id: "cycle-button-presets", label: "Next button profile", category: .mouse, icon: "arrow.clockwise"
    )

    var assignment: ButtonAssignment {
        self == Self.cycleButtonPresets ? .presetCycle : .command(self)
    }
}

enum ButtonAssignment: Equatable {
    case keyboard(KeyboardBinding)
    case command(ButtonCommand)
    case presetCycle
    case unassigned
    case stored(String)

    var category: AssignmentCategory {
        switch self {
        case .keyboard: .keyboard
        case let .command(command): command.category
        case .unassigned: .unassigned
        case .presetCycle, .stored: .mouse
        }
    }

    func label(in layout: KeyboardLayout) -> String {
        switch self {
        case let .keyboard(binding): binding.label(in: layout)
        case let .command(command): command.label
        case .presetCycle: "Next profile"
        case .unassigned: "No action"
        case let .stored(label): label
        }
    }

    var wireAction: [String: Any]? {
        switch self {
        case .unassigned:
            return ["kind": "none"]
        case let .keyboard(binding):
            guard !binding.modifiers.isEmpty else {
                return ["kind": "keyboard", "usage": Int(binding.key.usage)]
            }
            guard !binding.key.isModifier else { return nil }
            return ["kind": "keyboard", "usage": Int(binding.key.usage), "modifiers": binding.modifiers.wireNames]
        case let .command(command):
            if command.category == .mouse && command.id.hasPrefix("scroll-") {
                return ["kind": "scroll", "name": String(command.id.dropFirst(7))]
            }
            if command.isOfficeAction {
                return ["kind": "office", "name": command.id]
            }
            switch command.category {
            case .mouse: return ["kind": "mouse", "name": command.id]
            case .sensitivity: return ["kind": "cpi", "name": command.id]
            case .media: return ["kind": "media", "name": command.id]
            case .sniper: return Int(command.id).map { ["kind": "sniper", "preset": $0] }
            case .windowsShortcuts, .keyboard, .unassigned: return nil
            }
        case .presetCycle, .stored:
            return nil
        }
    }
}

enum PreviewInput: String, CaseIterable, Identifiable {
    case left = "Left click"
    case right = "Right click"
    case middle = "Middle click"
    case back = "Back"
    case forward = "Forward"
    case scrollUp = "Scroll up"
    case scrollDown = "Scroll down"
    case one = "1"
    case n = "N"
    case three = "3"

    static let cycleButtonChoices: [Self] = [.middle, .back, .forward, .one, .n, .three]

    var id: Self { self }

    var wireID: String {
        switch self {
        case .one: "1"
        case .three: "3"
        default: commandID
        }
    }

    var defaultAction: ButtonAssignment {
        switch self {
        case .one: .command(AssignmentCategory.sensitivity.commands[0])
        case .n: .command(AssignmentCategory.sensitivity.commands[1])
        case .three: .unassigned
        default:
            AssignmentCategory.mouse.commands.first { $0.id == commandID }
                .map(ButtonAssignment.command) ?? .unassigned
        }
    }

    private var commandID: String {
        switch self {
        case .scrollUp: "scroll-up"
        case .scrollDown: "scroll-down"
        default: String(describing: self)
        }
    }

    // Mirrors the actions accepted by the Full Key Programming encoder.
    var categories: [AssignmentCategory] {
        switch self {
        case .right: [.keyboard, .mouse, .sniper, .unassigned]
        case .middle: [.keyboard, .mouse, .windowsShortcuts, .media, .unassigned]
        case .scrollUp, .scrollDown: [.keyboard, .mouse, .unassigned]
        case .back, .forward: AssignmentCategory.allCases
        default: AssignmentCategory.allCases.filter { $0 != .sniper }
        }
    }

    func commands(
        in category: AssignmentCategory, catalog: ButtonCatalog, allowsPresetCycle: Bool = true
    ) -> [ButtonCommand] {
        switch category {
        case .windowsShortcuts: return catalog.shortcuts
        case .media: return catalog.media
        default: break
        }
        var commands = category.commands
        if category == .mouse {
            if allowsPresetCycle && Self.cycleButtonChoices.contains(self) {
                commands.insert(.cycleButtonPresets, at: 0)
            }
            if categories.contains(.windowsShortcuts) {
                commands += catalog.mouseClickPresets
            }
        }
        return commands
    }

    func canEdit(in preset: Int) -> Bool {
        self != .left || preset != 1
    }
}
