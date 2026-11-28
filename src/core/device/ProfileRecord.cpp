module ob;

namespace ob {

usize buttonProfileSize(const std::span<const std::byte, kButtonProfileHeaderSize> header, const bool includeDisabled) {
  const auto marker = littleEndianWord(header, 0);
  if ((marker != kFlashProfileMarker && !(includeDisabled && marker == 0)) ||
      littleEndianWord(header, kFlashWordSize) != kFlashProfileMarker) {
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
  const auto [sum, weighted] = profileChecksums(record);
  if (sum != littleEndianWord(record, kProfileChecksumWord * kFlashWordSize) ||
      weighted != littleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize)) {
    throw DeviceError("The custom button profile checksums are invalid.");
  }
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

// The section that word 11 points to: 16 references, of which the first three are the
// Left Click Programming modes, and six words of settings. The lighting section follows it.
constexpr usize kReferenceSectionWords = kFirstButtonTableOffset - kLightingOffWords.size();
constexpr usize kReferenceWords = 16;
constexpr usize kMaxSequenceWords = 0x200;
constexpr usize kRecordTripleWords = 3;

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
  if (layout.end + kButtonProfileEndWords > layout.words.size() || layout.at(headerWords) != 0 || layout.at(headerWords + 1) != 0) {
    return unchanged;
  }

  // WorkShop's layout: header, two zero words, sequences, the reference section, lighting, the
  // button tables, their directory, the wheel tables, their directory, the auxiliary table and
  // directory, the record triples, and the end words that point to the triples.
  const auto references = layout.pointer(kFirstButtonTablePointerWord);
  const auto lighting = layout.pointer(kLightingSectionPointerWord);
  const auto buttonDirectory = layout.pointer(kButtonDirectoryWord);
  const auto wheelDirectory = layout.pointer(kWheelDirectoryWord);
  const auto auxiliaryDirectory = layout.pointer(kButtonAuxiliaryDirectoryWord);
  if (lighting != references + kReferenceSectionWords || !layout.inside(references, kFirstButtonTableOffset) ||
      !layout.inside(buttonDirectory, kButtonProfileLimit) || !layout.inside(wheelDirectory, kButtonProfileLimit) ||
      !layout.inside(auxiliaryDirectory, kButtonProfileLimit)) {
    return unchanged;
  }
  const auto auxiliary = layout.pointer(auxiliaryDirectory);
  const auto triples = auxiliaryDirectory + kButtonProfileLimit;
  if (auxiliary != wheelDirectory + kButtonProfileLimit || auxiliary > auxiliaryDirectory || triples > layout.end) {
    return unchanged;
  }
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
    if (layout.pointer(auxiliaryDirectory + slot) != auxiliary) {
      return unchanged;
    }
  }
  // The end words point to three-word entries after the auxiliary directory. An earlier edit may
  // have left other words between the entries and the end words.
  usize triplesEnd = triples;
  for (usize index = 0; index < kButtonProfileEndWords; index += 2) {
    const auto target = layout.pointer(layout.end + index);
    if (target < triples || target + kRecordTripleWords > layout.end || layout.at(layout.end + index + 1) != 0) {
      return unchanged;
    }
    triplesEnd = std::max(triplesEnd, target + kRecordTripleWords);
  }

  std::vector<usize> tables;
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
    const auto table = layout.pointer(buttonDirectory + slot);
    if (!layout.inside(table, kButtonTableWords)) {
      return unchanged;
    }
    if (std::ranges::find(tables, table) == tables.end()) {
      tables.push_back(table);
    }
  }
  std::vector<usize> wheels;
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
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
  const auto newLighting = copy(lighting, kLightingOffWords.size());
  std::map<usize, usize> tableMoves;
  for (const auto table : tables) {
    tableMoves[table] = copy(table, kButtonTableWords);
    relink(tableMoves[table], kButtonTableWords);
  }
  const auto newButtonDirectory = out.size();
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
    out.push_back(pointTo(layout.at(buttonDirectory + slot), tableMoves.at(layout.pointer(buttonDirectory + slot))));
  }
  std::map<usize, usize> wheelMoves;
  for (const auto wheel : wheels) {
    wheelMoves[wheel] = copy(wheel, kWheelTableWords);
    relink(wheelMoves[wheel], kWheelTableWords);
  }
  const auto newWheelDirectory = out.size();
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
    out.push_back(pointTo(layout.at(wheelDirectory + slot), wheelMoves.at(layout.pointer(wheelDirectory + slot))));
  }
  const auto newAuxiliary = copy(auxiliary, auxiliaryDirectory - auxiliary);
  const auto newAuxiliaryDirectory = out.size();
  for (usize slot = 0; slot < kButtonProfileLimit; ++slot) {
    out.push_back(pointTo(layout.at(auxiliaryDirectory + slot), newAuxiliary));
  }
  const auto newTriples = copy(triples, triplesEnd - triples);
  const auto newEnd = out.size();
  for (usize index = 0; index < kButtonProfileEndWords; index += 2) {
    out.push_back(pointTo(layout.at(layout.end + index), layout.pointer(layout.end + index) - triples + newTriples));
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
  for (usize index = 0; index < markerCount; ++index) {
    const auto offset = index * kFlashWordSize;
    storeLittleEndianWord(reports.front(), kFlashHeaderSize + offset, kDeferredProfileMarker);
    reports[chunkCount + index] = makeProfileMarkerReport(static_cast<u16>(address + index), littleEndianWord(record, offset));
  }
  return reports;
}

}  // namespace ob
