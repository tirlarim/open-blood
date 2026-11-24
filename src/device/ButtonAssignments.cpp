#include "ButtonAssignments.hpp"
#include "Error/DeviceError.hpp"
#include "ProfileRecord.hpp"
#include "commons/LittleEndian.hpp"
#include <algorithm>
#include <fmt/format.h>

namespace ob {
namespace {

struct ButtonTable {
  usize directory;
  usize start;
  usize words;
  usize count;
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

ButtonTable buttonTable(const std::span<const std::byte> record, const bool custom, const u8 index, const bool wheel) {
  const usize count = custom ? static_cast<usize>(word(record, kButtonTableLimitWord) >> 8u) + 1 : 1;
  const auto total = record.size() / kFlashWordSize;
  const auto directory = static_cast<usize>(word(record, wheel ? kWheelDirectoryWord : kButtonDirectoryWord) & kButtonPointerMask);
  if (count > kButtonProfileLimit || index >= count || directory < kButtonProfileHeaderSize / kFlashWordSize || directory + count > total) {
    throw DeviceError("Unrecognized button profile table directory.");
  }
  const auto start = static_cast<usize>(word(record, directory + index) & kButtonPointerMask);
  const auto words = wheel ? kWheelTableWords : kButtonTableWords;
  if (start < kButtonProfileHeaderSize / kFlashWordSize || start + words > total ||
      (start < directory + count && directory < start + words)) {
    throw DeviceError("Unrecognized button profile table location.");
  }
  return {directory, start, words, count};
}

ButtonActionWords readAction(const std::span<const std::byte> record, const ButtonTable& table, const ButtonInput input) {
  const auto offset = table.start + inputOffset(input);
  return {word(record, offset), isWheel(input) ? std::nullopt : std::optional{word(record, offset + 1)}};
}

std::string keyboardName(const u16 usage) {
  const auto key = std::ranges::find(kKeyboardKeys, usage, &KeyboardKey::usage);
  return key == kKeyboardKeys.end() ? fmt::format("Keyboard usage 0x{:02x}", usage) : fmt::format("Keyboard {}", key->name);
}

std::string describeAction(const std::span<const std::byte> record, const ButtonActionWords& words) {
  const auto [press, release] = words;
  if ((press & 0xff00u) == kKeyboardPress && release == (kKeyboardRelease | (press & 0xffu))) {
    return keyboardName(static_cast<u16>(press & 0xffu));
  }
  for (usize index = 0; index < kMouseActionNames.size(); ++index) {
    const auto mask = 1u << index;
    if (press == (kMousePress | mask) && release == (kMouseRelease | mask)) {
      return fmt::format("Mouse {}", kMouseActionNames[index]);
    }
  }
  if (!release || *release == kButtonNoAction) {
    switch (press) {
      case kButtonNoAction:
        return "No Setting";
      case kButtonProfileSwitch:
        return "Profile switch";
      case kButtonCpiUp:
        return "CPI+";
      case kButtonCpiDown:
        return "CPI-";
      case kButtonScrollUp:
        return "Scroll Up";
      case kButtonScrollDown:
        return "Scroll Down";
      default:
        break;
    }
  }
  if (!release && (press & kButtonSequenceFlag) == kButtonSequenceFlag) {
    const usize start = press & kButtonPointerMask;
    if (start + 4 <= record.size() / kFlashWordSize) {
      const auto key = word(record, start);
      if ((key & 0xff00u) == kKeyboardPress && word(record, start + 1) == kWheelKeyDelay &&
          word(record, start + 2) == (kKeyboardRelease | (key & 0xffu)) && word(record, start + 3) == kButtonSequenceEnd) {
        return keyboardName(static_cast<u16>(key & 0xffu));
      }
    }
  }
  return release ? fmt::format("Unknown ({:04x} {:04x})", press, *release) : fmt::format("Unknown ({:04x})", press);
}

usize appendSection(std::vector<std::byte>& record, const std::span<const std::byte> section) {
  const auto start = record.size() / kFlashWordSize;
  const auto footer = start + section.size() / kFlashWordSize;
  const auto size = ((footer + kButtonProfileEndWords + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkWords;
  if (size > kMaxButtonProfileWords) {
    throw DeviceError("There is no room in the custom button profile for this assignment.");
  }
  std::array<std::byte, kButtonProfileEndWords * kFlashWordSize> footerData{};
  const auto oldFooter = word(record, kButtonProfileLastSectionWord);
  std::ranges::copy(std::span{record}.subspan(oldFooter * kFlashWordSize, footerData.size()), footerData.begin());
  record.resize(size * kFlashWordSize);
  std::ranges::copy(section, record.begin() + static_cast<isize>(start * kFlashWordSize));
  std::ranges::copy(footerData, record.begin() + static_cast<isize>(footer * kFlashWordSize));
  storeLittleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize, static_cast<u16>(footer));
  return start;
}

ButtonActionWords encodeAction(std::vector<std::byte>& record, const ButtonInput input, const ButtonAction action) {
  const auto wheel = isWheel(input);
  switch (action.kind) {
    case ButtonActionKind::keyboard: {
      if (std::ranges::find(kKeyboardKeys, action.value, &KeyboardKey::usage) == kKeyboardKeys.end()) {
        throw DeviceError("Unrecognized keyboard usage 0x{:02x}.", action.value);
      }
      const auto press = static_cast<u16>(kKeyboardPress | action.value);
      const auto release = static_cast<u16>(kKeyboardRelease | action.value);
      if (!wheel) {
        return {press, release};
      }
      std::array<std::byte, 4 * kFlashWordSize> sequence{};
      storeLittleEndianWord(sequence, 0, press);
      storeLittleEndianWord(sequence, kFlashWordSize, kWheelKeyDelay);
      storeLittleEndianWord(sequence, 2 * kFlashWordSize, release);
      storeLittleEndianWord(sequence, 3 * kFlashWordSize, kButtonSequenceEnd);
      // Use the existing sequence on repeated writes of the same key.
      for (usize offset = kButtonProfileHeaderSize; offset + sequence.size() <= record.size(); offset += kFlashWordSize) {
        if (std::ranges::equal(std::span{record}.subspan(offset, sequence.size()), sequence)) {
          return {static_cast<u16>(kButtonSequenceFlag | (offset / kFlashWordSize)), std::nullopt};
        }
      }
      const auto start = appendSection(record, sequence);
      return {static_cast<u16>(kButtonSequenceFlag | start), std::nullopt};
    }
    case ButtonActionKind::mouse:
      if (!wheel && action.value < kMouseActionNames.size()) {
        const auto mask = 1u << action.value;
        return {static_cast<u16>(kMousePress | mask), static_cast<u16>(kMouseRelease | mask)};
      }
      break;
    case ButtonActionKind::cpi:
      if (input != ButtonInput::right && input != ButtonInput::middle && !wheel && action.value < kButtonDirectionNames.size()) {
        return {action.value == 0 ? kButtonCpiUp : kButtonCpiDown, kButtonNoAction};
      }
      break;
    case ButtonActionKind::scroll:
      if (action.value < kButtonDirectionNames.size()) {
        return {action.value == 0 ? kButtonScrollUp : kButtonScrollDown, wheel ? std::nullopt : std::optional{kButtonNoAction}};
      }
      break;
    case ButtonActionKind::unassigned:
      return {kButtonNoAction, wheel ? std::nullopt : std::optional{kButtonNoAction}};
  }
  throw DeviceError("This action is unavailable for the selected input.");
}

}  // namespace

ButtonAssignments decodeButtonAssignments(const std::span<const std::byte> record, const bool custom, const u8 tableIndex) {
  if (custom) {
    verifyCustomButtonProfile(record);
  } else if (word(record, 0) != kFlashProfileMarker || word(record, 1) != kFlashProfileMarker) {
    throw DeviceError("Unrecognized factory button profile header.");
  }
  const auto buttons = buttonTable(record, custom, tableIndex, false);
  const auto wheel = buttonTable(record, custom, tableIndex, true);
  ButtonAssignments result{.customProfile = custom, .tableIndex = tableIndex, .inputs = {}};
  for (usize index = 0; index < result.inputs.size(); ++index) {
    const auto input = static_cast<ButtonInput>(index);
    const auto words = readAction(record, isWheel(input) ? wheel : buttons, input);
    result.inputs[index] = {words, describeAction(record, words)};
  }
  return result;
}

std::vector<std::byte> makeButtonAssignmentRecord(
    const std::span<const std::byte> record,
    const u8 tableIndex,
    const ButtonInput input,
    const ButtonAction action) {
  verifyCustomButtonProfile(record);
  if (word(record, kButtonProfileModeWord) != kFullKeyProfileMode) {
    throw DeviceError("Writing an assignment requires a recognized Full Key Programming profile.");
  }
  const auto table = buttonTable(record, true, tableIndex, isWheel(input));
  const auto original = readAction(record, table, input);
  if ((input == ButtonInput::left && tableIndex == 0) || original.press == kButtonProfileSwitch) {
    throw DeviceError("The selected input is reserved in this profile.");
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  const auto assignment = encodeAction(updated, input, action);
  if (assignment == original) {
    return updated;
  }
  const auto pointers = std::span{record}.subspan(table.directory * kFlashWordSize, table.count * kFlashWordSize);
  usize references = 0;
  for (usize index = 0; index < table.count; ++index) {
    references += (word(pointers, index) & kButtonPointerMask) == table.start;
  }
  auto destination = table.start;
  if (references > 1) {
    destination = appendSection(updated, record.subspan(table.start * kFlashWordSize, table.words * kFlashWordSize));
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
