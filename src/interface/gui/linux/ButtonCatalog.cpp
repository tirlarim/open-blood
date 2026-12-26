#include "ButtonCatalog.h"
#include <QHash>
#include <QJsonArray>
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

// The Office Hot Keys and media actions from the service's buttons.catalog.
struct ServiceCatalog {
  QList<ButtonCommand> shortcuts;
  QList<ButtonCommand> mouseClickPresets;
  QList<ButtonCommand> media;
};

ServiceCatalog& serviceCatalog() {
  static ServiceCatalog catalog;
  return catalog;
}

const QList<ButtonCommand>& commandsIn(const QStringView category) {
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
    result.insert(u"sniper"_s, commands(u"sniper"_s, {{"1", "Sniper Rifle 1"},
                                                      {"2", "Sniper Rifle 2"},
                                                      {"3", "Sniper Rifle 3"},
                                                      {"4", "Sniper Rifle 4"},
                                                      {"5", "Sniper Rifle 5"},
                                                      {"6", "Sniper Rifle 6"}}));
    return result;
  }();
  static const QList<ButtonCommand> none;
  if (category == u"shortcuts") {
    return serviceCatalog().shortcuts;
  }
  if (category == u"media") {
    return serviceCatalog().media;
  }
  const auto found = catalog.find(category.toString());
  return found == catalog.end() ? none : *found;
}

// Click macros that the firmware stores with the office shortcuts.
const QList<ButtonCommand>& mouseClickPresets() { return serviceCatalog().mouseClickPresets; }

const ButtonCommand& cycleButtonPresets() {
  static const ButtonCommand command{u"cycle-button-presets"_s, u"Next button profile"_s, u"mouse"_s,
                                     u"Next button profile"_s};
  return command;
}

constexpr int kAllModifiers = 0x0F;

// Modifier names and titles in the order labels show them, as in Ctrl+Alt+Shift+Super+U.
constexpr std::array<std::pair<QStringView, QStringView>, 4> kModifierTitles{{
    {u"ctrl", u"Ctrl"},
    {u"alt", u"Alt"},
    {u"shift", u"Shift"},
    {u"gui", u"Super"},
}};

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

ButtonAssignment ButtonAssignment::keyboard(const int usage, const int modifiers) {
  ButtonAssignment assignment;
  assignment.kind_ = Kind::keyboard;
  assignment.usage_ = usage;
  assignment.modifiers_ = modifiers & kAllModifiers;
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
    const int modifiers = keyboardModifiers(value.value(u"modifiers"_s).toStringList());
    return usage > 0 && usage <= 0xFF ? std::optional(keyboard(usage, modifiers)) : std::nullopt;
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
      return {{u"kind"_s, u"keyboard"_s},
              {u"usage"_s, usage_},
              {u"modifiers"_s, keyboardModifierList(modifiers_)},
              {u"category"_s, category()}};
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
    case Kind::keyboard: {
      QStringList parts;
      for (const auto& [name, title] : kModifierTitles) {
        if ((modifiers_ & keyboardModifiers(QStringList{name.toString()})) != 0) {
          parts.append(title.toString());
        }
      }
      parts.append(keyLabel(usage_));
      return parts.join(u'+');
    }
    case Kind::command:
      return command_.label;
    case Kind::presetCycle:
      return u"Next profile"_s;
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
    case Kind::keyboard: {
      if (modifiers_ == 0) {
        return QJsonObject{{u"kind"_s, u"keyboard"_s}, {u"usage"_s, usage_}};
      }
      // A modifier key is assigned alone; the firmware has no combination of modifiers only.
      if (isModifierUsage(usage_)) {
        return std::nullopt;
      }
      return QJsonObject{{u"kind"_s, u"keyboard"_s},
                         {u"usage"_s, usage_},
                         {u"modifiers"_s, QJsonArray::fromStringList(keyboardModifierList(modifiers_))}};
    }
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
    return ButtonAssignment::command(commandsIn(u"sensitivity").at(0));
  }
  if (input == u"n") {
    return ButtonAssignment::command(commandsIn(u"sensitivity").at(1));
  }
  for (const auto& command : commandsIn(u"mouse")) {
    if (command.id == input) {
      return ButtonAssignment::command(command);
    }
  }
  return ButtonAssignment::unassigned();
}

void setButtonCatalog(const QJsonObject& catalog) {
  ServiceCatalog result;
  for (const auto value : catalog[u"office"].toArray()) {
    const auto action = value.toObject();
    const auto mouse = action[u"menu"].toString() == u"mouse";
    const auto label = action[u"label"].toString();
    const ButtonCommand command{action[u"name"].toString(), label, mouse ? u"mouse"_s : u"shortcuts"_s, label};
    (mouse ? result.mouseClickPresets : result.shortcuts).append(command);
  }
  for (const auto value : catalog[u"media"].toArray()) {
    const auto action = value.toObject();
    const auto label = action[u"label"].toString();
    result.media.append(ButtonCommand{action[u"name"].toString(), label, u"media"_s, label});
  }
  serviceCatalog() = std::move(result);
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
  for (const auto& command : commandsIn(u"sensitivity")) {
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

const QStringList& keyboardModifierNames() {
  static const QStringList names{u"ctrl"_s, u"shift"_s, u"alt"_s, u"gui"_s};
  return names;
}

int keyboardModifiers(const QStringList& names) {
  int modifiers = 0;
  for (qsizetype bit = 0; bit < keyboardModifierNames().size(); ++bit) {
    if (names.contains(keyboardModifierNames().at(bit))) {
      modifiers |= 1 << bit;
    }
  }
  return modifiers;
}

QStringList keyboardModifierList(const int modifiers) {
  QStringList names;
  for (qsizetype bit = 0; bit < keyboardModifierNames().size(); ++bit) {
    if ((modifiers & (1 << bit)) != 0) {
      names.append(keyboardModifierNames().at(bit));
    }
  }
  return names;
}

int keyboardModifiers(const Qt::KeyboardModifiers modifiers) {
  QStringList names;
  if (modifiers.testFlag(Qt::ControlModifier)) {
    names.append(u"ctrl"_s);
  }
  if (modifiers.testFlag(Qt::ShiftModifier)) {
    names.append(u"shift"_s);
  }
  if (modifiers.testFlag(Qt::AltModifier)) {
    names.append(u"alt"_s);
  }
  // Qt reports Super as Meta on Linux.
  if (modifiers.testFlag(Qt::MetaModifier)) {
    names.append(u"gui"_s);
  }
  return keyboardModifiers(names);
}

QVariantList keyboardModifierChoices() {
  QVariantList choices;
  for (const auto& [name, title] : kModifierTitles) {
    choices.append(QVariantMap{{u"name"_s, name.toString()}, {u"title"_s, title.toString()}});
  }
  return choices;
}

QVariantList specialKeys() {
  QVariantList keys;
  for (const int usage : {0x46, 0x47, 0x48, 0x49, 0x65, 0xE3, 0xE7}) {
    keys.append(QVariantMap{{u"usage"_s, usage}, {u"title"_s, keyLabel(usage)}});
  }
  return keys;
}

}  // namespace ob::gui
