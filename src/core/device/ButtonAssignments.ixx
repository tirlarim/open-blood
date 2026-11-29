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

// WorkShop's Keyboard dialog offers the left Ctrl, Shift, Alt, and Windows (GUI) modifiers,
// stored as the bits of the HID modifier byte.
inline constexpr std::array<std::string_view, 4> kKeyboardModifierNames{"ctrl", "shift", "alt", "gui"};
inline constexpr u8 kKeyboardModifierMask = 0x0f;

struct ButtonAction {
  ButtonActionKind kind;
  u8 value{};
  // Keyboard actions only: modifiers held around the key, in kKeyboardModifierNames bit order.
  u8 modifiers{};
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
  // Modifiers that keyboardUsage is combined with.
  u8 keyboardModifiers{};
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
