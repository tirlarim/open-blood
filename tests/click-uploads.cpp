#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

#include "key-locks.hpp"

namespace ob {
namespace {

using Json = nlohmann::json;

std::vector<std::byte> upload(const std::string_view step) {
  std::ifstream file(OPEN_BLOOD_A70_CLICK_UPLOADS_FIXTURE);
  const auto text = Json::parse(file).at("records").at(step).get<std::string>();
  std::vector<std::byte> bytes(text.size() / 2);
  for (usize index = 0; index < bytes.size(); ++index) {
    u8 value{};
    std::from_chars(text.data() + 2 * index, text.data() + 2 * index + 2, value, 16);
    bytes[index] = static_cast<std::byte>(value);
  }
  return bytes;
}

constexpr auto kClick = FlashFormat::clickProgramming;

// Each edit reproduces the next WorkShop upload of the Left Click Programming capture word for word.
TEST(ClickUploads, AssignsOrdinaryButtonsInTheSharedTable) {
  const auto tab = makeButtonAssignmentRecord(upload("n-four"), 0, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, kClick);
  EXPECT_EQ(tab, upload("back-tab"));
  const auto forward = makeButtonAssignmentRecord(tab, 0, ButtonInput::middle, {ButtonActionKind::mouse, 4}, kClick);
  EXPECT_EQ(forward, upload("middle-forward"));
}

TEST(ClickUploads, SavesTheSwapKeyResponseAndLightingEffect) {
  const auto swap = makeClickProgrammingRecord(upload("middle-forward"), ClickSwapChange{true});
  EXPECT_EQ(swap, upload("swap"));
  const auto keyResponse = makeKeyResponseRecord(swap, 7);
  EXPECT_EQ(keyResponse, upload("key-response"));
  EXPECT_EQ(makeLightingEffectRecord(keyResponse, LightingEffect::breathing), upload("lighting"));
}

TEST(ClickUploads, DecodesTheClickRecordButtons) {
  const auto assignments = decodeButtonAssignments(upload("middle-forward"), true, 0);
  const auto label = [&](const ButtonInput input) { return assignments.inputs[std::to_underlying(input)].action; };
  EXPECT_EQ(label(ButtonInput::back), "Keyboard tab");
  EXPECT_EQ(label(ButtonInput::middle), "Mouse forward");
  EXPECT_EQ(label(ButtonInput::top1), "Click mode 1");
  EXPECT_EQ(label(ButtonInput::topN), "Click mode N");
  EXPECT_EQ(label(ButtonInput::top3), "Click mode 3");
}

TEST(ClickUploads, KeepsTheClickModeSelectorsAndProfileOne) {
  const auto record = upload("n-four");
  const ButtonAction tab{ButtonActionKind::keyboard, 0x2b};
  for (const auto input : {ButtonInput::left, ButtonInput::top1, ButtonInput::topN, ButtonInput::top3}) {
    EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, input, tab, kClick), DeviceError) << std::to_underlying(input);
  }
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 1, ButtonInput::back, tab, kClick), DeviceError);
  // A click record is not a Full Key record, and the reverse.
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::back, tab), DeviceError);
  EXPECT_THROW(requireButtonProfileMode(record, FlashFormat::keyProgramming), DeviceError);
  EXPECT_NO_THROW(requireButtonProfileMode(upload("swap"), kClick));
}

std::vector<std::byte> bundled(const std::string_view path) {
  const auto bytes = bundledResource(path);
  return {bytes.begin(), bytes.end()};
}

u16 wordAt(const std::span<const std::byte> record, const usize index) { return littleEndianWord(record, index * kFlashWordSize); }

TEST(ClickUploads, KeepsWorkShopRecordsAsTheyAre) {
  for (const auto* step : {"n-four", "back-tab", "middle-forward", "swap", "key-response", "lighting"}) {
    EXPECT_EQ(normalizeButtonProfile(upload(step)), upload(step)) << step;
  }
  for (const auto* path : {"profiles/a70-click-buttons.bin", "profiles/a70-key-buttons.bin"}) {
    EXPECT_EQ(normalizeButtonProfile(bundled(path)), bundled(path)) << path;
  }
}

TEST(ClickUploads, DropsSequencesThatNothingReferences) {
  const auto defaults = bundled("profiles/a70-click-buttons.bin");
  const auto right = makeClickProgrammingRecord(defaults, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::rightClick});
  const auto compact = normalizeButtonProfile(right);
  EXPECT_LT(compact.size(), right.size());
  EXPECT_NO_THROW(verifyCustomButtonProfile(compact));
  // The compact record already holds the right click on N.
  EXPECT_EQ(makeClickProgrammingRecord(compact, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::rightClick}), compact);
  const auto before = decodeButtonAssignments(defaults, true, 0);
  const auto after = decodeButtonAssignments(compact, true, 0);
  for (usize index = 0; index < before.inputs.size(); ++index) {
    EXPECT_EQ(after.inputs[index].action, before.inputs[index].action) << kButtonInputNames[index];
  }

  const auto back = normalizeButtonProfile(makeClickProgrammingRecord(compact, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::doubleHit}), withoutKeyLock);
  EXPECT_NO_THROW(verifyCustomButtonProfile(back));
  EXPECT_EQ(makeClickProgrammingRecord(back, ClickPresetChange{.modeIndex = 1, .preset = ClickPreset::tripleHit}), back);
}

// Every WorkShop upload and default record of this mode has sequences that stop key presses: the click
// presets, and Triple Fire on a button that OpenBlood does not list.
TEST(ClickUploads, ReplacesTheSequencesThatStopKeyPresses) {
  std::vector<std::vector<std::byte>> records;
  for (const auto* step : {"n-four", "back-tab", "middle-forward", "swap", "key-response", "lighting"}) {
    records.push_back(upload(step));
  }
  std::set<std::string> defaults;
  for (const auto& profile : bundledDeviceCatalog().profiles()) {
    for (const auto& layout : profile.flashLayouts) {
      if (layout.defaultButtonProfile && defaults.insert(*layout.defaultButtonProfile).second) {
        const auto record = bundled(*layout.defaultButtonProfile);
        if (layout.format == kClick) {
          records.push_back(record);
        } else {
          EXPECT_EQ(keyLockWords(record), 0u) << *layout.defaultButtonProfile;
          EXPECT_EQ(normalizeButtonProfile(record, withoutKeyLock), record) << *layout.defaultButtonProfile;
        }
      }
    }
  }
  EXPECT_EQ(records.size(), 6u + 9u);
  for (usize index = 0; index < records.size(); ++index) {
    SCOPED_TRACE(index);
    const auto& record = records[index];
    EXPECT_GE(keyLockWords(record), 7u);
    const auto rebuilt = normalizeButtonProfile(record, withoutKeyLock);
    EXPECT_EQ(keyLockWords(rebuilt), 0u);
    EXPECT_NO_THROW(verifyCustomButtonProfile(rebuilt));
    EXPECT_EQ(normalizeButtonProfile(rebuilt, withoutKeyLock), rebuilt);
    const auto before = decodeButtonAssignments(record, true, 0);
    const auto after = decodeButtonAssignments(rebuilt, true, 0);
    for (usize input = 0; input < before.inputs.size(); ++input) {
      EXPECT_EQ(after.inputs[input].action, before.inputs[input].action) << kButtonInputNames[input];
    }
  }
}

// A long macro on a button does not keep the other sequences from being replaced.
TEST(ClickUploads, ReplacesPresetsNextToALongMacro) {
  auto record = bundled("profiles/a70-click-buttons.bin");
  std::vector<u16> macro;
  for (usize key = 0; key < 150; ++key) {
    macro.append_range(std::array<u16, 4>{0x2104, 0x2810, 0x2004, 0x2810});
  }
  macro.push_back(kButtonSequenceEnd);
  const auto reference = storeButtonProfileSequence(record, macro);
  const usize table = wordAt(record, wordAt(record, kButtonDirectoryWord) & kButtonPointerMask) & kButtonPointerMask;
  storeLittleEndianWord(record, (table + 6) * kFlashWordSize, reference);
  updateProfileChecksums(record);
  EXPECT_EQ(keyLockWords(record), 8u);
  const auto rebuilt = normalizeButtonProfile(record, withoutKeyLock);
  EXPECT_EQ(keyLockWords(rebuilt), 0u);
  const usize start = wordAt(rebuilt, (wordAt(rebuilt, wordAt(rebuilt, kButtonDirectoryWord) & kButtonPointerMask) & kButtonPointerMask) + 6) & kButtonPointerMask;
  for (usize index = 0; index < macro.size(); ++index) {
    ASSERT_EQ(wordAt(rebuilt, start + index), macro[index]) << index;
  }
}

// WorkShop's double hit is the end of its triple hit, so a reference can point into the triple hit.
TEST(ClickUploads, ReplacesAPresetInsideAnotherPreset) {
  auto record = bundled("profiles/a70-click-buttons.bin");
  const usize references = wordAt(record, kFirstButtonTablePointerWord) & kButtonPointerMask;
  const auto set = [&](const usize index, const u16 word) { storeLittleEndianWord(record, index * kFlashWordSize, word); };
  set(references + 1, static_cast<u16>(wordAt(record, references + 2) + 8));
  updateProfileChecksums(record);
  EXPECT_EQ(normalizeButtonProfile(record, withoutKeyLock), normalizeButtonProfile(bundled("profiles/a70-click-buttons.bin"), withoutKeyLock));
}

TEST(ClickUploads, StoresSequencesInWorkShopOrder) {
  // WorkShop's own upload after N -> four combos: the same sequences and reference section.
  // The edit stores WorkShop's four combos directly, because OpenBlood's presets omit its movement words.
  constexpr std::array<u16, 29> workshopFourCombos{
      0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609,
      0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x2608, 0x2850, 0x2609, 0x4000, 0x2501, 0x2608, 0x2814, 0x2401, 0x262f,
  };
  auto edited = bundled("profiles/a70-click-buttons.bin");
  const auto reference = storeButtonProfileSequence(edited, workshopFourCombos);
  storeLittleEndianWord(edited, ((wordAt(edited, kFirstButtonTablePointerWord) & kButtonPointerMask) + 1) * kFlashWordSize, reference);
  updateProfileChecksums(edited);
  const auto four = normalizeButtonProfile(edited);
  const auto workshop = upload("n-four");
  const usize lighting = wordAt(workshop, kLightingSectionPointerWord);
  ASSERT_EQ(wordAt(four, kLightingSectionPointerWord), lighting);
  for (usize index = kButtonProfileHeaderSize / kFlashWordSize; index < lighting; ++index) {
    EXPECT_EQ(wordAt(four, index), wordAt(workshop, index)) << index;
  }
}

TEST(ClickUploads, LeavesUnknownLayoutsAlone) {
  auto record = upload("swap");
  // A button directory past the end words is not WorkShop's layout.
  storeLittleEndianWord(record, kButtonDirectoryWord * kFlashWordSize, 0x3ff0);
  EXPECT_EQ(normalizeButtonProfile(record), record);
}

}  // namespace
}  // namespace ob
