#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

void copyWords(const std::span<std::byte> record, const usize offset, const std::span<const u16> words) {
  for (usize index = 0; index < words.size(); ++index) {
    storeLittleEndianWord(record, (offset + index) * kFlashWordSize, words[index]);
  }
}

auto factoryProfile() {
  std::array<std::byte, kFactoryClickProfileWords * kFlashWordSize> record{};
  copyWords(record, 0, std::array<u16, 14>{0xa4a4, 0xa4a4, 0, 0, 0x0600, 0x0010, 1, 0x4036, 0x403d, 0, 0x4026, 0x4010, 0, 0});
  copyWords(record, 0x10, std::array<u16, 4>{0x262e, 0xc085, 0xc081, 0xc07d});
  copyWords(
      record,
      0x7d,
      std::array<u16, 16>{
          0x2501, 0x2819, 0x2401, 0x2855, 0x2501, 0x2819, 0x2401, 0x2855, 0x2501, 0x2819, 0x2401, 0x2855, 0x2501, 0x2819, 0x2401, 0x262f});
  return record;
}

auto customProfile(const std::span<const u16> thirdSequence, const u16 marker = 0xa4a4) {
  std::array<std::byte, 0xe0 * kFlashWordSize> record{};
  copyWords(record, 0, std::array<u16, 14>{marker, 0xa4a4, 0, 0, 0x0600, 0, 1, 0, 0, 0, 0, 0xb4, 0xffff, 0xd6});
  copyWords(
      record,
      0x8a,
      std::array<u16, 13>{0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f});
  copyWords(record, 0x97, thirdSequence);
  copyWords(record, 0xb4, std::array<u16, 3>{0x262e, 0xc08a, 0xc097});
  updateProfileChecksums(record);
  return record;
}

TEST(ClickProgramming, ReadsFactoryAssignmentsWithNoCustomProfile) {
  const std::array<std::byte, kButtonProfileHeaderSize> empty{};
  const auto result = decodeClickProgramming(factoryProfile(), empty);
  EXPECT_EQ(result.factory, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
  EXPECT_FALSE(result.custom);
}

TEST(ClickProgramming, RecognizesTheCapturedFourCombosSequence) {
  constexpr std::array<u16, 29> fourCombos{
      0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609,
      0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f,
  };
  const auto result = decodeClickProgramming(factoryProfile(), customProfile(fourCombos));
  ASSERT_TRUE(result.custom);
  EXPECT_TRUE(result.custom->enabled);
  EXPECT_FALSE(result.custom->swappedButtons);
  EXPECT_EQ(result.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::fourCombos}));
  EXPECT_EQ(result.custom->keyLocks, (ClickKeyLocks{true, true}));
}

TEST(ClickProgramming, ReadsTheSwapFlagWithoutChangingPresetDecoding) {
  auto custom = customProfile(std::array<u16, 3>{0x2502, 0x2840, 0x262f});
  copyWords(custom, 5, std::array<u16, 1>{0x0080});
  updateProfileChecksums(custom);
  const auto result = decodeClickProgramming(factoryProfile(), custom);
  ASSERT_TRUE(result.custom);
  EXPECT_TRUE(result.custom->swappedButtons);
  EXPECT_EQ(result.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::rightClick}));
}

TEST(ClickProgramming, ReadsTheRightClickPresetInADisabledCustomProfile) {
  const auto result = decodeClickProgramming(factoryProfile(), customProfile(std::array<u16, 3>{0x2502, 0x2840, 0x262f}, 0));
  ASSERT_TRUE(result.custom);
  EXPECT_FALSE(result.custom->enabled);
  EXPECT_EQ(result.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::rightClick}));
}

TEST(ClickProgramming, RejectsASequenceReferenceThatReachesTheDirectory) {
  auto custom = customProfile(std::array<u16, 1>{0x262f});
  copyWords(custom, 0xb6, std::array<u16, 1>{0xc0b4});
  updateProfileChecksums(custom);
  EXPECT_THROW(static_cast<void>(decodeClickProgramming(factoryProfile(), custom)), DeviceError);
}

TEST(ClickProgramming, AppendsAMissingPresetAndReusesItOnLaterAssignments) {
  const auto original = customProfile(std::array<u16, 1>{0x262f});
  const auto updated = makeClickProgrammingRecord(original, ClickPresetChange{.modeIndex = 1, .preset = ClickPreset::rightClick});
  EXPECT_GT(updated.size(), original.size());
  const auto afterFirst = decodeClickProgramming(factoryProfile(), updated);
  ASSERT_TRUE(afterFirst.custom);
  EXPECT_EQ(afterFirst.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::rightClick}));
  const auto reused = makeClickProgrammingRecord(updated, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::rightClick});
  EXPECT_EQ(reused.size(), updated.size());
  const auto afterSecond = decodeClickProgramming(factoryProfile(), reused);
  ASSERT_TRUE(afterSecond.custom);
  EXPECT_EQ(afterSecond.custom->assignments, (ClickAssignments{ClickPreset::rightClick, ClickPreset::rightClick}));
}

TEST(ClickProgramming, WritesEachBundledPresetToEitherSelector) {
  const auto original = customProfile(std::array<u16, 3>{0x2502, 0x2840, 0x262f});
  for (usize selector = 0; selector < kProgrammableClickModes.size(); ++selector) {
    for (const auto preset : kWritableClickPresets) {
      const auto record = makeClickProgrammingRecord(original, ClickPresetChange{.modeIndex = selector, .preset = preset});
      const auto result = decodeClickProgramming(factoryProfile(), record);
      ASSERT_TRUE(result.custom);
      ClickAssignments expected{ClickPreset::doubleHit, ClickPreset::rightClick};
      expected[selector] = preset;
      EXPECT_EQ(result.custom->assignments, expected);
    }
  }
}

std::vector<u16> sequenceWords(const std::span<const std::byte> record, const usize modeIndex) {
  const usize directory = littleEndianWord(record, kFirstButtonTablePointerWord * kFlashWordSize) & kButtonPointerMask;
  usize offset = littleEndianWord(record, (directory + 1 + modeIndex) * kFlashWordSize) & kButtonPointerMask;
  std::vector<u16> words;
  for (u16 word = 0; word != kButtonSequenceEnd; ++offset) {
    word = littleEndianWord(record, offset * kFlashWordSize);
    words.push_back(word);
  }
  return words;
}

TEST(ClickProgramming, WritesPresetsWithoutAMovementWord) {
  // 2609 4000 in WorkShop's gaps makes the firmware skip key presses until it restarts.
  const auto original = customProfile(std::array<u16, 3>{0x2502, 0x2840, 0x262f});
  const auto record = makeClickProgrammingRecord(original, ClickPresetChange{.modeIndex = 1, .preset = ClickPreset::tripleHit});
  EXPECT_EQ(
      sequenceWords(record, 1),
      (std::vector<u16>{
          0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f}));
  const auto result = decodeClickProgramming(factoryProfile(), record);
  ASSERT_TRUE(result.custom);
  EXPECT_EQ(result.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
  // Saving the same preset again leaves OpenBlood's sequence as it is and replaces WorkShop's.
  EXPECT_TRUE(std::ranges::equal(makeClickProgrammingRecord(record, ClickPresetChange{.modeIndex = 1, .preset = ClickPreset::tripleHit}), record));
  EXPECT_EQ(result.custom->keyLocks, (ClickKeyLocks{true, false}));
  const auto again = makeClickProgrammingRecord(record, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::doubleHit});
  EXPECT_EQ(decodeClickProgramming(factoryProfile(), again).custom->keyLocks, ClickKeyLocks{});
}

TEST(ClickProgramming, ReplacesTheWorkShopSequencesThatStopKeyPresses) {
  using Words = std::vector<u16>;
  EXPECT_EQ(
      withoutKeyLock({0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f}),
      (Words{0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f}));
  const Words tripleFire{0x2501, 0x2814, 0x2401, 0x2850, 0x408f, 0x2802, 0x2501, 0x2814, 0x2401, 0x2850, 0x7f8f, 0x2802, 0x2501, 0x2814, 0x2401, 0x2850, 0x262f};
  Words unlocked{0x260c};
  unlocked.append_range(tripleFire);
  EXPECT_EQ(withoutKeyLock(tripleFire), unlocked);
  // OpenBlood's sequences, the factory sequences, and unknown macros stay as they are.
  for (const auto& words : {
           unlocked,
           Words{0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f},
           Words{0x2502, 0x2840, 0x262f},
           Words{0x2501, 0x2819, 0x2401, 0x2855, 0x2501, 0x2819, 0x2401, 0x262f},
           Words{0x2501, 0x4101, 0x2401, 0x262f},
           Words{0x262f}}) {
    EXPECT_EQ(withoutKeyLock(words), words);
  }
}

TEST(ClickProgramming, SwapOnlyChangesTheFlagAndChecksums) {
  const auto original = customProfile(std::array<u16, 3>{0x2502, 0x2840, 0x262f});
  auto expected = original;
  copyWords(expected, 5, std::array<u16, 1>{0x0080});
  updateProfileChecksums(expected);

  const auto enabled = makeClickProgrammingRecord(original, ClickSwapChange{.enabled = true});
  EXPECT_TRUE(std::ranges::equal(enabled, expected));
  const auto disabled = makeClickProgrammingRecord(enabled, ClickSwapChange{.enabled = false});
  EXPECT_TRUE(std::ranges::equal(disabled, original));
}

}  // namespace
}  // namespace ob
