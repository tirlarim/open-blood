import AppKit
import Carbon

struct KeyboardModifiers: OptionSet {
    let rawValue: UInt8

    static let control = Self(rawValue: 1 << 0)
    static let option = Self(rawValue: 1 << 1)
    static let shift = Self(rawValue: 1 << 2)
    static let command = Self(rawValue: 1 << 3)

    static let choices: [Choice] = [
        Choice(modifier: .control, symbol: "⌃", title: "Ctrl", accessibilityName: "Control"),
        Choice(modifier: .option, symbol: "⌥", title: "Option", accessibilityName: "Option"),
        Choice(modifier: .shift, symbol: "⇧", title: "Shift", accessibilityName: "Shift"),
        Choice(modifier: .command, symbol: "⌘", title: "Cmd", accessibilityName: "Command")
    ]

    struct Choice: Identifiable {
        let modifier: KeyboardModifiers
        let symbol: String
        let title: String
        let accessibilityName: String
        var id: UInt8 { modifier.rawValue }
    }

    init(rawValue: UInt8) {
        self.rawValue = rawValue
    }

    /// Names in the service protocol, which stores Option as Alt and Command as the GUI key.
    private static let wireNames: [(KeyboardModifiers, String)] = [
        (.control, "ctrl"), (.shift, "shift"), (.option, "alt"), (.command, "gui")
    ]

    init(wireNames: [String]) {
        self = []
        for (modifier, name) in Self.wireNames where wireNames.contains(name) {
            insert(modifier)
        }
    }

    var wireNames: [String] {
        Self.wireNames.filter { contains($0.0) }.map(\.1)
    }

    init(flags: NSEvent.ModifierFlags) {
        self = []
        if flags.contains(.control) { insert(.control) }
        if flags.contains(.option) { insert(.option) }
        if flags.contains(.shift) { insert(.shift) }
        if flags.contains(.command) { insert(.command) }
    }
}

struct KeyboardBinding: Equatable {
    let key: KeyboardKey
    var modifiers: KeyboardModifiers = []

    func label(in layout: KeyboardLayout) -> String {
        let symbols = KeyboardModifiers.choices.filter { modifiers.contains($0.modifier) }.map(\.symbol).joined()
        let title = key.label(in: layout)
        return symbols.isEmpty ? title : "\(symbols) \(title)"
    }
}

struct KeyboardKey: Equatable {
    let usage: UInt8

    var isModifier: Bool { (0xE0...0xE7).contains(usage) }

    func label(in layout: KeyboardLayout) -> String {
        guard let key = Self.keys.first(where: { $0.usage == usage }) else {
            return Self.specialKeys.first(where: { $0.key == self })?.title ?? String(format: "Key 0x%02X", usage)
        }
        guard key.usesLayout, let label = layout.label(for: key.code(using: layout.keyboardType)) else {
            return key.title
        }
        return label
    }

    static func capture(_ event: NSEvent) -> Self? {
        let eventType = event.cgEvent?.getIntegerValueField(.keyboardEventKeyboardType) ?? 0
        let keyboardType = eventType > 0 ? UInt32(eventType) : UInt32(LMGetKbdType())
        return capture(code: event.keyCode, keyboardType: keyboardType)
    }

    static func capture(code: UInt16, keyboardType: UInt32) -> Self? {
        Self.keys.first { $0.code(using: keyboardType) == code }.map { Self(usage: $0.usage) }
    }

    struct SpecialKey: Identifiable {
        let title: String
        let key: KeyboardKey
        var id: UInt8 { key.usage }

        init(_ title: String, _ usage: UInt8) {
            self.title = title
            self.key = KeyboardKey(usage: usage)
        }
    }

    // macOS can translate or intercept these before the app receives a key event.
    static let specialKeys: [SpecialKey] = [
        .init("Print Screen", 0x46), .init("Scroll Lock", 0x47), .init("Pause", 0x48),
        .init("Insert", 0x49), .init("Menu", 0x65)
    ]

    private struct KeyPosition {
        let code: UInt16
        let usage: UInt8
        let title: String
        let usesLayout: Bool

        init(_ code: Int, _ usage: UInt8, _ title: String, usesLayout: Bool = false) {
            self.code = UInt16(code)
            self.usage = usage
            self.title = title
            self.usesLayout = usesLayout
        }

        func code(using keyboardType: UInt32) -> UInt16 {
            // macOS swaps the grave and section virtual codes on ISO keyboards.
            if KBGetLayoutType(Int16(truncatingIfNeeded: keyboardType)) == kKeyboardISO {
                if code == UInt16(kVK_ANSI_Grave) { return UInt16(kVK_ISO_Section) }
                if code == UInt16(kVK_ISO_Section) { return UInt16(kVK_ANSI_Grave) }
            }
            return code
        }
    }

    // Virtual key position to USB keyboard usage (page 0x07).
    private static let keys = printableKeys + namedKeys

    private static let printableKeys: [KeyPosition] = [
        .init(kVK_ANSI_A, 0x04, "A", usesLayout: true), .init(kVK_ANSI_B, 0x05, "B", usesLayout: true),
        .init(kVK_ANSI_C, 0x06, "C", usesLayout: true), .init(kVK_ANSI_D, 0x07, "D", usesLayout: true),
        .init(kVK_ANSI_E, 0x08, "E", usesLayout: true), .init(kVK_ANSI_F, 0x09, "F", usesLayout: true),
        .init(kVK_ANSI_G, 0x0A, "G", usesLayout: true), .init(kVK_ANSI_H, 0x0B, "H", usesLayout: true),
        .init(kVK_ANSI_I, 0x0C, "I", usesLayout: true), .init(kVK_ANSI_J, 0x0D, "J", usesLayout: true),
        .init(kVK_ANSI_K, 0x0E, "K", usesLayout: true), .init(kVK_ANSI_L, 0x0F, "L", usesLayout: true),
        .init(kVK_ANSI_M, 0x10, "M", usesLayout: true), .init(kVK_ANSI_N, 0x11, "N", usesLayout: true),
        .init(kVK_ANSI_O, 0x12, "O", usesLayout: true), .init(kVK_ANSI_P, 0x13, "P", usesLayout: true),
        .init(kVK_ANSI_Q, 0x14, "Q", usesLayout: true), .init(kVK_ANSI_R, 0x15, "R", usesLayout: true),
        .init(kVK_ANSI_S, 0x16, "S", usesLayout: true), .init(kVK_ANSI_T, 0x17, "T", usesLayout: true),
        .init(kVK_ANSI_U, 0x18, "U", usesLayout: true), .init(kVK_ANSI_V, 0x19, "V", usesLayout: true),
        .init(kVK_ANSI_W, 0x1A, "W", usesLayout: true), .init(kVK_ANSI_X, 0x1B, "X", usesLayout: true),
        .init(kVK_ANSI_Y, 0x1C, "Y", usesLayout: true), .init(kVK_ANSI_Z, 0x1D, "Z", usesLayout: true),
        .init(kVK_ANSI_1, 0x1E, "1", usesLayout: true), .init(kVK_ANSI_2, 0x1F, "2", usesLayout: true),
        .init(kVK_ANSI_3, 0x20, "3", usesLayout: true), .init(kVK_ANSI_4, 0x21, "4", usesLayout: true),
        .init(kVK_ANSI_5, 0x22, "5", usesLayout: true), .init(kVK_ANSI_6, 0x23, "6", usesLayout: true),
        .init(kVK_ANSI_7, 0x24, "7", usesLayout: true), .init(kVK_ANSI_8, 0x25, "8", usesLayout: true),
        .init(kVK_ANSI_9, 0x26, "9", usesLayout: true), .init(kVK_ANSI_0, 0x27, "0", usesLayout: true),
        .init(kVK_ANSI_Minus, 0x2D, "-", usesLayout: true), .init(kVK_ANSI_Equal, 0x2E, "=", usesLayout: true),
        .init(kVK_ANSI_LeftBracket, 0x2F, "[", usesLayout: true),
        .init(kVK_ANSI_RightBracket, 0x30, "]", usesLayout: true),
        .init(kVK_ANSI_Backslash, 0x31, "\\", usesLayout: true),
        .init(kVK_ANSI_Semicolon, 0x33, ";", usesLayout: true),
        .init(kVK_ANSI_Quote, 0x34, "'", usesLayout: true), .init(kVK_ANSI_Grave, 0x35, "`", usesLayout: true),
        .init(kVK_ANSI_Comma, 0x36, ",", usesLayout: true), .init(kVK_ANSI_Period, 0x37, ".", usesLayout: true),
        .init(kVK_ANSI_Slash, 0x38, "/", usesLayout: true), .init(kVK_ISO_Section, 0x64, "ISO section", usesLayout: true),
        .init(kVK_JIS_Underscore, 0x87, "JIS underscore", usesLayout: true),
        .init(kVK_JIS_Yen, 0x89, "¥", usesLayout: true)
    ]

    private static let namedKeys: [KeyPosition] = [
        .init(kVK_Return, 0x28, "Return"), .init(kVK_Escape, 0x29, "Escape"),
        .init(kVK_Delete, 0x2A, "Backspace"), .init(kVK_Tab, 0x2B, "Tab"),
        .init(kVK_Space, 0x2C, "Space"), .init(kVK_CapsLock, 0x39, "Caps Lock"),
        .init(kVK_F1, 0x3A, "F1"), .init(kVK_F2, 0x3B, "F2"), .init(kVK_F3, 0x3C, "F3"),
        .init(kVK_F4, 0x3D, "F4"), .init(kVK_F5, 0x3E, "F5"), .init(kVK_F6, 0x3F, "F6"),
        .init(kVK_F7, 0x40, "F7"), .init(kVK_F8, 0x41, "F8"), .init(kVK_F9, 0x42, "F9"),
        .init(kVK_F10, 0x43, "F10"), .init(kVK_F11, 0x44, "F11"), .init(kVK_F12, 0x45, "F12"),
        .init(kVK_Home, 0x4A, "Home"), .init(kVK_PageUp, 0x4B, "Page Up"),
        .init(kVK_ForwardDelete, 0x4C, "Forward Delete"), .init(kVK_End, 0x4D, "End"),
        .init(kVK_PageDown, 0x4E, "Page Down"), .init(kVK_RightArrow, 0x4F, "Right Arrow"),
        .init(kVK_LeftArrow, 0x50, "Left Arrow"), .init(kVK_DownArrow, 0x51, "Down Arrow"),
        .init(kVK_UpArrow, 0x52, "Up Arrow"), .init(kVK_ANSI_KeypadClear, 0x53, "Keypad Clear"),
        .init(kVK_ANSI_KeypadDivide, 0x54, "Keypad /"), .init(kVK_ANSI_KeypadMultiply, 0x55, "Keypad *"),
        .init(kVK_ANSI_KeypadMinus, 0x56, "Keypad −"), .init(kVK_ANSI_KeypadPlus, 0x57, "Keypad +"),
        .init(kVK_ANSI_KeypadEnter, 0x58, "Keypad Enter"), .init(kVK_ANSI_Keypad1, 0x59, "Keypad 1"),
        .init(kVK_ANSI_Keypad2, 0x5A, "Keypad 2"), .init(kVK_ANSI_Keypad3, 0x5B, "Keypad 3"),
        .init(kVK_ANSI_Keypad4, 0x5C, "Keypad 4"), .init(kVK_ANSI_Keypad5, 0x5D, "Keypad 5"),
        .init(kVK_ANSI_Keypad6, 0x5E, "Keypad 6"), .init(kVK_ANSI_Keypad7, 0x5F, "Keypad 7"),
        .init(kVK_ANSI_Keypad8, 0x60, "Keypad 8"), .init(kVK_ANSI_Keypad9, 0x61, "Keypad 9"),
        .init(kVK_ANSI_Keypad0, 0x62, "Keypad 0"), .init(kVK_ANSI_KeypadDecimal, 0x63, "Keypad Decimal"),
        .init(kVK_JIS_KeypadComma, 0x85, "Keypad Comma"), .init(kVK_JIS_Kana, 0x90, "Kana"),
        .init(kVK_JIS_Eisu, 0x91, "Eisu"),
        .init(kVK_Control, 0xE0, "Left Control"), .init(kVK_Shift, 0xE1, "Left Shift"),
        .init(kVK_Option, 0xE2, "Left Option"), .init(kVK_Command, 0xE3, "Left Command"),
        .init(kVK_RightControl, 0xE4, "Right Control"), .init(kVK_RightShift, 0xE5, "Right Shift"),
        .init(kVK_RightOption, 0xE6, "Right Option"), .init(kVK_RightCommand, 0xE7, "Right Command")
    ]
}

struct KeyboardLayout {
    let keyboardType: UInt32
    let data: Data?

    // The screen renderer names keys by their US titles, whatever the user's layout is.
    @MainActor static var usesKeyTitles = false

    @MainActor
    static var current: Self {
        let keyboardType = UInt32(LMGetKbdType())
        if usesKeyTitles { return Self(keyboardType: keyboardType, data: nil) }
        let source = TISCopyCurrentKeyboardLayoutInputSource()?.takeRetainedValue()
        let property = source.flatMap { TISGetInputSourceProperty($0, kTISPropertyUnicodeKeyLayoutData) }
        let data = property.map { Unmanaged<CFData>.fromOpaque($0).takeUnretainedValue() as Data }
        return Self(keyboardType: keyboardType, data: data)
    }

    func label(for code: UInt16) -> String? {
        data?.withUnsafeBytes { bytes in
            guard let layout = bytes.baseAddress?.assumingMemoryBound(to: UCKeyboardLayout.self) else {
                return nil
            }
            var deadKeyState: UInt32 = 0
            var length = 0
            var buffer = [UniChar](repeating: 0, count: 8)
            let status = UCKeyTranslate(
                layout, code, UInt16(kUCKeyActionDisplay), 0, keyboardType,
                UInt32(kUCKeyTranslateNoDeadKeysMask), &deadKeyState, buffer.count, &length, &buffer
            )
            guard status == noErr, length > 0 else { return nil }
            let label = String(decoding: buffer.prefix(length), as: UTF16.self)
            guard !label.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                  label.rangeOfCharacter(from: .controlCharacters) == nil else { return nil }
            let uppercase = label.uppercased()
            return uppercase.count == 1 ? uppercase : label
        }
    }
}
