module ob;

namespace ob {

usize buttonProfileSize(const std::span<const std::byte, kButtonProfileHeaderSize> header, const bool includeDisabled) {
  const auto marker = littleEndianWord(header, 0);
  const auto second = littleEndianWord(header, kFlashWordSize);
  // The firmware checks only the first marker. A save that stopped between the two leaves the second one erased.
  if ((marker != kFlashProfileMarker && !(includeDisabled && marker == 0)) ||
      (second != kFlashProfileMarker && !(marker == kFlashProfileMarker && second == kDeferredProfileMarker))) {
    throw DeviceError("An enabled custom button profile is required.");
  }
  const usize lastSection = littleEndianWord(header, kButtonProfileLastSectionWord * kFlashWordSize);
  const usize words = lastSection + kButtonProfileEndWords;
  if (lastSection < kButtonProfileHeaderSize / kFlashWordSize || words > kMaxButtonProfileWords) {
    throw DeviceError("Unrecognized custom button profile length.");
  }
  return ((words + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkSize;
}

usize buttonProfileWriteSize(const usize recordSize) {
  static_assert(kMaxButtonProfileWords % kButtonProfileEraseBlockWords == 0);
  constexpr auto blockSize = kButtonProfileEraseBlockWords * kFlashWordSize;
  if (recordSize == 0 || recordSize % kProfileWriteChunkSize != 0 || recordSize > kMaxButtonProfileWords * kFlashWordSize) {
    throw DeviceError("Invalid custom button profile write length.");
  }
  return ((recordSize + blockSize - 1) / blockSize) * blockSize;
}

void verifyCustomButtonProfile(const std::span<const std::byte> record, const bool includeDisabled) {
  if (record.size() < kButtonProfileHeaderSize ||
      buttonProfileSize(record.first<kButtonProfileHeaderSize>(), includeDisabled) != record.size()) {
    throw DeviceError("The custom button profile length does not match its header.");
  }
  // WorkShop's checksums then cover the words in the external flash as well, which OpenBlood does not read.
  if (usesExternalFlash(record)) {
    return;
  }
  const auto [sum, weighted] = profileChecksums(record);
  if (sum != littleEndianWord(record, kProfileChecksumWord * kFlashWordSize) ||
      weighted != littleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize)) {
    throw DeviceError("The custom button profile checksums are invalid.");
  }
}

std::optional<usize> storedButtonProfiles(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    return std::nullopt;
  }
  const auto pointer = [&](const usize index) { return littleEndianWord(record, index * kFlashWordSize) & kButtonPointerMask; };
  // WorkShop places the button pointers and the two-word wheel tables before the wheel directory.
  const auto buttons = static_cast<usize>(pointer(kButtonDirectoryWord));
  const auto wheels = static_cast<usize>(pointer(kWheelDirectoryWord));
  constexpr auto wordsPerProfile = 1 + kWheelTableWords;
  if (buttons < kButtonProfileHeaderSize / kFlashWordSize || wheels <= buttons || (wheels - buttons) % wordsPerProfile != 0) {
    return std::nullopt;
  }
  const auto profiles = (wheels - buttons) / wordsPerProfile;
  return profiles <= kButtonProfileLimit ? std::optional{profiles} : std::nullopt;
}

std::array<u16, 2> profileChecksums(const std::span<const std::byte> record) {
  u32 sum = 0;
  u32 weighted = 0;
  for (usize index = kProfileDataWord; index < record.size() / kFlashWordSize; ++index) {
    const auto word = littleEndianWord(record, index * kFlashWordSize);
    sum += word;
    weighted += static_cast<u32>(index) * word;
  }
  return {static_cast<u16>(sum), static_cast<u16>(weighted)};
}

void updateProfileChecksums(const std::span<std::byte> record) {
  const auto [sum, weighted] = profileChecksums(record);
  storeLittleEndianWord(record, kProfileChecksumWord * kFlashWordSize, sum);
  storeLittleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize, weighted);
}

usize appendButtonProfileSection(std::vector<std::byte>& record, const std::span<const std::byte> section) {
  const auto start = record.size() / kFlashWordSize;
  const auto footer = start + section.size() / kFlashWordSize;
  const auto size = ((footer + kButtonProfileEndWords + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkWords;
  if (size > kMaxButtonProfileWords) {
    throw DeviceError("There is no room in the custom button profile for this assignment.");
  }
  std::array<std::byte, kButtonProfileEndWords * kFlashWordSize> footerData{};
  const auto oldFooter = littleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize);
  std::ranges::copy(std::span{record}.subspan(oldFooter * kFlashWordSize, footerData.size()), footerData.begin());
  record.resize(size * kFlashWordSize);
  std::ranges::copy(section, record.begin() + static_cast<isize>(start * kFlashWordSize));
  std::ranges::copy(footerData, record.begin() + static_cast<isize>(footer * kFlashWordSize));
  storeLittleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize, static_cast<u16>(footer));
  return start;
}

u16 storeButtonProfileSequence(std::vector<std::byte>& record, const std::span<const u16> words) {
  std::vector<std::byte> sequence(words.size() * kFlashWordSize);
  for (usize index = 0; index < words.size(); ++index) {
    storeLittleEndianWord(sequence, index * kFlashWordSize, words[index]);
  }
  for (usize offset = kButtonProfileHeaderSize; offset + sequence.size() <= record.size(); offset += kFlashWordSize) {
    if (std::ranges::equal(std::span{record}.subspan(offset, sequence.size()), sequence)) {
      return static_cast<u16>(kButtonSequenceFlag | (offset / kFlashWordSize));
    }
  }
  return static_cast<u16>(kButtonSequenceFlag | appendButtonProfileSection(record, sequence));
}

namespace {

// The section that word 11 points to starts with 16 references, of which the first three are the
// Left Click Programming modes. Six words of settings and the lighting section follow.
constexpr usize kReferenceWords = 16;
constexpr usize kMaxSequenceWords = 0x200;
// An effect of the separate LEDs has at least three words. It starts with 0000 and the number of a
// built-in effect, or it lists frames and ends with 0004 0000. The marker a4a4 follows.
constexpr usize kMinLedEffectWords = 3;
constexpr u16 kLedEffectLastFrame = 0x0004;

struct ProfileLayout {
  std::vector<u16> words;
  usize end;

  [[nodiscard]] u16 at(const usize index) const { return words.at(index); }
  [[nodiscard]] usize pointer(const usize index) const { return at(index) & kButtonPointerMask; }
  [[nodiscard]] bool inside(const usize start, const usize count) const { return start >= kButtonProfileHeaderSize / kFlashWordSize && start + count <= end; }
};

// Returns the sequence that starts at a reference, with its end word.
std::optional<std::vector<u16>> readSequence(const ProfileLayout& layout, const usize start) {
  for (usize index = start; index < layout.end && index < start + kMaxSequenceWords; ++index) {
    if (layout.at(index) == kButtonSequenceEnd) {
      return std::vector<u16>(layout.words.begin() + static_cast<isize>(start), layout.words.begin() + static_cast<isize>(index + 1));
    }
  }
  return std::nullopt;
}

// Returns the end of the last LED effect, which starts at a word, after its marker. Colors can look like
// an end, so the search goes backwards. The tables and sequences that an edit appends hold no marker.
std::optional<usize> lastLedEffectEnd(const ProfileLayout& layout, const usize start) {
  const auto shortest = start + kMinLedEffectWords - 1;
  for (auto index = layout.end; index-- > shortest;) {
    if (layout.at(index) == kFlashProfileMarker &&
        (index == shortest || (layout.at(index - 2) == kLedEffectLastFrame && layout.at(index - 1) == 0))) {
      return index + 1;
    }
  }
  return std::nullopt;
}

bool isReference(const u16 word) { return (word & kButtonSequenceFlag) == kButtonSequenceFlag; }

}  // namespace

std::vector<std::byte> normalizeButtonProfile(const std::span<const std::byte> record) {
  std::vector<std::byte> unchanged(record.begin(), record.end());
  constexpr usize headerWords = kButtonProfileHeaderSize / kFlashWordSize;
  if (record.size() < kButtonProfileHeaderSize || record.size() % kFlashWordSize != 0) {
    return unchanged;
  }
  ProfileLayout layout{.words = std::vector<u16>(record.size() / kFlashWordSize), .end = 0};
  for (usize index = 0; index < layout.words.size(); ++index) {
    layout.words[index] = littleEndianWord(record, index * kFlashWordSize);
  }
  layout.end = layout.pointer(kButtonProfileLastSectionWord);
  const bool external = usesExternalFlash(record);
  if (layout.end + kButtonProfileEndWords > layout.words.size() ||
      (!external && (layout.at(headerWords) != 0 || layout.at(headerWords + 1) != 0))) {
    return unchanged;
  }

  // WorkShop's layout: header, two zero words, sequences, the reference section, lighting, the
  // button tables, their directory, the wheel tables, their directory, the auxiliary table and
  // directory, five effects of the separate LEDs, and the end words that point to these effects.
  const auto stored = storedButtonProfiles(record);
  if (!stored) {
    return unchanged;
  }
  const auto profiles = *stored;
  const auto lightingWords = profiles * kLightingEntryWords;
  const auto references = layout.pointer(kFirstButtonTablePointerWord);
  const auto lighting = layout.pointer(kLightingSectionPointerWord);
  const auto buttonDirectory = layout.pointer(kButtonDirectoryWord);
  const auto wheelDirectory = layout.pointer(kWheelDirectoryWord);
  const auto auxiliaryDirectory = layout.pointer(kButtonAuxiliaryDirectoryWord);
  if (lighting != references + kReferenceSectionWords || !layout.inside(references, kReferenceSectionWords + lightingWords) ||
      !layout.inside(buttonDirectory, profiles) || !layout.inside(wheelDirectory, profiles) ||
      !layout.inside(auxiliaryDirectory, profiles)) {
    return unchanged;
  }
  const auto auxiliary = layout.pointer(auxiliaryDirectory);
  const auto effects = auxiliaryDirectory + profiles;
  if (auxiliary != wheelDirectory + profiles || auxiliary > auxiliaryDirectory || effects > layout.end) {
    return unchanged;
  }
  for (usize slot = 0; slot < profiles; ++slot) {
    if (layout.pointer(auxiliaryDirectory + slot) != auxiliary) {
      return unchanged;
    }
  }
  // An earlier edit may have left other words between the effects and the end words.
  std::optional<usize> effectsEnd;
  if (external) {
    // The table of the external sequences takes the place of the effects. Each entry has two words.
    effectsEnd = effects + 2 * static_cast<usize>(layout.at(kExternalSequenceCountWord));
    if (layout.pointer(kExternalSequenceTableWord) != effects || *effectsEnd > layout.end) {
      return unchanged;
    }
  } else {
    usize lastEffect = effects;
    for (usize index = 0; index < kButtonProfileEndWords; index += 2) {
      const auto target = layout.pointer(layout.end + index);
      if (target < effects || layout.at(layout.end + index + 1) != 0) {
        return unchanged;
      }
      lastEffect = std::max(lastEffect, target);
    }
    effectsEnd = lastLedEffectEnd(layout, lastEffect);
    if (!effectsEnd) {
      return unchanged;
    }
  }

  std::vector<usize> tables;
  for (usize slot = 0; slot < profiles; ++slot) {
    const auto table = layout.pointer(buttonDirectory + slot);
    if (!layout.inside(table, kButtonTableWords)) {
      return unchanged;
    }
    if (std::ranges::find(tables, table) == tables.end()) {
      tables.push_back(table);
    }
  }
  std::vector<usize> wheels;
  for (usize slot = 0; slot < profiles; ++slot) {
    const auto wheel = layout.pointer(wheelDirectory + slot);
    if (!layout.inside(wheel, kWheelTableWords)) {
      return unchanged;
    }
    if (std::ranges::find(wheels, wheel) == wheels.end()) {
      wheels.push_back(wheel);
    }
  }

  // The words that may hold references, in the order WorkShop stores their sequences.
  std::vector<usize> referenceWords;
  for (const auto table : tables) {
    for (usize index = 0; index < kButtonTableWords; ++index) {
      referenceWords.push_back(table + index);
    }
  }
  for (const auto wheel : wheels) {
    referenceWords.push_back(wheel);
    referenceWords.push_back(wheel + 1);
  }
  for (usize index = 0; index < kReferenceWords; ++index) {
    referenceWords.push_back(references + index);
  }

  std::vector<u16> out(layout.words.begin(), layout.words.begin() + static_cast<isize>(headerWords + 2));
  std::vector<std::pair<std::vector<u16>, u16>> sequences;
  std::map<usize, u16> relocated;
  for (const auto index : referenceWords) {
    const auto word = layout.at(index);
    if (!isReference(word) || relocated.contains(word & kButtonPointerMask)) {
      continue;
    }
    const auto sequence = readSequence(layout, word & kButtonPointerMask);
    if (!sequence) {
      return unchanged;
    }
    const auto stored = std::ranges::find(sequences, *sequence, &std::pair<std::vector<u16>, u16>::first);
    if (stored != sequences.end()) {
      relocated[word & kButtonPointerMask] = stored->second;
      continue;
    }
    const auto start = static_cast<u16>(out.size());
    sequences.emplace_back(*sequence, start);
    relocated[word & kButtonPointerMask] = start;
    out.insert(out.end(), sequence->begin(), sequence->end());
  }

  const auto copy = [&](const usize start, const usize count) {
    const auto placed = out.size();
    out.insert(out.end(), layout.words.begin() + static_cast<isize>(start), layout.words.begin() + static_cast<isize>(start + count));
    return placed;
  };
  // Points the reference words of a copied block at the relocated sequences.
  const auto relink = [&](const usize placed, const usize count) {
    for (usize index = placed; index < placed + count; ++index) {
      if (isReference(out[index])) {
        out[index] = static_cast<u16>(kButtonSequenceFlag | relocated.at(out[index] & kButtonPointerMask));
      }
    }
  };
  const auto pointTo = [](const u16 word, const usize target) { return static_cast<u16>((word & ~kButtonPointerMask) | target); };

  const auto newReferences = copy(references, kReferenceSectionWords);
  relink(newReferences, kReferenceWords);
  const auto newLighting = copy(lighting, lightingWords);
  std::map<usize, usize> tableMoves;
  for (const auto table : tables) {
    tableMoves[table] = copy(table, kButtonTableWords);
    relink(tableMoves[table], kButtonTableWords);
  }
  const auto newButtonDirectory = out.size();
  for (usize slot = 0; slot < profiles; ++slot) {
    out.push_back(pointTo(layout.at(buttonDirectory + slot), tableMoves.at(layout.pointer(buttonDirectory + slot))));
  }
  std::map<usize, usize> wheelMoves;
  for (const auto wheel : wheels) {
    wheelMoves[wheel] = copy(wheel, kWheelTableWords);
    relink(wheelMoves[wheel], kWheelTableWords);
  }
  const auto newWheelDirectory = out.size();
  for (usize slot = 0; slot < profiles; ++slot) {
    out.push_back(pointTo(layout.at(wheelDirectory + slot), wheelMoves.at(layout.pointer(wheelDirectory + slot))));
  }
  const auto newAuxiliary = copy(auxiliary, auxiliaryDirectory - auxiliary);
  const auto newAuxiliaryDirectory = out.size();
  for (usize slot = 0; slot < profiles; ++slot) {
    out.push_back(pointTo(layout.at(auxiliaryDirectory + slot), newAuxiliary));
  }
  const auto newEffects = copy(effects, *effectsEnd - effects);
  const auto newEnd = out.size();
  if (external) {
    // The end words are addresses in the external flash.
    copy(layout.end, kButtonProfileEndWords);
    out[kExternalSequenceTableWord] = static_cast<u16>(newEffects);
  }
  for (usize index = 0; !external && index < kButtonProfileEndWords; index += 2) {
    out.push_back(pointTo(layout.at(layout.end + index), layout.pointer(layout.end + index) - effects + newEffects));
    out.push_back(0);
  }
  if (out.size() > kMaxButtonProfileWords) {
    return unchanged;
  }

  out[kButtonDirectoryWord] = pointTo(out[kButtonDirectoryWord], newButtonDirectory);
  out[kWheelDirectoryWord] = pointTo(out[kWheelDirectoryWord], newWheelDirectory);
  out[kButtonAuxiliaryDirectoryWord] = pointTo(out[kButtonAuxiliaryDirectoryWord], newAuxiliaryDirectory);
  out[kLightingSectionPointerWord] = pointTo(out[kLightingSectionPointerWord], newLighting);
  out[kFirstButtonTablePointerWord] = pointTo(out[kFirstButtonTablePointerWord], newReferences);
  out[kButtonProfileLastSectionWord] = pointTo(out[kButtonProfileLastSectionWord], newEnd);
  out.resize(((out.size() + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkWords);

  std::vector<std::byte> normalized(out.size() * kFlashWordSize);
  for (usize index = 0; index < out.size(); ++index) {
    storeLittleEndianWord(normalized, index * kFlashWordSize, out[index]);
  }
  updateProfileChecksums(normalized);
  return normalized;
}

bool usesExternalFlash(const std::span<const std::byte> record) {
  constexpr usize headerWords = kExternalSequenceCountWord + 1;
  const auto words = record.size() / kFlashWordSize;
  if (words < headerWords || littleEndianWord(record, kExternalSequenceCountWord * kFlashWordSize) == 0) {
    return false;
  }
  const usize end = littleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize) & kButtonPointerMask;
  if (end + kButtonProfileEndWords > words) {
    return false;
  }
  for (usize index = 1; index < kButtonProfileEndWords; index += 2) {
    if ((littleEndianWord(record, (end + index) * kFlashWordSize) & kExternalEffectFlag) == 0) {
      return false;
    }
  }
  return true;
}

bool hasLedEffects(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    return false;
  }
  const auto words = record.size() / kFlashWordSize;
  const usize end = littleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize) & kButtonPointerMask;
  for (usize index = end; index < end + kButtonProfileEndWords && index < words; index += 2) {
    const usize effect = littleEndianWord(record, index * kFlashWordSize) & kButtonPointerMask;
    if (effect + 1 < words && (littleEndianWord(record, effect * kFlashWordSize) != 0 || littleEndianWord(record, (effect + 1) * kFlashWordSize) != 0)) {
      return true;
    }
  }
  return false;
}

HidReport makeProfileMarkerReport(const u16 address, const u16 marker) {
  HidReport report{
      kReportId, kProfileTransfer, kProfileWriteFinish, static_cast<std::byte>(address >> 8u), static_cast<std::byte>(address & 0xffu)};
  storeLittleEndianWord(report, kFlashHeaderSize, marker);
  return report;
}

std::vector<HidReport> makeProfileWriteReports(const u16 address, const std::span<const std::byte> record, const usize markerCount) {
  if (record.empty() || record.size() % kProfileWriteChunkSize != 0 ||
      record.size() / kFlashWordSize > static_cast<usize>(std::numeric_limits<u16>::max()) + 1 - address || markerCount == 0 ||
      markerCount > kProfileChecksumWord) {
    throw DeviceError("Invalid profile write size or marker count.");
  }

  const auto chunkCount = record.size() / kProfileWriteChunkSize;
  std::vector<HidReport> reports(chunkCount + markerCount);
  for (usize index = 0; index < chunkCount; ++index) {
    const auto chunkAddress = address + index * kProfileWriteChunkWords;
    auto& chunk = reports[index];
    chunk = {
        kReportId,
        kProfileTransfer,
        kProfileWriteChunk,
        static_cast<std::byte>(chunkAddress >> 8u),
        static_cast<std::byte>(chunkAddress & 0xffu),
        kProfileWriteFlag};
    std::ranges::copy(record.subspan(index * kProfileWriteChunkSize, kProfileWriteChunkSize), chunk.begin() + kFlashHeaderSize);
  }
  // The first marker makes the mouse use the record, so it is written last.
  for (usize index = 0; index < markerCount; ++index) {
    const auto offset = index * kFlashWordSize;
    storeLittleEndianWord(reports.front(), kFlashHeaderSize + offset, kDeferredProfileMarker);
    reports[reports.size() - 1 - index] = makeProfileMarkerReport(static_cast<u16>(address + index), littleEndianWord(record, offset));
  }
  return reports;
}

}  // namespace ob
