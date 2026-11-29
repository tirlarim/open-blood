module;

#include <fmt/format.h>

module ob;

namespace ob {
namespace {

struct ButtonTable {
  usize directory;
  usize start;
  usize words;
};

u16 word(const std::span<const std::byte> record, const usize index) {
  if (index >= record.size() / kFlashWordSize) {
    throw DeviceError("Button profile word 0x{:04x} is out of range.", index);
  }
  return littleEndianWord(record, index * kFlashWordSize);
}

bool isWheel(const ButtonInput input) {
  return input == ButtonInput::scrollUp || input == ButtonInput::scrollDown;
}

usize inputOffset(const ButtonInput input) {
  constexpr std::array<usize, kButtonInputNames.size()> offsets{0, 2, 4, 6, 8, 16, 18, 20, 1, 0};
  return offsets.at(std::to_underlying(input));
}

u8 buttonProfileCount(const std::span<const std::byte> record, const bool custom) {
  const auto count = custom ? (word(record, kButtonTableLimitWord) >> 8u) + 1 : 1;
  if (std::cmp_greater(count, kButtonProfileLimit)) {
    throw DeviceError("Unrecognized button profile count.");
  }
  return static_cast<u8>(count);
}

usize profileDirectory(const std::span<const std::byte> record, const usize headerWord) {
  return word(record, headerWord) & kButtonPointerMask;
}

ButtonTable buttonTable(const std::span<const std::byte> record, const u8 count, const u8 index, const bool wheel) {
  const auto total = record.size() / kFlashWordSize;
  const auto directory = profileDirectory(record, wheel ? kWheelDirectoryWord : kButtonDirectoryWord);
  if (index >= count || directory < kButtonProfileHeaderSize / kFlashWordSize || directory + count > total) {
    throw DeviceError("Unrecognized button profile table directory.");
  }
  const auto start = static_cast<usize>(word(record, directory + index) & kButtonPointerMask);
  const auto words = wheel ? kWheelTableWords : kButtonTableWords;
  if (start < kButtonProfileHeaderSize / kFlashWordSize || start + words > total ||
      (start < directory + count && directory < start + words)) {
    throw DeviceError("Unrecognized button profile table location.");
  }
  return {directory, start, words};
}

std::optional<u8> storedButtonProfileCount(const std::span<const std::byte> record, const u8 enabledCount) {
  const auto buttons = profileDirectory(record, kButtonDirectoryWord);
  const auto wheels = profileDirectory(record, kWheelDirectoryWord);
  const auto auxiliary = profileDirectory(record, kButtonAuxiliaryDirectoryWord);
  const auto footer = word(record, kButtonProfileLastSectionWord);
  constexpr auto wordsPerProfile = 1 + kWheelTableWords;
  if (buttons < kButtonProfileHeaderSize / kFlashWordSize || wheels <= buttons || (wheels - buttons) % wordsPerProfile != 0) {
    return std::nullopt;
  }
  // WorkShop places the button pointers and the original two-word wheel tables before the wheel directory.
  const auto slots = (wheels - buttons) / wordsPerProfile;
  if (slots < enabledCount || slots > kButtonProfileLimit || auxiliary < wheels + slots || auxiliary + slots > footer) {
    return std::nullopt;
  }
  for (usize index = 0; index < slots; ++index) {
    const auto button = profileDirectory(record, buttons + index);
    const auto wheel = profileDirectory(record, wheels + index);
    const auto extra = profileDirectory(record, auxiliary + index);
    const auto originalWheel = buttons + slots + index * kWheelTableWords;
    // An assignment edit may append a private table beyond the original directories.
    if (button < kButtonProfileHeaderSize / kFlashWordSize || button + kButtonTableWords > footer ||
        (button + kButtonTableWords > buttons && button < auxiliary + slots) ||
        (wheel != originalWheel && (wheel < auxiliary + slots || wheel + kWheelTableWords > footer)) || extra < wheels + slots ||
        extra >= auxiliary) {
      return std::nullopt;
    }
  }
  return static_cast<u8>(slots);
}

ButtonActionWords readAction(const std::span<const std::byte> record, const ButtonTable& table, const ButtonInput input) {
  const auto offset = table.start + inputOffset(input);
  return {word(record, offset), isWheel(input) ? std::nullopt : std::optional{word(record, offset + 1)}};
}

constexpr ButtonActionWords kProfileTriggerAction{kButtonProfileSwitch, kButtonNoAction};

std::optional<ButtonInput> readTableTrigger(const std::span<const std::byte> record, const ButtonTable& table) {
  std::optional<ButtonInput> trigger;
  for (u8 slot = 0; slot < std::to_underlying(ButtonInput::scrollUp); ++slot) {
    const auto input = static_cast<ButtonInput>(slot);
    const auto action = readAction(record, table, input);
    if (action.press == kButtonProfileSwitch) {
      if (trigger || action != kProfileTriggerAction ||
          std::ranges::find(kButtonProfileTriggerInputs, input) == kButtonProfileTriggerInputs.end()) {
        throw DeviceError("Unrecognized mouse trigger for button profile switching.");
      }
      trigger = input;
    }
  }
  return trigger;
}

void verifyButtonProfile(const std::span<const std::byte> record, const bool custom) {
  if (custom) {
    verifyCustomButtonProfile(record);
  } else if (word(record, 0) != kFlashProfileMarker || word(record, 1) != kFlashProfileMarker) {
    throw DeviceError("Unrecognized factory button profile header.");
  }
}

std::string keyboardName(const u8 usage) {
  const auto* key = bundledButtonCatalog().keyboardKey(usage);
  return key ? fmt::format("Keyboard {}", key->name) : fmt::format("Keyboard usage 0x{:02x}", usage);
}

std::optional<u8> keyboardUsage(const u16 press, const u16 release) {
  const auto value = static_cast<u8>(press & 0xffu);
  if ((press & 0xff00u) == kKeyboardPress && release == (kKeyboardRelease | value)) {
    return value;
  }
  if ((press & 0xff00u) == kKeyboardModifierPress && release == (kKeyboardModifierRelease | value) &&
      std::has_single_bit(value)) {
    return static_cast<u8>(kFirstKeyboardModifier + std::countr_zero(value));
  }
  return std::nullopt;
}

std::optional<u8> decodeKeyboardUsage(const std::span<const std::byte> record, const ButtonActionWords& words) {
  const auto [press, release] = words;
  if (release) {
    return keyboardUsage(press, *release);
  }
  if ((press & kButtonSequenceFlag) == kButtonSequenceFlag) {
    const usize start = press & kButtonPointerMask;
    if (start + 4 <= record.size() / kFlashWordSize && word(record, start + 1) == kWheelKeyDelay &&
        word(record, start + 3) == kButtonSequenceEnd) {
      return keyboardUsage(word(record, start), word(record, start + 2));
    }
  }
  return std::nullopt;
}

struct KeyboardShortcut {
  u8 usage;
  u8 modifiers;
};

bool isModifierUsage(const u8 usage) {
  return usage >= kFirstKeyboardModifier && usage <= kLastKeyboardModifier;
}

std::string keyboardShortcutName(const KeyboardShortcut& shortcut) {
  std::string name = "Keyboard ";
  for (usize bit = 0; bit < kKeyboardModifierNames.size(); ++bit) {
    if ((shortcut.modifiers & (1u << bit)) != 0) {
      name += fmt::format("{}+", kKeyboardModifierNames[bit]);
    }
  }
  const auto* key = bundledButtonCatalog().keyboardKey(shortcut.usage);
  return key ? name + std::string{key->name} : fmt::format("{}usage 0x{:02x}", name, shortcut.usage);
}

// WorkShop presses each modifier in bit order, then the key; it releases the key, then the
// modifiers in reverse order. A wheel direction stores the press, a delay, and the release
// in one sequence.
std::vector<u16> keyboardShortcutPress(const KeyboardShortcut& shortcut) {
  std::vector<u16> words;
  for (u8 bit = 0; bit < 8; ++bit) {
    if ((shortcut.modifiers & (1u << bit)) != 0) {
      words.push_back(static_cast<u16>(kKeyboardModifierPress | (1u << bit)));
    }
  }
  words.push_back(static_cast<u16>(kKeyboardPress | shortcut.usage));
  return words;
}

std::vector<u16> keyboardShortcutRelease(const KeyboardShortcut& shortcut) {
  std::vector<u16> words{static_cast<u16>(kKeyboardRelease | shortcut.usage)};
  for (u8 bit = 8; bit-- > 0;) {
    if ((shortcut.modifiers & (1u << bit)) != 0) {
      words.push_back(static_cast<u16>(kKeyboardModifierRelease | (1u << bit)));
    }
  }
  return words;
}

// Reads the words of a stored sequence up to, but excluding, its end marker.
std::optional<std::vector<u16>> readSequence(const std::span<const std::byte> record, const u16 reference) {
  constexpr usize kLongestShortcut = 2 * (kKeyboardModifierNames.size() + 1) + 1;
  if ((reference & kButtonSequenceFlag) != kButtonSequenceFlag) {
    return std::nullopt;
  }
  const usize start = reference & kButtonPointerMask;
  const auto total = record.size() / kFlashWordSize;
  std::vector<u16> words;
  for (auto index = start; index < total && words.size() <= kLongestShortcut; ++index) {
    const auto value = word(record, index);
    if (value == kButtonSequenceEnd) {
      return words;
    }
    words.push_back(value);
  }
  return std::nullopt;
}

std::optional<KeyboardShortcut> decodeKeyboardShortcut(const std::span<const std::byte> record, const ButtonActionWords& words) {
  const auto press = readSequence(record, words.press);
  if (!press || press->empty()) {
    return std::nullopt;
  }
  std::vector<u16> release;
  std::vector<u16> pressed;
  if (words.release) {
    const auto stored = readSequence(record, *words.release);
    if (!stored) {
      return std::nullopt;
    }
    release = *stored;
    pressed = *press;
  } else {
    const auto delay = std::ranges::find(*press, kWheelKeyDelay);
    if (delay == press->end()) {
      return std::nullopt;
    }
    pressed.assign(press->begin(), delay);
    release.assign(delay + 1, press->end());
  }
  const auto key = pressed.empty() ? u16{} : pressed.back();
  if ((key & 0xff00u) != kKeyboardPress || isModifierUsage(static_cast<u8>(key & 0xffu))) {
    return std::nullopt;
  }
  u8 modifiers = 0;
  for (const auto modifier : std::span{pressed}.first(pressed.size() - 1)) {
    const auto bit = static_cast<u8>(modifier & 0xffu);
    if ((modifier & 0xff00u) != kKeyboardModifierPress || !std::has_single_bit(bit) || bit <= modifiers) {
      return std::nullopt;
    }
    modifiers |= bit;
  }
  const KeyboardShortcut shortcut{static_cast<u8>(key & 0xffu), modifiers};
  if (modifiers == 0 || release != keyboardShortcutRelease(shortcut)) {
    return std::nullopt;
  }
  return shortcut;
}

struct CpiPresetAction {
  u16 word;
  std::string_view label;
};

constexpr std::array kCpiPresetActions{
    CpiPresetAction{kButtonCpiUp, "CPI+"},
    CpiPresetAction{kButtonCpiDown, "CPI-"},
    CpiPresetAction{kButtonCpiCycle, "CPI Cycling"},
};

std::optional<ButtonCpiAction> decodeCpiPresetAction(const ButtonActionWords& words) {
  if (words.release && words.release != kButtonNoAction) {
    return std::nullopt;
  }
  const auto action = std::ranges::find(kCpiPresetActions, words.press, &CpiPresetAction::word);
  if (action == kCpiPresetActions.end()) {
    return std::nullopt;
  }
  return static_cast<ButtonCpiAction>(action - kCpiPresetActions.begin());
}

std::optional<usize> mouseButtonIndex(const u16 press, const u16 release) {
  for (usize index = 0; index < kMouseActionNames.size(); ++index) {
    const auto mask = 1u << index;
    if (press == (kMousePress | mask) && release == (kMouseRelease | mask)) {
      return index;
    }
  }
  return std::nullopt;
}

constexpr std::array kDoubleClickWords{
    static_cast<u16>(kMousePress | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMouseRelease | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMousePress | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMouseRelease | 1),
    kButtonSequenceEnd};
constexpr std::array kTripleClickWords{
    static_cast<u16>(kMousePress | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMouseRelease | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMousePress | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMouseRelease | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMousePress | 1),
    kRepeatedClickDelay,
    static_cast<u16>(kMouseRelease | 1),
    kButtonSequenceEnd};
// WorkShop's Triple Fire pulls the pointer down between the shots. Without 260c the firmware
// skips every later movement and key press after the first pull until it restarts.
constexpr std::array<u16, 17> kWorkShopTripleFireWords{
    0x2501, 0x2814, 0x2401, 0x2850, 0x408f, 0x2802, 0x2501, 0x2814, 0x2401,
    0x2850, 0x7f8f, 0x2802, 0x2501, 0x2814, 0x2401, 0x2850, kButtonSequenceEnd};
constexpr auto kTripleFireWords = [] {
  std::array<u16, kWorkShopTripleFireWords.size() + 1> words{kSequenceMovementAllowed};
  std::ranges::copy(kWorkShopTripleFireWords, words.begin() + 1);
  return words;
}();
constexpr std::array<u16, 8> kAllMinimumWords{0x2308, 0x280a, 0x2110, 0x2896, 0x2010, 0x280a, 0x2208, kButtonSequenceEnd};

struct PressSequence {
  OfficeAction action;
  std::span<const u16> words;
};

constexpr std::array kPressSequences{
    PressSequence{OfficeAction::doubleClick, kDoubleClickWords},
    PressSequence{OfficeAction::tripleClick, kTripleClickWords},
    PressSequence{OfficeAction::tripleFire, kTripleFireWords},
    PressSequence{OfficeAction::allMinimum, kAllMinimumWords},
    // Read only: writing an action uses its first entry.
    PressSequence{OfficeAction::tripleFire, kWorkShopTripleFireWords},
};

constexpr u16 kRightPress = kMousePress | 2;
constexpr u16 kRightRelease = kMouseRelease | 2;
constexpr std::array kSniper2Press{kRightPress, kButtonSniperPress, kButtonSequenceEnd};
constexpr std::array<u16, 5> kSniper3Press{kRightPress, 0x2810, kRightRelease, kButtonSniperPress, kButtonSequenceEnd};
constexpr std::array<u16, 9> kSniper4Press{
    kRightPress, 0x2878, kRightRelease, 0x2878, kRightPress, 0x2864, kRightRelease, kButtonSniperPress, kButtonSequenceEnd};
constexpr std::array<u16, 9> kSniper5Press{kRightPress, 0x28e6, 0x2501, 0x2810, 0x2401, 0x2832, kRightRelease, 0x280a, kButtonSequenceEnd};
constexpr std::array<u16, 13> kSniper6Press{
    0x2501, 0x2810, 0x2401, 0x2832, 0x2120, 0x2810, 0x2020, 0x2832, 0x2114, 0x2810, 0x2014, 0x2832, kButtonSequenceEnd};
constexpr std::array kSniperRelease{kRightRelease, kButtonSniperRelease, kButtonSequenceEnd};

struct SniperSequence {
  std::span<const u16> press;
  std::span<const u16> release;
};

constexpr std::array<SniperSequence, kSniperPresetCount - 1> kSniperSequences{{
    {kSniper2Press, kSniperRelease},
    {kSniper3Press, kSniperRelease},
    {kSniper4Press, kSniperRelease},
    {kSniper5Press, {}},
    {kSniper6Press, {}},
}};

bool supportsSniper(const ButtonInput input) {
  return input == ButtonInput::right || input == ButtonInput::back || input == ButtonInput::forward;
}

struct OfficeShortcut {
  OfficeAction action;
  u16 usage;
};

constexpr std::array kOfficeShortcuts{
    OfficeShortcut{OfficeAction::copy, 0x06},
    OfficeShortcut{OfficeAction::paste, 0x19},
    OfficeShortcut{OfficeAction::cut, 0x1b},
    OfficeShortcut{OfficeAction::search, 0x09},
    OfficeShortcut{OfficeAction::selectAll, 0x04},
    OfficeShortcut{OfficeAction::undo, 0x1d},
    OfficeShortcut{OfficeAction::redo, 0x1c},
    OfficeShortcut{OfficeAction::newFile, 0x11},
    OfficeShortcut{OfficeAction::openFile, 0x12},
    OfficeShortcut{OfficeAction::saveFile, 0x16},
    OfficeShortcut{OfficeAction::print, 0x13},
};
constexpr u16 kDeleteKeyUsage = 0x4c;

constexpr std::array<u16, 3> shortcutPress(const u16 usage) {
  return {kKeyboardCtrlPress, static_cast<u16>(kKeyboardPress | usage), kButtonSequenceEnd};
}

constexpr std::array<u16, 3> shortcutRelease(const u16 usage) {
  return {static_cast<u16>(kKeyboardRelease | usage), kKeyboardCtrlRelease, kButtonSequenceEnd};
}

bool matchesSequence(const std::span<const std::byte> record, const u16 reference, const std::span<const u16> sequence) {
  const auto start = static_cast<usize>(reference & kButtonPointerMask);
  if ((reference & kButtonSequenceFlag) != kButtonSequenceFlag || start + sequence.size() > record.size() / kFlashWordSize) {
    return false;
  }
  for (usize index = 0; index < sequence.size(); ++index) {
    if (word(record, start + index) != sequence[index]) {
      return false;
    }
  }
  return true;
}

std::string officeLabel(const OfficeAction action) {
  const auto& actions = bundledButtonCatalog().officeActions();
  return std::ranges::find(actions, action, &OfficeActionEntry::action)->label;
}

ButtonActionWords mediaWords(const MediaAction& media) {
  const auto press = media.systemControl ? kSystemControlPress : kConsumerPress;
  const auto release = media.systemControl ? kSystemControlRelease : kConsumerRelease;
  return {static_cast<u16>(press | media.usage), static_cast<u16>(release | media.usage)};
}

std::string describeNonKeyboardAction(const std::span<const std::byte> record, const ButtonActionWords& words) {
  const auto [press, release] = words;
  for (const auto& media : bundledButtonCatalog().mediaActions()) {
    if (words == mediaWords(media)) {
      return std::string{media.label};
    }
  }
  if (press == kButtonSniperPress && release == kButtonSniperRelease) {
    return "Hold CPI (Sniper Rifle 1)";
  }
  if (release) {
    if (const auto button = mouseButtonIndex(press, *release)) {
      return fmt::format("Mouse {}", kMouseActionNames[*button]);
    }
    for (usize index = 0; index < kSniperSequences.size(); ++index) {
      const auto& sequence = kSniperSequences[index];
      const bool releaseMatches =
          sequence.release.empty() ? release == kButtonNoAction : matchesSequence(record, *release, sequence.release);
      if (releaseMatches && matchesSequence(record, press, sequence.press)) {
        return fmt::format("Sniper Rifle {}", index + 2);
      }
    }
    for (const auto& shortcut : kOfficeShortcuts) {
      if (matchesSequence(record, press, shortcutPress(shortcut.usage)) &&
          matchesSequence(record, *release, shortcutRelease(shortcut.usage))) {
        return officeLabel(shortcut.action);
      }
    }
  }
  if (!release || *release == kButtonNoAction) {
    for (const auto& sequence : kPressSequences) {
      if (matchesSequence(record, press, sequence.words)) {
        return officeLabel(sequence.action);
      }
    }
    switch (press) {
      case kButtonNoAction:
        return "No Setting";
      case kButtonProfileSwitch:
        return "Profile switch";
      case kButtonReverseY:
        return "Reverse Y-axis";
      case kButtonScrollUp:
        return "Scroll Up";
      case kButtonScrollDown:
        return "Scroll Down";
      default:
        if (const auto selector = std::ranges::find(kButtonClickModeSelectors, press); selector != kButtonClickModeSelectors.end()) {
          constexpr std::array kClickModeNames{"1", "N", "3"};
          return fmt::format("Click mode {}", kClickModeNames[static_cast<usize>(selector - kButtonClickModeSelectors.begin())]);
        }
        break;
    }
  }
  if (!release && (press & kButtonSequenceFlag) == kButtonSequenceFlag) {
    const usize start = press & kButtonPointerMask;
    const auto total = record.size() / kFlashWordSize;
    if (start + 3 <= total && word(record, start + 2) == kButtonSequenceEnd) {
      if (const auto button = mouseButtonIndex(word(record, start), word(record, start + 1))) {
        return fmt::format("Mouse {}", kMouseActionNames[*button]);
      }
    }
  }
  return release ? fmt::format("Unknown ({:04x} {:04x})", press, *release) : fmt::format("Unknown ({:04x})", press);
}

ButtonActionWords encodeOfficeAction(std::vector<std::byte>& record, const OfficeAction action) {
  if (const auto shortcut = std::ranges::find(kOfficeShortcuts, action, &OfficeShortcut::action); shortcut != kOfficeShortcuts.end()) {
    return {
        storeButtonProfileSequence(record, shortcutPress(shortcut->usage)),
        storeButtonProfileSequence(record, shortcutRelease(shortcut->usage))};
  }
  if (const auto sequence = std::ranges::find(kPressSequences, action, &PressSequence::action); sequence != kPressSequences.end()) {
    return {storeButtonProfileSequence(record, sequence->words), kButtonNoAction};
  }
  if (action == OfficeAction::deleteKey) {
    return {static_cast<u16>(kKeyboardPress | kDeleteKeyUsage), static_cast<u16>(kKeyboardRelease | kDeleteKeyUsage)};
  }
  throw DeviceError("Unrecognized Office Hot Keys action.");
}

ButtonActionWords encodeAction(std::vector<std::byte>& record, const ButtonInput input, const ButtonAction action) {
  const auto wheel = isWheel(input);
  switch (action.kind) {
    case ButtonActionKind::keyboard: {
      if (!bundledButtonCatalog().keyboardKey(action.value)) {
        throw DeviceError("Unrecognized keyboard usage 0x{:02x}.", action.value);
      }
      const bool isModifier = isModifierUsage(action.value);
      if (action.modifiers != 0) {
        if ((action.modifiers & ~kKeyboardModifierMask) != 0) {
          throw DeviceError("Unrecognized keyboard modifiers 0x{:02x}.", action.modifiers);
        }
        if (isModifier) {
          throw DeviceError("Combine the modifiers with a key that is not a modifier.");
        }
        const KeyboardShortcut shortcut{action.value, action.modifiers};
        auto press = keyboardShortcutPress(shortcut);
        const auto release = keyboardShortcutRelease(shortcut);
        if (wheel) {
          press.push_back(kWheelKeyDelay);
          press.append_range(release);
          press.push_back(kButtonSequenceEnd);
          return {storeButtonProfileSequence(record, press), std::nullopt};
        }
        press.push_back(kButtonSequenceEnd);
        auto releaseWords = release;
        releaseWords.push_back(kButtonSequenceEnd);
        return {storeButtonProfileSequence(record, press), storeButtonProfileSequence(record, releaseWords)};
      }
      const auto value = isModifier ? (1u << (action.value - kFirstKeyboardModifier)) : action.value;
      const auto press = static_cast<u16>((isModifier ? kKeyboardModifierPress : kKeyboardPress) | value);
      const auto release = static_cast<u16>((isModifier ? kKeyboardModifierRelease : kKeyboardRelease) | value);
      if (!wheel) {
        return {press, release};
      }
      const std::array sequence{press, kWheelKeyDelay, release, kButtonSequenceEnd};
      return {storeButtonProfileSequence(record, sequence), std::nullopt};
    }
    case ButtonActionKind::mouse:
      if (action.value < kMouseActionNames.size()) {
        const auto mask = 1u << action.value;
        const auto press = static_cast<u16>(kMousePress | mask);
        const auto release = static_cast<u16>(kMouseRelease | mask);
        if (wheel) {
          const std::array sequence{press, release, kButtonSequenceEnd};
          return {storeButtonProfileSequence(record, sequence), std::nullopt};
        }
        return {press, release};
      }
      break;
    case ButtonActionKind::cpi: {
      if (action.value == std::to_underlying(ButtonCpiAction::hold) && supportsSniper(input)) {
        return {kButtonSniperPress, kButtonSniperRelease};
      }
      if (input != ButtonInput::right && input != ButtonInput::middle && !wheel && action.value < kCpiPresetActions.size()) {
        return {kCpiPresetActions[action.value].word, kButtonNoAction};
      }
      break;
    }
    case ButtonActionKind::scroll:
      if (action.value < kButtonDirectionNames.size()) {
        return {action.value == 0 ? kButtonScrollUp : kButtonScrollDown, wheel ? std::nullopt : std::optional{kButtonNoAction}};
      }
      break;
    case ButtonActionKind::unassigned:
      return {kButtonNoAction, wheel ? std::nullopt : std::optional{kButtonNoAction}};
    case ButtonActionKind::office:
      if (!wheel && input != ButtonInput::right) {
        return encodeOfficeAction(record, static_cast<OfficeAction>(action.value));
      }
      break;
    case ButtonActionKind::media:
      if (const auto& media = bundledButtonCatalog().mediaActions();
          !wheel && input != ButtonInput::right && action.value < media.size()) {
        return mediaWords(media[action.value]);
      }
      break;
    case ButtonActionKind::sniper:
      if (supportsSniper(input) && action.value >= 1 && action.value <= kSniperPresetCount) {
        if (action.value == 1) {
          return {kButtonSniperPress, kButtonSniperRelease};
        }
        const auto& sequence = kSniperSequences[action.value - 2];
        return {
            storeButtonProfileSequence(record, sequence.press),
            sequence.release.empty() ? kButtonNoAction : storeButtonProfileSequence(record, sequence.release)};
      }
      break;
  }
  throw DeviceError("This action is unavailable for the selected input.");
}

}  // namespace

ButtonProfileStatus decodeButtonProfileStatus(const std::span<const std::byte> record, const bool custom, const u8 activeIndex) {
  verifyButtonProfile(record, custom);
  if (custom && word(record, kButtonProfileModeWord) != kFullKeyProfileMode) {
    throw DeviceError("Reading profile availability requires a recognized Full Key Programming profile.");
  }
  const auto count = buttonProfileCount(record, custom);
  for (u8 index = 0; index < count; ++index) {
    buttonTable(record, count, index, false);
    buttonTable(record, count, index, true);
  }
  return {
      .enabledCount = count,
      .storedCount = custom ? storedButtonProfileCount(record, count).value_or(count) : count,
      .activeIndex = activeIndex};
}

std::vector<std::byte> makeButtonProfileCountRecord(const std::span<const std::byte> record, const u8 enabledCount) {
  verifyCustomButtonProfile(record);
  if (word(record, kButtonProfileModeWord) != kFullKeyProfileMode) {
    throw DeviceError("Setting profile availability requires a recognized Full Key Programming profile.");
  }
  const auto count = storedButtonProfileCount(record, buttonProfileCount(record, true));
  if (!count) {
    throw DeviceError("Unrecognized button profile directory layout for setting availability.");
  }
  if (enabledCount == 0 || enabledCount > *count) {
    throw DeviceError("The enabled count must be between 1 and {}. Only {} profiles are stored on the mouse.", *count, *count);
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  updated[kButtonTableLimitWord * kFlashWordSize + 1] = static_cast<std::byte>(enabledCount - 1);
  updateProfileChecksums(updated);
  return updated;
}

ButtonAssignments decodeButtonAssignments(const std::span<const std::byte> record, const bool custom, const u8 tableIndex) {
  verifyButtonProfile(record, custom);
  const auto count = buttonProfileCount(record, custom);
  const auto buttons = buttonTable(record, count, tableIndex, false);
  const auto wheel = buttonTable(record, count, tableIndex, true);
  ButtonAssignments result{.customProfile = custom, .tableIndex = tableIndex, .inputs = {}};
  for (usize index = 0; index < result.inputs.size(); ++index) {
    const auto input = static_cast<ButtonInput>(index);
    const auto words = readAction(record, isWheel(input) ? wheel : buttons, input);
    const auto usage = decodeKeyboardUsage(record, words);
    const auto cpiAction = decodeCpiPresetAction(words);
    auto shortcut = usage || cpiAction ? std::nullopt : decodeKeyboardShortcut(record, words);
    // Office Hot Keys store the same sequences as a key with Ctrl; keep their names.
    if (shortcut && shortcut->modifiers == 1 && std::ranges::contains(kOfficeShortcuts, shortcut->usage, &OfficeShortcut::usage)) {
      shortcut.reset();
    }
    std::string label;
    if (usage) {
      label = keyboardName(*usage);
    } else if (shortcut) {
      label = keyboardShortcutName(*shortcut);
    } else if (cpiAction) {
      label = kCpiPresetActions[std::to_underlying(*cpiAction)].label;
    } else {
      label = describeNonKeyboardAction(record, words);
    }
    result.inputs[index] = {
        .words = words,
        .action = std::move(label),
        .keyboardUsage = shortcut ? std::optional{shortcut->usage} : usage,
        .cpiAction = cpiAction,
        .keyboardModifiers = shortcut ? shortcut->modifiers : u8{},
    };
  }
  return result;
}

std::optional<ButtonInput> decodeButtonProfileTrigger(const std::span<const std::byte> record, const bool custom) {
  verifyButtonProfile(record, custom);
  if (custom && word(record, kButtonProfileModeWord) != kFullKeyProfileMode) {
    throw DeviceError("Reading a mouse trigger requires a recognized Full Key Programming profile.");
  }
  const auto enabledCount = buttonProfileCount(record, custom);
  const auto count = custom ? storedButtonProfileCount(record, enabledCount).value_or(enabledCount) : enabledCount;
  const auto first = buttonTable(record, count, 0, false);
  const auto trigger = readTableTrigger(record, first);
  for (u8 index = 1; index < count; ++index) {
    if (readTableTrigger(record, buttonTable(record, count, index, false)) != trigger) {
      throw DeviceError("The saved button profiles use different mouse triggers.");
    }
  }
  return trigger;
}

std::vector<std::byte> makeButtonProfileTriggerRecord(const std::span<const std::byte> record, const ButtonInput input) {
  if (std::ranges::find(kButtonProfileTriggerInputs, input) == kButtonProfileTriggerInputs.end()) {
    throw DeviceError("This input is unavailable as a mouse trigger for button profile switching.");
  }
  const auto trigger = decodeButtonProfileTrigger(record, true);
  std::vector<std::byte> updated(record.begin(), record.end());
  if (trigger == input) {
    return updated;
  }

  const auto setAction = [&](const ButtonTable& table, const ButtonInput button, const u16 press) {
    const auto offset = (table.start + inputOffset(button)) * kFlashWordSize;
    storeLittleEndianWord(updated, offset, press);
    storeLittleEndianWord(updated, offset + kFlashWordSize, kButtonNoAction);
  };
  const auto enabledCount = buttonProfileCount(record, true);
  const auto count = storedButtonProfileCount(record, enabledCount).value_or(enabledCount);
  for (u8 index = 0; index < count; ++index) {
    const auto table = buttonTable(record, count, index, false);
    if (trigger) {
      setAction(table, *trigger, kButtonNoAction);
    }
    setAction(table, input, kButtonProfileSwitch);
  }
  updateProfileChecksums(updated);
  return updated;
}

HidReport makeButtonProfileSelectionReport(const std::span<const std::byte> record, const u8 tableIndex) {
  verifyCustomButtonProfile(record);
  if (word(record, kButtonProfileModeWord) != kFullKeyProfileMode) {
    throw DeviceError("Selecting a button profile requires a recognized Full Key Programming profile.");
  }
  const auto count = buttonProfileCount(record, true);
  if (tableIndex >= count) {
    throw DeviceError("Button profile {} is unavailable. The mouse has {} saved profiles.", tableIndex + 1, count);
  }
  buttonTable(record, count, tableIndex, false);
  buttonTable(record, count, tableIndex, true);
  auto report = makeKeyResponseApplyReport(record.first<kButtonProfileHeaderSize>());
  report[kApplyButtonTableSelectOffset] = static_cast<std::byte>(kApplyButtonTableSelectFlag | tableIndex);
  return report;
}

void requireButtonProfileMode(const std::span<const std::byte> record, const FlashFormat format) {
  const auto mode = word(record, kButtonProfileModeWord);
  const auto matches = format == FlashFormat::keyProgramming ? mode == kFullKeyProfileMode
                                                             : (mode & ~kClickSwapButtonsFlag) == kCustomClickProfileMode;
  if (!matches) {
    throw DeviceError("The custom button profile does not belong to {}.", programmingModeTitle(format));
  }
}

std::vector<std::byte> makeButtonAssignmentRecord(
    const std::span<const std::byte> record,
    const u8 tableIndex,
    const ButtonInput input,
    const ButtonAction action,
    const FlashFormat format) {
  verifyCustomButtonProfile(record);
  requireButtonProfileMode(record, format);
  const bool click = format == FlashFormat::clickProgramming;
  if (click && tableIndex != 0) {
    throw DeviceError("Left Click Programming uses button profile 1 only.");
  }
  const auto enabledCount = buttonProfileCount(record, true);
  const auto table = buttonTable(record, enabledCount, tableIndex, isWheel(input));
  const auto original = readAction(record, table, input);
  if (std::ranges::contains(kButtonClickModeSelectors, original.press)) {
    throw DeviceError("In Left Click Programming, 1, N, and 3 select the click mode. Use click-programming-set for N and 3.");
  }
  if ((input == ButtonInput::left && tableIndex == 0) || original.press == kButtonProfileSwitch) {
    throw DeviceError("The selected input is reserved in this profile.");
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  const auto assignment = encodeAction(updated, input, action);
  if (assignment == original) {
    return updated;
  }
  const auto count = storedButtonProfileCount(record, enabledCount).value_or(enabledCount);
  const auto pointers = std::span{record}.subspan(table.directory * kFlashWordSize, count * kFlashWordSize);
  usize references = 0;
  for (usize index = 0; index < count; ++index) {
    references += (word(pointers, index) & kButtonPointerMask) == table.start;
  }
  auto destination = table.start;
  // WorkShop edits the table that all profiles share in Left Click Programming.
  if (references > 1 && !click) {
    destination = appendButtonProfileSection(updated, record.subspan(table.start * kFlashWordSize, table.words * kFlashWordSize));
    storeLittleEndianWord(updated, (table.directory + tableIndex) * kFlashWordSize, static_cast<u16>(destination));
  }
  const auto offset = (destination + inputOffset(input)) * kFlashWordSize;
  storeLittleEndianWord(updated, offset, assignment.press);
  if (assignment.release) {
    storeLittleEndianWord(updated, offset + kFlashWordSize, *assignment.release);
  }
  updateProfileChecksums(updated);
  return updated;
}

}  // namespace ob
