#pragma once

// Include it after the imports of std, foundation, and ob.

namespace ob {

// The movement words that a record can run without 260c before them. After one of them, the firmware
// skips key presses until the mouse restarts.
inline usize keyLockWords(const std::span<const std::byte> record) {
  const auto size = record.size() / kFlashWordSize;
  const auto word = [&](const usize index) { return index < size ? littleEndianWord(record, index * kFlashWordSize) : kButtonSequenceEnd; };
  const auto pointer = [&](const usize index) { return static_cast<usize>(word(index) & kButtonPointerMask); };
  std::vector<std::pair<usize, usize>> tables{{pointer(kFirstButtonTablePointerWord), kReferenceWords}};
  for (usize profile = 0; profile < storedButtonProfiles(record).value_or(0); ++profile) {
    tables.emplace_back(pointer(pointer(kButtonDirectoryWord) + profile), kButtonTableWords);
    tables.emplace_back(pointer(pointer(kWheelDirectoryWord) + profile), kWheelTableWords);
  }
  std::set<usize> sequences;
  for (const auto& [start, words] : tables) {
    for (usize index = start; index < start + words; ++index) {
      if ((word(index) & kButtonSequenceFlag) == kButtonSequenceFlag) {
        sequences.insert(pointer(index));
      }
    }
  }
  usize count = 0;
  for (const auto start : sequences) {
    bool allowed = false;
    for (usize index = start; word(index) != kButtonSequenceEnd; ++index) {
      allowed = allowed || word(index) == kSequenceMovementAllowed;
      count += !allowed && word(index) >= 0x4000 && word(index) < 0x8000 ? 1u : 0u;
    }
  }
  return count;
}

}  // namespace ob
