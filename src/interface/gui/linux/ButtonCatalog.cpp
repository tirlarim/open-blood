#include "ButtonCatalog.h"
#include <QHash>
#include <algorithm>
#include <array>
#include <utility>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

using Entry = std::pair<const char*, const char*>;

QList<ButtonCommand> commands(const QString& category, std::initializer_list<Entry> entries) {
  QList<ButtonCommand> result;
  for (const auto& [id, label] : entries) {
    result.append({QString::fromLatin1(id), QString::fromUtf8(label), category, QString::fromUtf8(label)});
  }
  return result;
}

const QList<ButtonCommand>& commandsIn(const QString& category) {
  static const QHash<QString, QList<ButtonCommand>> catalog = [] {
    QHash<QString, QList<ButtonCommand>> result;
    result.insert(u"mouse"_s, commands(u"mouse"_s, {{"left", "Left click"},
                                                    {"right", "Right click"},
                                                    {"middle", "Middle click"},
                                                    {"back", "Back"},
                                                    {"forward", "Forward"},
                                                    {"scroll-up", "Scroll up"},
                                                    {"scroll-down", "Scroll down"}}));
    result.insert(u"sensitivity"_s, {
        {u"up"_s, u"CPI Up"_s, u"sensitivity"_s, u"Next CPI preset"_s},
        {u"down"_s, u"CPI Down"_s, u"sensitivity"_s, u"Previous CPI preset"_s},
        {u"cycle"_s, u"Cycle CPI presets"_s, u"sensitivity"_s, u"Cycle CPI presets"_s},
    });
    result.insert(u"shortcuts"_s, commands(u"shortcuts"_s, {{"cut", "Cut (Ctrl+X)"},
                                                            {"copy", "Copy (Ctrl+C)"},
                                                            {"paste", "Paste (Ctrl+V)"},
                                                            {"delete", "Delete"},
                                                            {"search", "Find (Ctrl+F)"},
                                                            {"select-all", "Select all (Ctrl+A)"},
                                                            {"undo", "Undo (Ctrl+Z)"},
                                                            {"redo", "Redo (Ctrl+Y)"},
                                                            {"new-file", "New file (Ctrl+N)"},
                                                            {"open-file", "Open file (Ctrl+O)"},
                                                            {"save-file", "Save file (Ctrl+S)"},
                                                            {"print", "Print (Ctrl+P)"},
                                                            {"all-minimum", "Minimize all (Super+M)"}}));
    result.insert(u"media"_s, commands(u"media"_s, {{"play-pause", "Play / pause"},
                                                    {"previous-track", "Previous track"},
                                                    {"next-track", "Next track"},
                                                    {"playback-stop", "Stop playback"},
                                                    {"mute", "Mute"},
                                                    {"volume-up", "Volume up"},
                                                    {"volume-down", "Volume down"},
                                                    {"browser-back", "Browser back"},
                                                    {"browser-forward", "Browser forward"},
                                                    {"browser-stop", "Stop loading"},
                                                    {"browser-refresh", "Refresh page"},
                                                    {"browser-search", "Browser search"},
                                                    {"browser-favorites", "Browser favorites"},
                                                    {"browser-home", "Browser home"},
                                                    {"email", "Email"},
                                                    {"media-player", "Media player"},
                                                    {"calculator", "Calculator"},
                                                    {"my-computer", "My Computer"},
                                                    {"sleep", "System sleep"},
                                                    {"shutdown", "System power down"}}));
    result.insert(u"sniper"_s, commands(u"sniper"_s, {{"1", "Sniper Rifle 1"},
                                                      {"2", "Sniper Rifle 2"},
                                                      {"3", "Sniper Rifle 3"},
                                                      {"4", "Sniper Rifle 4"},
                                                      {"5", "Sniper Rifle 5"},
                                                      {"6", "Sniper Rifle 6"}}));
    return result;
  }();
  static const QList<ButtonCommand> none;
  const auto found = catalog.find(category);
  return found == catalog.end() ? none : *found;
}

// Click macros that the firmware stores with the office shortcuts.
const QList<ButtonCommand>& mouseClickPresets() {
  static const auto presets =
      commands(u"mouse"_s, {{"double-click", "Double click"}, {"triple-click", "Triple click"}, {"triple-fire", "Triple Fire"}});
  return presets;
}

const ButtonCommand& cycleButtonPresets() {
  static const ButtonCommand command{u"cycle-button-presets"_s, u"Cycle button presets"_s, u"mouse"_s,
                                     u"Cycle button presets"_s};
  return command;
}

const QStringList kAllCategories{u"keyboard"_s, u"mouse"_s,  u"sensitivity"_s, u"shortcuts"_s,
                                 u"media"_s,    u"sniper"_s, u"none"_s};

struct Key {
  int evdev;
  int usage;
  const char* title;
};

// Linux evdev key codes (linux/input-event-codes.h) and their HID usages. Titles follow
// the US layout.
constexpr std::array kKeys{
    Key{30, 0x04, "A"}, Key{48, 0x05, "B"}, Key{46, 0x06, "C"}, Key{32, 0x07, "D"}, Key{18, 0x08, "E"},
    Key{33, 0x09, "F"}, Key{34, 0x0A, "G"}, Key{35, 0x0B, "H"}, Key{23, 0x0C, "I"}, Key{36, 0x0D, "J"},
    Key{37, 0x0E, "K"}, Key{38, 0x0F, "L"}, Key{50, 0x10, "M"}, Key{49, 0x11, "N"}, Key{24, 0x12, "O"},
    Key{25, 0x13, "P"}, Key{16, 0x14, "Q"}, Key{19, 0x15, "R"}, Key{31, 0x16, "S"}, Key{20, 0x17, "T"},
    Key{22, 0x18, "U"}, Key{47, 0x19, "V"}, Key{17, 0x1A, "W"}, Key{45, 0x1B, "X"}, Key{21, 0x1C, "Y"},
    Key{44, 0x1D, "Z"}, Key{2, 0x1E, "1"}, Key{3, 0x1F, "2"}, Key{4, 0x20, "3"}, Key{5, 0x21, "4"},
    Key{6, 0x22, "5"}, Key{7, 0x23, "6"}, Key{8, 0x24, "7"}, Key{9, 0x25, "8"}, Key{10, 0x26, "9"},
    Key{11, 0x27, "0"}, Key{28, 0x28, "Enter"}, Key{1, 0x29, "Escape"}, Key{14, 0x2A, "Backspace"},
    Key{15, 0x2B, "Tab"}, Key{57, 0x2C, "Space"}, Key{12, 0x2D, "-"}, Key{13, 0x2E, "="}, Key{26, 0x2F, "["},
    Key{27, 0x30, "]"}, Key{43, 0x31, "\\"}, Key{39, 0x33, ";"}, Key{40, 0x34, "'"}, Key{41, 0x35, "`"},
    Key{51, 0x36, ","}, Key{52, 0x37, "."}, Key{53, 0x38, "/"}, Key{58, 0x39, "Caps Lock"}, Key{59, 0x3A, "F1"},
    Key{60, 0x3B, "F2"}, Key{61, 0x3C, "F3"}, Key{62, 0x3D, "F4"}, Key{63, 0x3E, "F5"}, Key{64, 0x3F, "F6"},
    Key{65, 0x40, "F7"}, Key{66, 0x41, "F8"}, Key{67, 0x42, "F9"}, Key{68, 0x43, "F10"}, Key{87, 0x44, "F11"},
    Key{88, 0x45, "F12"}, Key{99, 0x46, "Print Screen"}, Key{70, 0x47, "Scroll Lock"}, Key{119, 0x48, "Pause"},
    Key{110, 0x49, "Insert"}, Key{102, 0x4A, "Home"}, Key{104, 0x4B, "Page Up"}, Key{111, 0x4C, "Delete"},
    Key{107, 0x4D, "End"}, Key{109, 0x4E, "Page Down"}, Key{106, 0x4F, "Right Arrow"}, Key{105, 0x50, "Left Arrow"},
    Key{108, 0x51, "Down Arrow"}, Key{103, 0x52, "Up Arrow"}, Key{69, 0x53, "Num Lock"}, Key{98, 0x54, "Keypad /"},
    Key{55, 0x55, "Keypad *"}, Key{74, 0x56, "Keypad −"}, Key{78, 0x57, "Keypad +"}, Key{96, 0x58, "Keypad Enter"},
    Key{79, 0x59, "Keypad 1"}, Key{80, 0x5A, "Keypad 2"}, Key{81, 0x5B, "Keypad 3"}, Key{75, 0x5C, "Keypad 4"},
    Key{76, 0x5D, "Keypad 5"}, Key{77, 0x5E, "Keypad 6"}, Key{71, 0x5F, "Keypad 7"}, Key{72, 0x60, "Keypad 8"},
    Key{73, 0x61, "Keypad 9"}, Key{82, 0x62, "Keypad 0"}, Key{83, 0x63, "Keypad ."}, Key{86, 0x64, "ISO \\"},
    Key{127, 0x65, "Menu"}, Key{121, 0x85, "Keypad ,"}, Key{89, 0x87, "Ro"}, Key{93, 0x88, "Kana"},
    Key{124, 0x89, "¥"}, Key{122, 0x90, "Hangul"}, Key{123, 0x91, "Hanja"}, Key{29, 0xE0, "Left Ctrl"},
    Key{42, 0xE1, "Left Shift"}, Key{56, 0xE2, "Left Alt"}, Key{125, 0xE3, "Left Super"}, Key{97, 0xE4, "Right Ctrl"},
    Key{54, 0xE5, "Right Shift"}, Key{100, 0xE6, "Right Alt"}, Key{126, 0xE7, "Right Super"},
};

}  // namespace

ButtonAssignment ButtonAssignment::keyboard(const int usage) {
  ButtonAssignment assignment;
  assignment.kind_ = Kind::keyboard;
  assignment.usage_ = usage;
  return assignment;
}

ButtonAssignment ButtonAssignment::command(const ButtonCommand& command) {
  if (command == cycleButtonPresets()) {
    return presetCycle();
  }
  ButtonAssignment assignment;
  assignment.kind_ = Kind::command;
  assignment.command_ = command;
  return assignment;
}

ButtonAssignment ButtonAssignment::presetCycle() {
  ButtonAssignment assignment;
  assignment.kind_ = Kind::presetCycle;
  return assignment;
}

ButtonAssignment ButtonAssignment::unassigned() { return {}; }

ButtonAssignment ButtonAssignment::stored(const QString& label) {
  ButtonAssignment assignment;
  assignment.kind_ = Kind::stored;
  assignment.stored_ = label;
  return assignment;
}

std::optional<ButtonAssignment> ButtonAssignment::fromVariant(const QVariantMap& value) {
  const auto kind = value.value(u"kind"_s).toString();
  if (kind == u"keyboard") {
    const int usage = value.value(u"usage"_s).toInt();
    return usage > 0 && usage <= 0xFF ? std::optional(keyboard(usage)) : std::nullopt;
  }
  if (kind == u"none") {
    return unassigned();
  }
  if (kind == u"presetCycle") {
    return presetCycle();
  }
  if (kind == u"command") {
    const auto category = value.value(u"category"_s).toString();
    const auto id = value.value(u"id"_s).toString();
    for (const auto* list : {&commandsIn(category), &mouseClickPresets()}) {
      for (const auto& command : *list) {
        if (command.category == category && command.id == id) {
          return ButtonAssignment::command(command);
        }
      }
    }
    if (cycleButtonPresets().id == id) {
      return presetCycle();
    }
  }
  return std::nullopt;
}

QVariantMap ButtonAssignment::toVariant() const {
  switch (kind_) {
    case Kind::keyboard:
      return {{u"kind"_s, u"keyboard"_s}, {u"usage"_s, usage_}, {u"category"_s, category()}};
    case Kind::command:
      return {{u"kind"_s, u"command"_s}, {u"category"_s, command_.category}, {u"id"_s, command_.id}};
    case Kind::presetCycle:
      return {{u"kind"_s, u"presetCycle"_s}, {u"category"_s, category()}, {u"id"_s, cycleButtonPresets().id}};
    case Kind::unassigned:
      return {{u"kind"_s, u"none"_s}, {u"category"_s, category()}};
    case Kind::stored:
      return {{u"kind"_s, u"stored"_s}, {u"category"_s, category()}, {u"label"_s, stored_}};
  }
  return {};
}

QString ButtonAssignment::category() const {
  switch (kind_) {
    case Kind::keyboard:
      return u"keyboard"_s;
    case Kind::command:
      return command_.category;
    case Kind::unassigned:
      return u"none"_s;
    case Kind::presetCycle:
    case Kind::stored:
      return u"mouse"_s;
  }
  return {};
}

QString ButtonAssignment::label() const {
  switch (kind_) {
    case Kind::keyboard:
      return keyLabel(usage_);
    case Kind::command:
      return command_.label;
    case Kind::presetCycle:
      return u"Preset cycle"_s;
    case Kind::unassigned:
      return u"No action"_s;
    case Kind::stored:
      return stored_;
  }
  return {};
}

std::optional<QJsonObject> ButtonAssignment::wireAction() const {
  switch (kind_) {
    case Kind::unassigned:
      return QJsonObject{{u"kind"_s, u"none"_s}};
    case Kind::keyboard:
      return QJsonObject{{u"kind"_s, u"keyboard"_s}, {u"usage"_s, usage_}};
    case Kind::command: {
      const auto& category = command_.category;
      if (category == u"mouse" && command_.id.startsWith(u"scroll-")) {
        return QJsonObject{{u"kind"_s, u"scroll"_s}, {u"name"_s, command_.id.mid(7)}};
      }
      if (mouseClickPresets().contains(command_) || category == u"shortcuts") {
        return QJsonObject{{u"kind"_s, u"office"_s}, {u"name"_s, command_.id}};
      }
      if (category == u"mouse") {
        return QJsonObject{{u"kind"_s, u"mouse"_s}, {u"name"_s, command_.id}};
      }
      if (category == u"sensitivity") {
        return QJsonObject{{u"kind"_s, u"cpi"_s}, {u"name"_s, command_.id}};
      }
      if (category == u"media") {
        return QJsonObject{{u"kind"_s, u"media"_s}, {u"name"_s, command_.id}};
      }
      if (category == u"sniper") {
        return QJsonObject{{u"kind"_s, u"sniper"_s}, {u"preset"_s, command_.id.toInt()}};
      }
      return std::nullopt;
    }
    case Kind::presetCycle:
    case Kind::stored:
      return std::nullopt;
  }
  return std::nullopt;
}

const QList<ButtonInput>& buttonInputs() {
  static const QList<ButtonInput> inputs{
      {u"left"_s, u"Left click"_s},   {u"right"_s, u"Right click"_s},     {u"middle"_s, u"Middle click"_s},
      {u"back"_s, u"Back"_s},         {u"forward"_s, u"Forward"_s},       {u"scroll-up"_s, u"Scroll up"_s},
      {u"scroll-down"_s, u"Scroll down"_s}, {u"1"_s, u"1"_s},           {u"n"_s, u"N"_s},
      {u"3"_s, u"3"_s},
  };
  return inputs;
}

std::optional<ButtonInput> buttonInput(const QString& id) {
  for (const auto& input : buttonInputs()) {
    if (input.id == id) {
      return input;
    }
  }
  return std::nullopt;
}

bool canCyclePresets(const QString& input) {
  static const QStringList choices{u"middle"_s, u"back"_s, u"forward"_s, u"1"_s, u"n"_s, u"3"_s};
  return choices.contains(input);
}

bool canEditInput(const QString& input, const int preset) { return input != u"left" || preset != 1; }

ButtonAssignment defaultAssignment(const QString& input) {
  if (input == u"1") {
    return ButtonAssignment::command(commandsIn(u"sensitivity"_s).at(0));
  }
  if (input == u"n") {
    return ButtonAssignment::command(commandsIn(u"sensitivity"_s).at(1));
  }
  for (const auto& command : commandsIn(u"mouse"_s)) {
    if (command.id == input) {
      return ButtonAssignment::command(command);
    }
  }
  return ButtonAssignment::unassigned();
}

QString categoryTitle(const QString& category) {
  static const QHash<QString, QString> titles{
      {u"keyboard"_s, u"Keyboard"_s},  {u"mouse"_s, u"Mouse"_s},          {u"sensitivity"_s, u"Sensitivity"_s},
      {u"shortcuts"_s, u"Shortcuts"_s}, {u"media"_s, u"Media"_s},         {u"sniper"_s, u"Sniper presets"_s},
      {u"none"_s, u"No action"_s},
  };
  return titles.value(category, category);
}

QStringList inputCategories(const QString& input) {
  if (input == u"right") {
    return {u"keyboard"_s, u"mouse"_s, u"sniper"_s, u"none"_s};
  }
  if (input == u"middle") {
    return {u"keyboard"_s, u"mouse"_s, u"shortcuts"_s, u"media"_s, u"none"_s};
  }
  if (input == u"scroll-up" || input == u"scroll-down") {
    return {u"keyboard"_s, u"mouse"_s, u"none"_s};
  }
  if (input == u"back" || input == u"forward") {
    return kAllCategories;
  }
  auto categories = kAllCategories;
  categories.removeAll(u"sniper"_s);
  return categories;
}

QList<ButtonCommand> categoryCommands(const QString& input, const QString& category, const bool allowsPresetCycle) {
  auto result = commandsIn(category);
  if (category == u"mouse") {
    if (allowsPresetCycle && canCyclePresets(input)) {
      result.prepend(cycleButtonPresets());
    }
    if (inputCategories(input).contains(u"shortcuts"_s)) {
      result += mouseClickPresets();
    }
  }
  return result;
}

std::optional<ButtonCommand> sensitivityCommand(const QString& id) {
  for (const auto& command : commandsIn(u"sensitivity"_s)) {
    if (command.id == id) {
      return command;
    }
  }
  return std::nullopt;
}

QString keyLabel(const int usage) {
  const auto key = std::ranges::find(kKeys, usage, &Key::usage);
  if (key != kKeys.end()) {
    return QString::fromUtf8(key->title);
  }
  return u"Key 0x%1"_s.arg(QString::number(usage, 16).toUpper().rightJustified(2, u'0'));
}

int usageForEvdevKey(const int code) {
  const auto key = std::ranges::find(kKeys, code, &Key::evdev);
  return key == kKeys.end() ? 0 : key->usage;
}

bool isModifierUsage(const int usage) { return usage >= 0xE0 && usage <= 0xE7; }

QVariantList specialKeys() {
  QVariantList keys;
  for (const int usage : {0x46, 0x47, 0x48, 0x49, 0x65, 0xE3, 0xE7}) {
    keys.append(QVariantMap{{u"usage"_s, usage}, {u"title"_s, keyLabel(usage)}});
  }
  return keys;
}

}  // namespace ob::gui
