#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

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

  // Returning to the double hit gives N and 3 OpenBlood's sequences, without WorkShop's movement words.
  const auto back = normalizeButtonProfile(makeClickProgrammingRecord(compact, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::doubleHit}));
  EXPECT_NO_THROW(verifyCustomButtonProfile(back));
  EXPECT_LT(wordAt(back, kLightingSectionPointerWord), wordAt(defaults, kLightingSectionPointerWord));
  const usize directory = wordAt(back, kFirstButtonTablePointerWord) & kButtonPointerMask;
  for (usize mode = 1; mode <= kProgrammableClickModes.size(); ++mode) {
    for (usize index = wordAt(back, directory + mode) & kButtonPointerMask; wordAt(back, index) != kButtonSequenceEnd; ++index) {
      EXPECT_NE(wordAt(back, index), 0x2609) << mode << " " << index;
    }
  }
  EXPECT_EQ(makeClickProgrammingRecord(back, ClickPresetChange{.modeIndex = 1, .preset = ClickPreset::tripleHit}), back);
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
