#pragma once

#include "Config.hpp"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ob {

enum class ButtonInput : u8 { left, right, middle, back, forward, top1, topN, top3, scrollUp, scrollDown };
enum class ButtonActionKind : u8 { keyboard, mouse, cpi, scroll, unassigned, office, media };
enum class ButtonCpiAction : u8 { up, down, cycle, hold };
enum class OfficeAction : u8 {
  copy, paste, deleteKey, doubleClick, tripleClick, cut, search, selectAll, undo, redo, newFile, openFile, saveFile, print
};

inline constexpr std::array<std::string_view, 10>
    kButtonInputNames{"left", "right", "middle", "back", "forward", "1", "n", "3", "scroll-up", "scroll-down"};
inline constexpr std::array<std::string_view, 5> kMouseActionNames{"left", "right", "middle", "back", "forward"};
inline constexpr std::array<std::string_view, 4> kButtonCpiActionNames{"up", "down", "cycle", "hold"};
inline constexpr std::array<std::string_view, 2> kButtonDirectionNames{"up", "down"};
inline constexpr std::array<std::string_view, 14> kOfficeActionNames{
    "copy", "paste", "delete", "double-click", "triple-click", "cut", "search", "select-all", "undo", "redo", "new-file", "open-file",
    "save-file", "print"};

struct MediaAction {
  std::string_view argument;
  std::string_view label;
  u16 usage;
};

inline constexpr std::array kMediaActions{
    MediaAction{"mute", "Mute", 0x0e2},
    MediaAction{"playback-stop", "Playback Stop", 0x0b7},
    MediaAction{"browser-stop", "Browser Stop", 0x226},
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
    KeyboardKey{"space", 0x2c},   KeyboardKey{"f1", 0x3a},     KeyboardKey{"f2", 0x3b},        KeyboardKey{"f3", 0x3c},
    KeyboardKey{"f4", 0x3d},      KeyboardKey{"f5", 0x3e},     KeyboardKey{"f6", 0x3f},        KeyboardKey{"f7", 0x40},
    KeyboardKey{"f8", 0x41},      KeyboardKey{"f9", 0x42},     KeyboardKey{"f10", 0x43},       KeyboardKey{"f11", 0x44},
    KeyboardKey{"f12", 0x45},     KeyboardKey{"pause", 0x48},  KeyboardKey{"insert", 0x49},    KeyboardKey{"home", 0x4a},
    KeyboardKey{"page-up", 0x4b}, KeyboardKey{"delete", 0x4c}, KeyboardKey{"end", 0x4d},       KeyboardKey{"page-down", 0x4e},
    KeyboardKey{"right", 0x4f},   KeyboardKey{"left", 0x50},   KeyboardKey{"down", 0x51},      KeyboardKey{"up", 0x52}};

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
};

struct ButtonAssignments {
  bool customProfile;
  u8 tableIndex;
  std::array<ButtonAssignment, kButtonInputNames.size()> inputs;
};

[[nodiscard]] ButtonAssignments decodeButtonAssignments(std::span<const std::byte> record, bool custom, u8 tableIndex);
[[nodiscard]] std::vector<std::byte>
makeButtonAssignmentRecord(std::span<const std::byte> record, u8 tableIndex, ButtonInput input, ButtonAction action);
[[nodiscard]] ButtonAssignments readButtonAssignments(std::optional<u8> tableIndex, const std::function<bool()>& cancelled = {});
void saveButtonAssignment(ButtonInput input, ButtonAction action, const std::function<bool()>& cancelled = {});

}  // namespace ob
