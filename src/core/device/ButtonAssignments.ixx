export module ob:core.device.ButtonAssignments;

import std;
import foundation;
import :core.device.Config;
import :core.device.DeviceProfile;

export namespace ob {

enum class ButtonInput : u8 { left, right, middle, back, forward, top1, topN, top3, scrollUp, scrollDown };
enum class ButtonActionKind : u8 { keyboard, mouse, cpi, scroll, unassigned, office, media, sniper };
enum class ButtonCpiAction : u8 { up, down, cycle, hold };
enum class OfficeAction : u8 {
  copy, paste, deleteKey, doubleClick, tripleClick, cut, search, selectAll, undo, redo, newFile, openFile, saveFile, print, tripleFire,
  allMinimum
};

inline constexpr std::array<std::string_view, 10>
    kButtonInputNames{"left", "right", "middle", "back", "forward", "1", "n", "3", "scroll-up", "scroll-down"};
inline constexpr std::array kButtonProfileTriggerInputs{
    ButtonInput::middle,
    ButtonInput::back,
    ButtonInput::forward,
    ButtonInput::top1,
    ButtonInput::topN,
    ButtonInput::top3};
inline constexpr std::array<std::string_view, 5> kMouseActionNames{"left", "right", "middle", "back", "forward"};
inline constexpr std::array<std::string_view, 4> kButtonCpiActionNames{"up", "down", "cycle", "hold"};
inline constexpr u8 kSniperPresetCount = 6;
inline constexpr std::array<std::string_view, 2> kButtonDirectionNames{"up", "down"};
inline constexpr std::array<std::string_view, 16> kOfficeActionNames{
    "copy", "paste", "delete", "double-click", "triple-click", "cut", "search", "select-all", "undo", "redo", "new-file", "open-file",
    "save-file", "print", "triple-fire", "all-minimum"};

struct MediaAction {
  std::string_view argument;
  std::string_view label;
  u16 usage;
  bool systemControl{};
};

inline constexpr std::array kMediaActions{
    MediaAction{"mute", "Mute", 0x0e2},
    MediaAction{"playback-stop", "Playback Stop", 0x0b7},
    MediaAction{"browser-stop", "Browser Stop", 0x226},
    MediaAction{"browser-back", "Browser Back", 0x224},
    MediaAction{"browser-forward", "Browser Forward", 0x225},
    MediaAction{"browser-refresh", "Browser Refresh", 0x227},
    MediaAction{"browser-search", "Browser Search", 0x221},
    MediaAction{"browser-favorites", "Browser Favorites", 0x22a},
    MediaAction{"browser-home", "Browser Home", 0x223},
    MediaAction{"email", "E-mail", 0x18a},
    MediaAction{"media-player", "Media Player", 0x183},
    MediaAction{"previous-track", "Previous Track", 0x0b6},
    MediaAction{"next-track", "Next Track", 0x0b5},
    MediaAction{"play-pause", "Play/Pause", 0x0cd},
    MediaAction{"volume-up", "Volume Up", 0x0e9},
    MediaAction{"volume-down", "Volume Down", 0x0ea},
    MediaAction{"calculator", "Calculator", 0x192},
    MediaAction{"my-computer", "My Computer", 0x194},
    MediaAction{"sleep", "System Sleep", 0x082, true},
    MediaAction{"shutdown", "System Power Down", 0x081, true},
};

struct KeyboardKey {
  std::string_view name;
  u8 usage;
};

inline constexpr std::array kKeyboardKeys{
    KeyboardKey{"a", 0x04},       KeyboardKey{"b", 0x05},      KeyboardKey{"c", 0x06},         KeyboardKey{"d", 0x07},
    KeyboardKey{"e", 0x08},       KeyboardKey{"f", 0x09},      KeyboardKey{"g", 0x0a},         KeyboardKey{"h", 0x0b},
    KeyboardKey{"i", 0x0c},       KeyboardKey{"j", 0x0d},      KeyboardKey{"k", 0x0e},         KeyboardKey{"l", 0x0f},
    KeyboardKey{"m", 0x10},       KeyboardKey{"n", 0x11},      KeyboardKey{"o", 0x12},         KeyboardKey{"p", 0x13},
    KeyboardKey{"q", 0x14},       KeyboardKey{"r", 0x15},      KeyboardKey{"s", 0x16},         KeyboardKey{"t", 0x17},
    KeyboardKey{"u", 0x18},       KeyboardKey{"v", 0x19},      KeyboardKey{"w", 0x1a},         KeyboardKey{"x", 0x1b},
    KeyboardKey{"y", 0x1c},       KeyboardKey{"z", 0x1d},      KeyboardKey{"1", 0x1e},         KeyboardKey{"2", 0x1f},
    KeyboardKey{"3", 0x20},       KeyboardKey{"4", 0x21},      KeyboardKey{"5", 0x22},         KeyboardKey{"6", 0x23},
    KeyboardKey{"7", 0x24},       KeyboardKey{"8", 0x25},      KeyboardKey{"9", 0x26},         KeyboardKey{"0", 0x27},
    KeyboardKey{"enter", 0x28},   KeyboardKey{"escape", 0x29}, KeyboardKey{"backspace", 0x2a}, KeyboardKey{"tab", 0x2b},
    KeyboardKey{"space", 0x2c},   KeyboardKey{"minus", 0x2d},  KeyboardKey{"equal", 0x2e},
    KeyboardKey{"left-bracket", 0x2f}, KeyboardKey{"right-bracket", 0x30}, KeyboardKey{"backslash", 0x31},
    KeyboardKey{"non-us-hash", 0x32}, KeyboardKey{"semicolon", 0x33}, KeyboardKey{"apostrophe", 0x34},
    KeyboardKey{"grave-accent", 0x35}, KeyboardKey{"comma", 0x36}, KeyboardKey{"period", 0x37},
    KeyboardKey{"slash", 0x38}, KeyboardKey{"caps-lock", 0x39},
    KeyboardKey{"f1", 0x3a},      KeyboardKey{"f2", 0x3b},     KeyboardKey{"f3", 0x3c},
    KeyboardKey{"f4", 0x3d},      KeyboardKey{"f5", 0x3e},     KeyboardKey{"f6", 0x3f},        KeyboardKey{"f7", 0x40},
    KeyboardKey{"f8", 0x41},      KeyboardKey{"f9", 0x42},     KeyboardKey{"f10", 0x43},       KeyboardKey{"f11", 0x44},
    KeyboardKey{"f12", 0x45},     KeyboardKey{"print-screen", 0x46}, KeyboardKey{"scroll-lock", 0x47},
    KeyboardKey{"pause", 0x48},   KeyboardKey{"insert", 0x49}, KeyboardKey{"home", 0x4a},
    KeyboardKey{"page-up", 0x4b}, KeyboardKey{"delete", 0x4c}, KeyboardKey{"end", 0x4d},       KeyboardKey{"page-down", 0x4e},
    KeyboardKey{"right", 0x4f},   KeyboardKey{"left", 0x50},   KeyboardKey{"down", 0x51},      KeyboardKey{"up", 0x52},
    KeyboardKey{"num-lock", 0x53}, KeyboardKey{"keypad-slash", 0x54}, KeyboardKey{"keypad-asterisk", 0x55},
    KeyboardKey{"keypad-minus", 0x56}, KeyboardKey{"keypad-plus", 0x57}, KeyboardKey{"keypad-enter", 0x58},
    KeyboardKey{"keypad-1", 0x59}, KeyboardKey{"keypad-2", 0x5a}, KeyboardKey{"keypad-3", 0x5b},
    KeyboardKey{"keypad-4", 0x5c}, KeyboardKey{"keypad-5", 0x5d}, KeyboardKey{"keypad-6", 0x5e},
    KeyboardKey{"keypad-7", 0x5f}, KeyboardKey{"keypad-8", 0x60}, KeyboardKey{"keypad-9", 0x61},
    KeyboardKey{"keypad-0", 0x62}, KeyboardKey{"keypad-period", 0x63}, KeyboardKey{"non-us-backslash", 0x64},
    KeyboardKey{"application", 0x65}, KeyboardKey{"keypad-comma", 0x85},
    KeyboardKey{"international-1", 0x87}, KeyboardKey{"international-2", 0x88}, KeyboardKey{"international-3", 0x89},
    KeyboardKey{"international-4", 0x8a}, KeyboardKey{"international-5", 0x8b}, KeyboardKey{"lang-1", 0x90}, KeyboardKey{"lang-2", 0x91},
    KeyboardKey{"left-control", 0xe0}, KeyboardKey{"left-shift", 0xe1}, KeyboardKey{"left-alt", 0xe2}, KeyboardKey{"left-gui", 0xe3},
    KeyboardKey{"right-control", 0xe4}, KeyboardKey{"right-shift", 0xe5}, KeyboardKey{"right-alt", 0xe6}, KeyboardKey{"right-gui", 0xe7},
};

struct ButtonAction {
  ButtonActionKind kind;
  u8 value{};
};

struct ButtonActionWords {
  u16 press{};
  std::optional<u16> release;

  bool operator==(const ButtonActionWords&) const = default;
};

struct ButtonAssignment {
  ButtonActionWords words;
  std::string action;
  std::optional<u8> keyboardUsage;
  std::optional<ButtonCpiAction> cpiAction;
};

struct ButtonAssignments {
  bool customProfile;
  u8 tableIndex;
  std::array<ButtonAssignment, kButtonInputNames.size()> inputs;
};

struct ButtonProfileStatus {
  u8 enabledCount;
  u8 storedCount;
  u8 activeIndex;
};

[[nodiscard]] ButtonProfileStatus decodeButtonProfileStatus(std::span<const std::byte> record, bool custom, u8 activeIndex);
[[nodiscard]] std::vector<std::byte> makeButtonProfileCountRecord(std::span<const std::byte> record, u8 enabledCount);
[[nodiscard]] ButtonProfileStatus readButtonProfileStatus(const std::function<bool()>& cancelled = {});
[[nodiscard]] u8 saveButtonProfileCount(u8 enabledCount, const std::function<bool()>& cancelled = {});
[[nodiscard]] ButtonAssignments decodeButtonAssignments(std::span<const std::byte> record, bool custom, u8 tableIndex);
[[nodiscard]] std::optional<ButtonInput> decodeButtonProfileTrigger(std::span<const std::byte> record, bool custom);
[[nodiscard]] std::vector<std::byte> makeButtonProfileTriggerRecord(std::span<const std::byte> record, ButtonInput input);
[[nodiscard]] HidReport makeButtonProfileSelectionReport(std::span<const std::byte> record, u8 tableIndex);
// Checks that word 5 of a custom button record belongs to the programming mode.
void requireButtonProfileMode(std::span<const std::byte> record, FlashFormat format);
[[nodiscard]] std::vector<std::byte> makeButtonAssignmentRecord(
    std::span<const std::byte> record,
    u8 tableIndex,
    ButtonInput input,
    ButtonAction action,
    FlashFormat format = FlashFormat::keyProgramming);
[[nodiscard]] ButtonAssignments readButtonAssignments(std::optional<u8> tableIndex, const std::function<bool()>& cancelled = {});
[[nodiscard]] std::optional<ButtonInput> readButtonProfileTrigger(const std::function<bool()>& cancelled = {});
void saveButtonProfileTrigger(ButtonInput input, const std::function<bool()>& cancelled = {});
void selectButtonProfile(u8 tableIndex, const std::function<bool()>& cancelled = {});
void saveButtonAssignment(ButtonInput input, ButtonAction action, const std::function<bool()>& cancelled = {});

}  // namespace ob
