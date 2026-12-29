module ob;

namespace ob {
namespace {

// The presets that repeat a click, in the order of their clicks from two on.
constexpr std::array kRepeatedClickPresets{ClickPreset::doubleHit, ClickPreset::tripleHit, ClickPreset::fourCombos};
// The part of the checksums that WorkShop's default sequences and LED effects in an external flash chip add:
// on the S90Pro, S93Pro, and S95Pro, and on the P91Pro.
constexpr std::array<std::array<u16, 2>, 2> kExternalClickDefaultChecksums{{{0xeb76, 0x9e9c}, {0xa925, 0xb91a}}};
// The sequences there that stop key presses, by their address in the chip.
constexpr std::array kExternalClickPresets{
    std::pair{u32{0x7a}, ClickPreset::doubleHit},
    std::pair{u32{0x87}, ClickPreset::tripleHit},
    std::pair{u32{0x9c}, ClickPreset::fourCombos}};
constexpr u32 kExternalTripleFireAddress = 0;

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

bool isClickProfile(const std::span<const std::byte> record) {
  constexpr auto modeMask = static_cast<u16>(~(kButtonProfileOptionFlags | kClickSwapButtonsFlag));
  return record.size() >= kButtonProfileHeaderSize && (wordAt(record, kButtonProfileModeWord) & modeMask) == kClickProfileMode;
}

std::vector<u16> clickSequence(const ClickPreset preset, const std::span<const u16> gap = kCustomClickGap) {
  if (preset == ClickPreset::rightClick) {
    return {kClickRightSequence.begin(), kClickRightSequence.end()};
  }
  const auto choice = std::ranges::find(kRepeatedClickPresets, preset);
  if (choice == kRepeatedClickPresets.end()) {
    throw DeviceError("Unrecognized Click Programming preset.");
  }
  const auto clicks = static_cast<usize>(choice - kRepeatedClickPresets.begin()) + 2;
  std::vector<u16> sequence;
  for (usize index = 0; index < clicks; ++index) {
    sequence.insert(sequence.end(), kCustomClickPress.begin(), kCustomClickPress.end());
    if (index + 1 < clicks) {
      sequence.insert(sequence.end(), gap.begin(), gap.end());
    }
  }
  sequence.insert(sequence.end(), kCustomClickLastRelease.begin(), kCustomClickLastRelease.end());
  return sequence;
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

// WorkShop's checksums also cover the words in the external flash chip. What the record itself leaves of
// them therefore tells whether the chip holds the sequences and LED effects of WorkShop's default.
bool hasDefaultExternalSequences(const std::span<const std::byte> record) {
  if (!usesExternalFlash(record)) {
    return false;
  }
  const auto [sum, weighted] = profileChecksums(record);
  const std::array rest{
      static_cast<u16>(wordAt(record, kProfileChecksumWord) - sum), static_cast<u16>(wordAt(record, kProfileWeightedChecksumWord) - weighted)};
  return std::ranges::contains(kExternalClickDefaultChecksums, rest);
}

std::optional<u32> externalSequenceAddress(const std::span<const std::byte> record, const u16 reference) {
  const usize entry = reference & kExternalSequenceMask;
  const auto index = wordAt(record, kExternalSequenceTableWord) + 2 * entry;
  if ((reference & ~kExternalSequenceMask) != kExternalSequenceFlag || entry >= wordAt(record, kExternalSequenceCountWord) ||
      index + 2 > record.size() / kFlashWordSize) {
    return std::nullopt;
  }
  return static_cast<u32>(wordAt(record, index + 1)) << 16u | wordAt(record, index);
}

std::optional<ClickPreset> externalClickPreset(const std::span<const std::byte> record, const u16 reference) {
  const auto address = externalSequenceAddress(record, reference);
  const auto* entry = std::ranges::find(kExternalClickPresets, address, &std::pair<u32, ClickPreset>::first);
  return entry == kExternalClickPresets.end() ? std::nullopt : std::optional{entry->second};
}

DecodedAssignments decodeAssignments(const std::span<const std::byte> record, const bool factory) {
  constexpr auto headerWords = kButtonProfileHeaderSize / kFlashWordSize;
  if (!isClickProfile(record)) {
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
    if (!factory && hasDefaultExternalSequences(record)) {
      if (const auto preset = externalClickPreset(record, entry)) {
        decoded.presets[index] = *preset;
        decoded.keyLocks[index] = true;
        continue;
      }
    }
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

std::vector<u16> withoutKeyLock(std::vector<u16> sequence) {
  if (std::ranges::equal(sequence, kWorkShopTripleFireWords)) {
    return {kTripleFireWords.begin(), kTripleFireWords.end()};
  }
  for (const auto preset : kRepeatedClickPresets) {
    if (sequence == clickSequence(preset, kWorkShopClickGap)) {
      return clickSequence(preset);
    }
  }
  return sequence;
}

std::vector<std::byte> withoutExternalKeyLocks(const std::span<const std::byte> edited, const std::span<const std::byte> saved) {
  std::vector<std::byte> updated(edited.begin(), edited.end());
  if (!hasDefaultExternalSequences(saved)) {
    return updated;
  }
  const usize size = edited.size() / kFlashWordSize;
  const usize references = wordAt(edited, kFirstButtonTablePointerWord) & kButtonPointerMask;
  const usize directory = wordAt(edited, kButtonDirectoryWord) & kButtonPointerMask;
  // All profiles share one button table in Left Click Programming.
  const usize table = directory < size ? wordAt(edited, directory) & kButtonPointerMask : size;
  if (references + kReferenceWords > size || table + kButtonTableWords > size) {
    return updated;
  }
  // Appending a sequence moves neither the references nor the button table.
  bool replaced = false;
  const auto replace = [&](const usize start, const usize count) {
    for (usize index = start; index < start + count; ++index) {
      const auto word = wordAt(edited, index);
      std::vector<u16> sequence;
      if (const auto preset = externalClickPreset(edited, word)) {
        sequence = clickSequence(*preset);
      } else if (externalSequenceAddress(edited, word) == kExternalTripleFireAddress) {
        sequence.assign(kTripleFireWords.begin(), kTripleFireWords.end());
      } else {
        continue;
      }
      const auto reference = storeButtonProfileSequence(updated, sequence);
      storeLittleEndianWord(updated, index * kFlashWordSize, reference);
      replaced = true;
    }
  };
  replace(references, kReferenceWords);
  replace(table, kButtonTableWords);
  if (replaced) {
    updateProfileChecksums(updated);
  }
  return updated;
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
    if (original.presets[assignment->modeIndex] == assignment->preset && !original.keyLocks[assignment->modeIndex]) {
      return updated;
    }
    const auto reference = storeButtonProfileSequence(updated, requested);
    const auto directory = wordAt(record, kFirstButtonTablePointerWord);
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
