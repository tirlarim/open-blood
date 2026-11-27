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
    if ((entry & kButtonSequenceFlag) != kButtonSequenceFlag) {
      assignments[index] = ClickPreset::unknown;
    } else if (offset < headerWords || offset >= size || (offset >= directory && offset < directory + kClickModeCount)) {
      throw DeviceError("Invalid Click Programming sequence at word 0x{:04x}.", offset);
    } else {
      const auto end = offset < directory ? directory : size;
      assignments[index] = decodeSequence(record.subspan(offset * kFlashWordSize, (end - offset) * kFlashWordSize), factory);
    }
  }
  return assignments;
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

std::vector<std::byte> makeClickProgrammingRecord(const std::span<const std::byte> record, const ClickProgrammingChange& change) {
  verifyCustomButtonProfile(record);
  const auto originalAssignments = decodeAssignments(record, false);
  std::vector<std::byte> updated(record.begin(), record.end());
  if (const auto* assignment = std::get_if<ClickPresetChange>(&change)) {
    if (assignment->modeIndex >= originalAssignments.size()) {
      throw DeviceError("Click Programming presets can be assigned to N or 3.");
    }
    const auto sequence = clickSequence(assignment->preset);
    if (originalAssignments[assignment->modeIndex] == assignment->preset) {
      return updated;
    }
    const auto directory = wordAt(record, kFirstButtonTablePointerWord);
    const auto reference = storeButtonProfileSequence(updated, sequence);
    storeLittleEndianWord(updated, (directory + 1 + assignment->modeIndex) * kFlashWordSize, reference);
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
