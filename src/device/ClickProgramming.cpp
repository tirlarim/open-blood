#include "ClickProgramming.hpp"
#include "Error/DeviceError.hpp"
#include "ProfileRecord.hpp"
#include "commons/LittleEndian.hpp"

namespace ob {
namespace {

u16 wordAt(const std::span<const std::byte> record, const usize index) {
  return littleEndianWord(record, index * kFlashWordSize);
}

bool consumeWords(std::span<const std::byte>& sequence, const std::span<const u16> expected) {
  if (sequence.size() / kFlashWordSize < expected.size()) {
    return false;
  }
  for (usize index = 0; index < expected.size(); ++index) {
    if (wordAt(sequence, index) != expected[index]) {
      return false;
    }
  }
  sequence = sequence.subspan(expected.size() * kFlashWordSize);
  return true;
}

ClickPreset decodeSequence(std::span<const std::byte> sequence, const bool factory) {
  if (consumeWords(sequence, kClickRightSequence)) {
    return ClickPreset::rightClick;
  }
  const std::span<const u16> hit = factory ? std::span<const u16>{kFactoryClickPressRelease} : std::span<const u16>{kCustomClickPress};
  const std::span<const u16> gap = factory ? std::span<const u16>{kFactoryClickGap} : std::span<const u16>{kCustomClickGap};
  constexpr std::array factoryEnd{kButtonSequenceEnd};
  const std::span<const u16> end = factory ? std::span<const u16>{factoryEnd} : std::span<const u16>{kCustomClickLastRelease};
  constexpr std::array presets{ClickPreset::unknown, ClickPreset::doubleHit, ClickPreset::tripleHit, ClickPreset::fourCombos};
  for (const auto preset : presets) {
    if (!consumeWords(sequence, hit)) {
      break;
    }
    if (consumeWords(sequence, end)) {
      return preset;
    }
    if (!consumeWords(sequence, gap)) {
      break;
    }
  }
  return ClickPreset::unknown;
}

ClickAssignments decodeAssignments(const std::span<const std::byte> record, const bool factory) {
  constexpr auto headerWords = kButtonProfileHeaderSize / kFlashWordSize;
  const auto expectedMode = factory ? kFactoryClickProfileMode : kCustomClickProfileMode;
  const u16 modeMask = factory ? 0xffff : static_cast<u16>(~kClickSwapButtonsFlag);
  if (record.size() < kButtonProfileHeaderSize || (wordAt(record, kButtonProfileModeWord) & modeMask) != expectedMode) {
    throw DeviceError("Unrecognized {} Click Programming profile.", factory ? "factory" : "custom");
  }
  const auto reference = wordAt(record, kFirstButtonTablePointerWord);
  const auto expectedFlag = factory ? kFactoryClickDirectoryFlag : 0;
  const usize directory = reference & kButtonPointerMask;
  const usize size = record.size() / kFlashWordSize;
  if ((reference & ~kButtonPointerMask) != expectedFlag || directory < headerWords || directory + kClickModeCount > size) {
    throw DeviceError("Invalid Click Programming directory at word 0x{:04x}.", reference);
  }

  ClickAssignments assignments{};
  for (usize index = 0; index < assignments.size(); ++index) {
    const auto entry = wordAt(record, directory + 1 + index);
    if (entry == kButtonNoAction) {
      assignments[index] = ClickPreset::noSequence;
      continue;
    }
    const usize offset = entry & kButtonPointerMask;
    const auto end = factory ? size : directory;
    if ((entry & kButtonSequenceFlag) != kButtonSequenceFlag) {
      assignments[index] = ClickPreset::unknown;
    } else if (offset < headerWords || offset >= end) {
      throw DeviceError("Invalid Click Programming sequence at word 0x{:04x}.", offset);
    } else {
      assignments[index] = decodeSequence(record.subspan(offset * kFlashWordSize, (end - offset) * kFlashWordSize), factory);
    }
  }
  return assignments;
}

}  // namespace

ClickProgramming decodeClickProgramming(const std::span<const std::byte> factory, const std::span<const std::byte> custom) {
  if (factory.size() < kButtonProfileHeaderSize || wordAt(factory, 0) != kFlashProfileMarker || wordAt(factory, 1) != kFlashProfileMarker) {
    throw DeviceError("The factory Click Programming profile has invalid markers.");
  }
  ClickProgramming result{.factory = decodeAssignments(factory, true), .custom = std::nullopt};
  if (custom.size() < kButtonProfileHeaderSize) {
    throw DeviceError("The custom Click Programming header is incomplete.");
  }
  const auto marker = wordAt(custom, 0);
  if (marker == kFlashProfileMarker || (marker == 0 && wordAt(custom, 1) == kFlashProfileMarker)) {
    const auto length = buttonProfileSize(custom.first<kButtonProfileHeaderSize>(), true);
    if (length > custom.size()) {
      throw DeviceError("The custom Click Programming profile is incomplete.");
    }
    const auto record = custom.first(length);
    verifyCustomButtonProfile(record, true);
    result.custom = SavedClickAssignments{
        .assignments = decodeAssignments(record, false),
        .enabled = marker == kFlashProfileMarker,
        .swappedButtons = (wordAt(record, kButtonProfileModeWord) & kClickSwapButtonsFlag) != 0,
    };
  }
  return result;
}

std::string_view clickPresetName(const ClickPreset preset) {
  switch (preset) {
    case ClickPreset::noSequence:
      return "No sequence saved";
    case ClickPreset::doubleHit:
      return "A-Left key double hit";
    case ClickPreset::tripleHit:
      return "A-Left key triple hit";
    case ClickPreset::fourCombos:
      return "A-Left key four combos";
    case ClickPreset::rightClick:
      return "M-Right key";
    case ClickPreset::unknown:
      return "Unrecognized assignment";
  }
  std::unreachable();
}

}  // namespace ob
