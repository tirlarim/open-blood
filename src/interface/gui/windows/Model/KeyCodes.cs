namespace OpenBlood.Model;

// HID keyboard usages (page 0x07) and the Windows scan codes that produce them. The mouse sends
// the physical key, so recording reads scan codes rather than layout-dependent virtual keys.
// Titles follow the US layout.
public static class KeyCodes
{
    private sealed record Key(int ScanCode, bool Extended, int Usage, string Title);

    private static readonly Key[] Keys =
    [
        new(0x1E, false, 0x04, "A"), new(0x30, false, 0x05, "B"), new(0x2E, false, 0x06, "C"), new(0x20, false, 0x07, "D"),
        new(0x12, false, 0x08, "E"), new(0x21, false, 0x09, "F"), new(0x22, false, 0x0A, "G"), new(0x23, false, 0x0B, "H"),
        new(0x17, false, 0x0C, "I"), new(0x24, false, 0x0D, "J"), new(0x25, false, 0x0E, "K"), new(0x26, false, 0x0F, "L"),
        new(0x32, false, 0x10, "M"), new(0x31, false, 0x11, "N"), new(0x18, false, 0x12, "O"), new(0x19, false, 0x13, "P"),
        new(0x10, false, 0x14, "Q"), new(0x13, false, 0x15, "R"), new(0x1F, false, 0x16, "S"), new(0x14, false, 0x17, "T"),
        new(0x16, false, 0x18, "U"), new(0x2F, false, 0x19, "V"), new(0x11, false, 0x1A, "W"), new(0x2D, false, 0x1B, "X"),
        new(0x15, false, 0x1C, "Y"), new(0x2C, false, 0x1D, "Z"),
        new(0x02, false, 0x1E, "1"), new(0x03, false, 0x1F, "2"), new(0x04, false, 0x20, "3"), new(0x05, false, 0x21, "4"),
        new(0x06, false, 0x22, "5"), new(0x07, false, 0x23, "6"), new(0x08, false, 0x24, "7"), new(0x09, false, 0x25, "8"),
        new(0x0A, false, 0x26, "9"), new(0x0B, false, 0x27, "0"),
        new(0x1C, false, 0x28, "Enter"), new(0x01, false, 0x29, "Escape"), new(0x0E, false, 0x2A, "Backspace"),
        new(0x0F, false, 0x2B, "Tab"), new(0x39, false, 0x2C, "Space"), new(0x0C, false, 0x2D, "-"), new(0x0D, false, 0x2E, "="),
        new(0x1A, false, 0x2F, "["), new(0x1B, false, 0x30, "]"), new(0x2B, false, 0x31, "\\"), new(0x27, false, 0x33, ";"),
        new(0x28, false, 0x34, "'"), new(0x29, false, 0x35, "`"), new(0x33, false, 0x36, ","), new(0x34, false, 0x37, "."),
        new(0x35, false, 0x38, "/"), new(0x3A, false, 0x39, "Caps Lock"),
        new(0x3B, false, 0x3A, "F1"), new(0x3C, false, 0x3B, "F2"), new(0x3D, false, 0x3C, "F3"), new(0x3E, false, 0x3D, "F4"),
        new(0x3F, false, 0x3E, "F5"), new(0x40, false, 0x3F, "F6"), new(0x41, false, 0x40, "F7"), new(0x42, false, 0x41, "F8"),
        new(0x43, false, 0x42, "F9"), new(0x44, false, 0x43, "F10"), new(0x57, false, 0x44, "F11"), new(0x58, false, 0x45, "F12"),
        new(0x37, true, 0x46, "Print Screen"), new(0x46, false, 0x47, "Scroll Lock"), new(0x45, true, 0x48, "Pause"),
        new(0x52, true, 0x49, "Insert"), new(0x47, true, 0x4A, "Home"), new(0x49, true, 0x4B, "Page Up"),
        new(0x53, true, 0x4C, "Delete"), new(0x4F, true, 0x4D, "End"), new(0x51, true, 0x4E, "Page Down"),
        new(0x4D, true, 0x4F, "Right Arrow"), new(0x4B, true, 0x50, "Left Arrow"), new(0x50, true, 0x51, "Down Arrow"),
        new(0x48, true, 0x52, "Up Arrow"), new(0x45, false, 0x53, "Num Lock"), new(0x35, true, 0x54, "Keypad /"),
        new(0x37, false, 0x55, "Keypad *"), new(0x4A, false, 0x56, "Keypad −"), new(0x4E, false, 0x57, "Keypad +"),
        new(0x1C, true, 0x58, "Keypad Enter"), new(0x4F, false, 0x59, "Keypad 1"), new(0x50, false, 0x5A, "Keypad 2"),
        new(0x51, false, 0x5B, "Keypad 3"), new(0x4B, false, 0x5C, "Keypad 4"), new(0x4C, false, 0x5D, "Keypad 5"),
        new(0x4D, false, 0x5E, "Keypad 6"), new(0x47, false, 0x5F, "Keypad 7"), new(0x48, false, 0x60, "Keypad 8"),
        new(0x49, false, 0x61, "Keypad 9"), new(0x52, false, 0x62, "Keypad 0"), new(0x53, false, 0x63, "Keypad ."),
        new(0x56, false, 0x64, "ISO \\"), new(0x5D, true, 0x65, "Menu"), new(0x73, false, 0x87, "Ro"), new(0x70, false, 0x88, "Kana"),
        new(0x7D, false, 0x89, "¥"), new(0x72, false, 0x90, "Hangul"), new(0x71, false, 0x91, "Hanja"),
        new(0x1D, false, 0xE0, "Left Ctrl"), new(0x2A, false, 0xE1, "Left Shift"), new(0x38, false, 0xE2, "Left Alt"),
        new(0x5B, true, 0xE3, "Left Windows"), new(0x1D, true, 0xE4, "Right Ctrl"), new(0x36, false, 0xE5, "Right Shift"),
        new(0x38, true, 0xE6, "Right Alt"), new(0x5C, true, 0xE7, "Right Windows"),
    ];

    public static string Label(int usage) => Keys.FirstOrDefault(key => key.Usage == usage)?.Title ?? $"Key 0x{usage:X2}";

    // The usage for a key press, or 0 for keys the mouse cannot send.
    public static int UsageForScanCode(uint scanCode, bool extended) =>
        Keys.FirstOrDefault(key => key.ScanCode == scanCode && key.Extended == extended)?.Usage ?? 0;

    public static bool IsModifier(int usage) => usage is >= 0xE0 and <= 0xE7;

    // The service protocol's modifier names in bit order. HID orders the left and right modifier
    // keys the same way, so a modifier key's bit follows from its usage.
    public static readonly string[] ModifierNames = ["ctrl", "shift", "alt", "gui"];

    // The modifier toggles in the order labels show them, as in Ctrl+Alt+Shift+Win+U.
    public static readonly (int Bit, string Title)[] ModifierChoices = [(1, "Ctrl"), (4, "Alt"), (2, "Shift"), (8, "Win")];

    public const int AllModifiers = 0x0F;

    public static int ModifierBit(int usage) => IsModifier(usage) ? 1 << ((usage - 0xE0) % 4) : 0;

    public static int Modifiers(IEnumerable<string> names) =>
        names.Select(name => Array.IndexOf(ModifierNames, name)).Where(bit => bit >= 0).Aggregate(0, (bits, bit) => bits | (1 << bit));

    public static string[] ModifierList(int modifiers) =>
        ModifierNames.Where((_, bit) => (modifiers & (1 << bit)) != 0).ToArray();

    public static string ShortcutLabel(int usage, int modifiers) =>
        string.Join("+", ModifierChoices.Where(choice => (modifiers & choice.Bit) != 0).Select(choice => choice.Title).Append(Label(usage)));

    // Keys that Windows usually handles before the app sees them.
    public static readonly int[] SpecialKeys = [0x46, 0x47, 0x48, 0x49, 0x65, 0xE3, 0xE7];
}
