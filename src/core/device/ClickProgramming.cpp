module ob;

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

struct DecodedSequence {
  ClickPreset preset;
  bool locksKeys;
};

struct DecodedAssignments {
  ClickAssignments presets;
  ClickKeyLocks keyLocks;
};

DecodedSequence decodeSequence(std::span<const std::byte> sequence, const bool factory) {
  if (consumeWords(sequence, kClickRightSequence)) {
    return {ClickPreset::rightClick, false};
  }
  const std::span<const u16> hit = factory ? std::span<const u16>{kFactoryClickPressRelease} : std::span<const u16>{kCustomClickPress};
  constexpr std::array factoryEnd{kButtonSequenceEnd};
  const std::span<const u16> end = factory ? std::span<const u16>{factoryEnd} : std::span<const u16>{kCustomClickLastRelease};
  constexpr std::array presets{ClickPreset::unknown, ClickPreset::doubleHit, ClickPreset::tripleHit, ClickPreset::fourCombos};
  bool locksKeys = false;
  for (const auto preset : presets) {
    if (!consumeWords(sequence, hit)) {
      break;
    }
    if (consumeWords(sequence, end)) {
      return {preset, preset != ClickPreset::unknown && locksKeys};
    }
    if (factory) {
      if (!consumeWords(sequence, kFactoryClickGap)) {
        break;
      }
    } else if (consumeWords(sequence, kWorkShopClickGap)) {
      // The WorkShop gap begins with OpenBlood's gap, so it is tried first.
      locksKeys = true;
    } else if (!consumeWords(sequence, kCustomClickGap)) {
      break;
    }
  }
  return {ClickPreset::unknown, false};
}

DecodedAssignments decodeAssignments(const std::span<const std::byte> record, const bool factory) {
  constexpr auto headerWords = kButtonProfileHeaderSize / kFlashWordSize;
  constexpr auto modeMask = static_cast<u16>(~(kButtonProfileOptionFlags | kClickSwapButtonsFlag));
  if (record.size() < kButtonProfileHeaderSize || (wordAt(record, kButtonProfileModeWord) & modeMask) != kClickProfileMode) {
    throw DeviceError("Unrecognized {} Click Programming profile.", factory ? "factory" : "custom");
  }
  const auto reference = wordAt(record, kFirstButtonTablePointerWord);
  const auto expectedFlag = factory ? kFactoryClickDirectoryFlag : 0;
  const usize directory = reference & kButtonPointerMask;
  const usize size = record.size() / kFlashWordSize;
  if ((reference & ~kButtonPointerMask) != expectedFlag || directory < headerWords || directory + kClickModeCount > size) {
    throw DeviceError("Invalid Click Programming directory at word 0x{:04x}.", reference);
  }

  DecodedAssignments decoded{};
  for (usize index = 0; index < decoded.presets.size(); ++index) {
    const auto entry = wordAt(record, directory + 1 + index);
    if (entry == kButtonNoAction) {
      decoded.presets[index] = ClickPreset::noSequence;
      continue;
    }
    const usize offset = entry & kButtonPointerMask;
    // The factory record of the V7M Plus points past its end.
    if ((entry & kButtonSequenceFlag) != kButtonSequenceFlag || (factory && offset >= size)) {
      decoded.presets[index] = ClickPreset::unknown;
    } else if (offset < headerWords || offset >= size || (offset >= directory && offset < directory + kClickModeCount)) {
      throw DeviceError("Invalid Click Programming sequence at word 0x{:04x}.", offset);
    } else {
      const auto end = offset < directory ? directory : size;
      const auto sequence = decodeSequence(record.subspan(offset * kFlashWordSize, (end - offset) * kFlashWordSize), factory);
      decoded.presets[index] = sequence.preset;
      decoded.keyLocks[index] = sequence.locksKeys;
    }
  }
  return decoded;
}

std::vector<u16> clickSequence(const ClickPreset preset) {
  if (preset == ClickPreset::rightClick) {
    return {kClickRightSequence.begin(), kClickRightSequence.end()};
  }
  const auto choice = std::ranges::find(kWritableClickPresets, preset);
  if (choice == kWritableClickPresets.end()) {
    throw DeviceError("Unrecognized Click Programming preset.");
  }
  const auto clicks = static_cast<usize>(choice - kWritableClickPresets.begin()) + 2;
  std::vector<u16> sequence;
  for (usize index = 0; index < clicks; ++index) {
    sequence.insert(sequence.end(), kCustomClickPress.begin(), kCustomClickPress.end());
    if (index + 1 < clicks) {
      sequence.insert(sequence.end(), kCustomClickGap.begin(), kCustomClickGap.end());
    }
  }
  sequence.insert(sequence.end(), kCustomClickLastRelease.begin(), kCustomClickLastRelease.end());
  return sequence;
}

}  // namespace

ClickProgramming decodeClickProgramming(const std::span<const std::byte> factory, const std::span<const std::byte> custom) {
  if (factory.size() < kButtonProfileHeaderSize || wordAt(factory, 0) != kFlashProfileMarker || wordAt(factory, 1) != kFlashProfileMarker) {
    throw DeviceError("The factory Click Programming profile has invalid markers.");
  }
  ClickProgramming result{.factory = decodeAssignments(factory, true).presets, .custom = std::nullopt};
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
    const auto decoded = decodeAssignments(record, false);
    result.custom = SavedClickAssignments{
        .assignments = decoded.presets,
        .enabled = marker == kFlashProfileMarker,
        .swappedButtons = (wordAt(record, kButtonProfileModeWord) & kClickSwapButtonsFlag) != 0,
        .keyLocks = decoded.keyLocks,
    };
  }
  return result;
}

std::vector<std::byte> makeClickProgrammingRecord(const std::span<const std::byte> record, const ClickProgrammingChange& change) {
  verifyCustomButtonProfile(record);
  const auto original = decodeAssignments(record, false);
  std::vector<std::byte> updated(record.begin(), record.end());
  if (const auto* assignment = std::get_if<ClickPresetChange>(&change)) {
    if (assignment->modeIndex >= original.presets.size()) {
      throw DeviceError("Click Programming presets can be assigned to N or 3.");
    }
    const auto requested = clickSequence(assignment->preset);
    // The requested preset, and any WorkShop preset that would stop key presses, get OpenBlood's sequence.
    const auto directory = wordAt(record, kFirstButtonTablePointerWord);
    bool changed = false;
    for (usize index = 0; index < original.presets.size(); ++index) {
      const bool selected = index == assignment->modeIndex;
      if (!original.keyLocks[index] && (!selected || original.presets[index] == assignment->preset)) {
        continue;
      }
      const auto reference = storeButtonProfileSequence(updated, selected ? requested : clickSequence(original.presets[index]));
      storeLittleEndianWord(updated, (directory + 1 + index) * kFlashWordSize, reference);
      changed = true;
    }
    if (!changed) {
      return updated;
    }
  } else {
    const auto mode = wordAt(record, kButtonProfileModeWord);
    const auto flag = std::get<ClickSwapChange>(change).enabled ? kClickSwapButtonsFlag : u16{};
    const auto updatedMode = static_cast<u16>((mode & ~kClickSwapButtonsFlag) | flag);
    storeLittleEndianWord(updated, kButtonProfileModeWord * kFlashWordSize, updatedMode);
  }
  updateProfileChecksums(updated);
  return updated;
}

HidReport makeClickTableApplyReport(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    throw DeviceError("The Click Programming profile is too short.");
  }
  auto report = makeKeyResponseApplyReport(record.first<kButtonProfileHeaderSize>());
  report[kApplyButtonTableSelectOffset] = static_cast<std::byte>(kApplyButtonTableSelectFlag);
  return report;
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
