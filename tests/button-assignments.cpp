#include <fmt/format.h>
#include <gtest/gtest.h>

import std;
import foundation;
import ob;
import ob.cli;

namespace ob {
namespace {

auto makeButtonProfile() {
  std::array<std::byte, 160 * kFlashWordSize> record{};
  const auto set = [&](const usize index, const u16 value) {
    storeLittleEndianWord(record, index * kFlashWordSize, value);
  };
  set(0, 0xa4a4);
  set(1, 0xa4a4);
  set(4, 0x0200);
  set(5, 0x0040);
  set(7, 20);
  set(8, 23);
  set(13, 145);
  for (usize index = 0; index < 3; ++index) {
    set(20 + index, 40);
    set(23 + index, 100);
  }
  for (usize index = 0; index < 48; ++index) {
    set(40 + index, 0x262e);
  }
  set(40 + 4, 0x2504);
  set(40 + 5, 0x2404);
  set(40 + 20, 0x262a);
  set(100, 0x262c);
  set(101, 0x262b);
  set(145, 0x0068);
  updateProfileChecksums(record);
  return record;
}

auto makeWorkShopProfile(const u8 count = 3) {
  auto record = makeButtonProfile();
  const auto set = [&](const usize index, const u16 value) {
    storeLittleEndianWord(record, index * kFlashWordSize, value);
  };
  constexpr u16 buttons = 100;
  const auto wheels = static_cast<u16>(buttons + 3 * count);
  constexpr u16 auxiliary = 130;
  set(4, static_cast<u16>((count - 1) << 8u));
  set(7, buttons);
  set(8, wheels);
  set(9, auxiliary);
  for (usize index = 0; index < count; ++index) {
    const auto wheel = static_cast<u16>(buttons + count + 2 * index);
    set(buttons + index, 40);
    set(wheel, 0x262c);
    set(wheel + 1, 0x262b);
    set(wheels + index, wheel);
    set(auxiliary + index, 120);
  }
  updateProfileChecksums(record);
  return record;
}

TEST(ButtonAssignments, ChangesTheEnabledCountAndRetainsDisabledProfiles) {
  const auto original = makeWorkShopProfile();
  const auto reduced = makeButtonProfileCountRecord(original, 2);
  const auto status = decodeButtonProfileStatus(reduced, true, 0);
  EXPECT_EQ(status.enabledCount, 2);
  EXPECT_EQ(status.storedCount, 3);
  EXPECT_EQ(status.activeIndex, 0);
  EXPECT_THROW(static_cast<void>(makeButtonProfileSelectionReport(reduced, 2)), DeviceError);
  EXPECT_TRUE(std::ranges::equal(makeButtonProfileCountRecord(reduced, 3), original));
  for (usize index = 0; index < reduced.size(); ++index) {
    if (index / kFlashWordSize != kProfileChecksumWord && index / kFlashWordSize != kProfileWeightedChecksumWord &&
        index != kButtonTableLimitWord * kFlashWordSize + 1) {
      EXPECT_EQ(reduced[index], original[index]);
    }
  }
}

TEST(ButtonAssignments, RetainsTheAssignmentsOfDisabledProfilesWhenEditingTheActiveProfile) {
  const auto original = makeWorkShopProfile();
  const auto reduced = makeButtonProfileCountRecord(original, 1);
  const auto changed = makeButtonAssignmentRecord(reduced, 0, ButtonInput::middle, {ButtonActionKind::keyboard, 0x04});
  const auto withNewTrigger = makeButtonProfileTriggerRecord(changed, ButtonInput::topN);
  const auto reenabled = makeButtonProfileCountRecord(withNewTrigger, 3);
  const auto middle = std::to_underlying(ButtonInput::middle);
  EXPECT_EQ(decodeButtonAssignments(reenabled, true, 0).inputs[middle].action, "Keyboard a");
  EXPECT_EQ(decodeButtonAssignments(reenabled, true, 1).inputs[middle].action, "Mouse middle");
  EXPECT_EQ(decodeButtonProfileTrigger(reenabled, true), ButtonInput::topN);
}

TEST(ButtonAssignments, RejectsCountsThatRequireMissingProfiles) {
  const auto record = makeWorkShopProfile(2);
  const auto status = decodeButtonProfileStatus(record, true, 0);
  EXPECT_EQ(status.enabledCount, 2);
  EXPECT_EQ(status.storedCount, 2);
  EXPECT_THROW(static_cast<void>(makeButtonProfileCountRecord(record, 3)), DeviceError);
  EXPECT_THROW(static_cast<void>(makeButtonProfileCountRecord(record, 0)), DeviceError);
}

TEST(ButtonAssignments, ParsesTheEnabledProfileCount) {
  const std::array valid{"bloody", "button-profile-count-set", "2"};
  const auto command = std::get<ButtonProfileCountSetCommand>(parseCommandLine(static_cast<i32>(valid.size()), valid.data()));
  EXPECT_EQ(command.enabledCount, 2);
  const std::array invalid{"bloody", "button-profile-count-set", "0"};
  const auto rejected = std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(invalid.size()), invalid.data()));
  EXPECT_NE(rejected.code, 0);
}

TEST(ButtonAssignments, ReadsPhysicalAndWheelAssignmentsFromTheirDirectories) {
  const auto record = makeButtonProfile();
  const auto assignments = decodeButtonAssignments(record, true, 1);
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::middle)].action, "Mouse middle");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::top3)].action, "Profile switch");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::scrollUp)].action, "Scroll Up");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::scrollDown)].action, "Scroll Down");
}

TEST(ButtonAssignments, SelectsTheRequestedTableAndKeepsTheSavedDelay) {
  auto record = makeButtonProfile();
  storeLittleEndianWord(record, kKeyResponseCodeOffset, 0x0008);
  updateProfileChecksums(record);
  const auto report = makeButtonProfileSelectionReport(record, 2);
  EXPECT_EQ(report[0], std::byte{0x07});
  EXPECT_EQ(report[1], std::byte{0x0c});
  EXPECT_EQ(report[8], std::byte{0x02});
  EXPECT_EQ(report[9], std::byte{0x82});
  EXPECT_EQ(report[10], std::byte{0x08});
  EXPECT_THROW(static_cast<void>(makeButtonProfileSelectionReport(record, 3)), DeviceError);
}

TEST(ButtonAssignments, ParsesOneBasedProfileNumbers) {
  const std::array valid{"bloody", "button-profile-select", "7"};
  const auto command = std::get<ButtonProfileSelectCommand>(parseCommandLine(static_cast<i32>(valid.size()), valid.data()));
  EXPECT_EQ(command.profile, 6);
  const std::array invalid{"bloody", "button-profile-select", "8"};
  const auto rejected = std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(invalid.size()), invalid.data()));
  EXPECT_NE(rejected.code, 0);
}

TEST(ButtonAssignments, MovesTheProfileTriggerAcrossDistinctAndSharedTables) {
  const auto original = makeButtonAssignmentRecord(makeButtonProfile(), 1, ButtonInput::topN, {ButtonActionKind::cpi, 1});
  EXPECT_EQ(decodeButtonProfileTrigger(original, true), ButtonInput::top3);
  const auto updated = makeButtonProfileTriggerRecord(original, ButtonInput::topN);
  EXPECT_EQ(updated.size(), original.size());
  EXPECT_EQ(decodeButtonProfileTrigger(updated, true), ButtonInput::topN);
  EXPECT_EQ(makeButtonProfileTriggerRecord(updated, ButtonInput::topN), updated);
  for (u8 index = 0; index < 3; ++index) {
    const auto before = decodeButtonAssignments(original, true, index);
    const auto after = decodeButtonAssignments(updated, true, index);
    for (usize input = 0; input < kButtonInputNames.size(); ++input) {
      const auto button = static_cast<ButtonInput>(input);
      if (button == ButtonInput::topN) {
        EXPECT_EQ(after.inputs[input].words, (ButtonActionWords{0x262a, 0x262e}));
      } else if (button == ButtonInput::top3) {
        EXPECT_EQ(after.inputs[input].words, (ButtonActionWords{0x262e, 0x262e}));
      } else {
        EXPECT_EQ(after.inputs[input].words, before.inputs[input].words);
      }
    }
  }
}

TEST(ButtonAssignments, ReadsAndSetsAnUnassignedProfileTrigger) {
  auto record = makeButtonProfile();
  storeLittleEndianWord(record, (40 + 20) * kFlashWordSize, 0x262e);
  updateProfileChecksums(record);
  EXPECT_FALSE(decodeButtonProfileTrigger(record, true));
  const auto updated = makeButtonProfileTriggerRecord(record, ButtonInput::middle);
  EXPECT_EQ(decodeButtonProfileTrigger(updated, true), ButtonInput::middle);
  EXPECT_THROW(static_cast<void>(makeButtonProfileTriggerRecord(record, ButtonInput::left)), DeviceError);
}

TEST(ButtonAssignments, RefusesAmbiguousProfileTriggers) {
  auto record = makeButtonProfile();
  storeLittleEndianWord(record, (40 + 18) * kFlashWordSize, 0x262a);
  updateProfileChecksums(record);
  EXPECT_THROW(static_cast<void>(decodeButtonProfileTrigger(record, true)), DeviceError);
  EXPECT_THROW(static_cast<void>(makeButtonProfileTriggerRecord(record, ButtonInput::middle)), DeviceError);
}

TEST(ButtonAssignments, ParsesOnlySupportedTriggerButtons) {
  const std::array valid{"bloody", "button-profile-trigger-set", "N"};
  const auto command = std::get<ButtonProfileTriggerSetCommand>(parseCommandLine(static_cast<i32>(valid.size()), valid.data()));
  EXPECT_EQ(command.input, ButtonInput::topN);
  const std::array invalid{"bloody", "button-profile-trigger-set", "scroll-up"};
  const auto rejected = std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(invalid.size()), invalid.data()));
  EXPECT_NE(rejected.code, 0);
}

TEST(ButtonAssignments, DuplicatesSharedTableWithoutChangingOtherProfiles) {
  const auto record = makeButtonProfile();
  const auto changed = makeButtonAssignmentRecord(record, 1, ButtonInput::middle, {ButtonActionKind::keyboard, 0x04});
  const auto middle = std::to_underlying(ButtonInput::middle);
  EXPECT_EQ(decodeButtonAssignments(changed, true, 1).inputs[middle].action, "Keyboard a");
  EXPECT_EQ(decodeButtonAssignments(changed, true, 0).inputs[middle].action, "Mouse middle");
  EXPECT_EQ(decodeButtonAssignments(changed, true, 2).inputs[middle].action, "Mouse middle");
  EXPECT_EQ(littleEndianWord(changed, 145 * kFlashWordSize), 0x0068);
  const auto restored = makeButtonAssignmentRecord(changed, 1, ButtonInput::middle, {ButtonActionKind::mouse, 2});
  EXPECT_EQ(restored.size(), changed.size());
  EXPECT_EQ(decodeButtonAssignments(restored, true, 1).inputs[middle].action, "Mouse middle");
}

TEST(ButtonAssignments, EncodesACompleteKeyboardTapForTheWheel) {
  const auto record = makeButtonProfile();
  const auto changed = makeButtonAssignmentRecord(record, 0, ButtonInput::scrollUp, {ButtonActionKind::keyboard, 0x42});
  const auto scrollUp = std::to_underlying(ButtonInput::scrollUp);
  const auto scrollDown = std::to_underlying(ButtonInput::scrollDown);
  const auto assignments = decodeButtonAssignments(changed, true, 0);
  EXPECT_EQ(assignments.inputs[scrollUp].action, "Keyboard f9");
  EXPECT_EQ(assignments.inputs[scrollUp].keyboardUsage, u8{0x42});
  EXPECT_EQ(assignments.inputs[scrollDown].action, "Scroll Down");
  EXPECT_FALSE(assignments.inputs[scrollDown].keyboardUsage);
  EXPECT_EQ(decodeButtonAssignments(changed, true, 1).inputs[scrollUp].action, "Scroll Up");
}

TEST(ButtonAssignments, EncodesTheCapturedStandardAndModifierKeyPairs) {
  struct Sample {
    const char* key;
    ButtonActionWords words;
  };
  constexpr std::array samples{
      Sample{"tab", {0x212b, 0x202b}},
      Sample{"print-screen", {0x2146, 0x2046}},
      Sample{"keypad-enter", {0x2158, 0x2058}},
      Sample{"left-shift", {0x2302, 0x2202}},
      Sample{"right-alt", {0x2340, 0x2240}},
  };
  for (const auto& sample : samples) {
    SCOPED_TRACE(sample.key);
    const std::array argv{"bloody", "button-set", "middle", "--key", sample.key};
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    const auto record = makeButtonAssignmentRecord(makeButtonProfile(), 0, command.input, command.action);
    const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(binding.words, sample.words);
    EXPECT_EQ(binding.action, fmt::format("Keyboard {}", sample.key));
    EXPECT_EQ(binding.keyboardUsage, command.action.value);
  }
}

TEST(ButtonAssignments, EncodesTheCapturedModifierTapForTheWheel) {
  const auto record = makeButtonAssignmentRecord(makeButtonProfile(), 0, ButtonInput::scrollUp, {ButtonActionKind::keyboard, 0xe1});
  const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(ButtonInput::scrollUp)];
  EXPECT_EQ(binding.action, "Keyboard left-shift");
  EXPECT_EQ(binding.keyboardUsage, u8{0xe1});
  EXPECT_FALSE(binding.words.release);
  ASSERT_EQ(binding.words.press & 0xc000, 0xc000);
  const usize offset = binding.words.press & 0x3fff;
  constexpr std::array expected{0x2302, 0x2810, 0x2202, 0x262f};
  ASSERT_LE((offset + expected.size()) * kFlashWordSize, record.size());
  for (usize index = 0; index < expected.size(); ++index) {
    EXPECT_EQ(littleEndianWord(record, (offset + index) * kFlashWordSize), expected[index]);
  }
}

std::vector<u16> storedSequence(const std::span<const std::byte> record, const u16 reference) {
  EXPECT_EQ(reference & 0xc000, 0xc000);
  std::vector<u16> words;
  for (usize index = reference & 0x3fffu; index * kFlashWordSize < record.size(); ++index) {
    words.push_back(littleEndianWord(record, index * kFlashWordSize));
    if (words.back() == 0x262f) {
      break;
    }
  }
  return words;
}

TEST(ButtonAssignments, EncodesTheCapturedKeyboardShortcuts) {
  struct Sample {
    std::vector<const char*> arguments;
    std::string_view label;
    u8 usage;
    u8 modifiers;
    std::vector<u16> press;
    std::vector<u16> release;
  };

  // WorkShop saved these for Ctrl+Shift+U, Windows+Ctrl+Alt+Shift+NumPad 5, and Alt+A.
  const std::array samples{
      Sample{
          {"back", "--key", "u", "--modifier", "shift", "--modifier", "ctrl"},
          "Keyboard ctrl+shift+u",
          0x18,
          0x03,
          {0x2301, 0x2302, 0x2118, 0x262f},
          {0x2018, 0x2202, 0x2201, 0x262f}},
      Sample{
          {"forward", "--key", "keypad-5", "--modifier", "gui", "--modifier", "ctrl", "--modifier", "alt", "--modifier", "shift"},
          "Keyboard ctrl+shift+alt+gui+keypad-5",
          0x5d,
          0x0f,
          {0x2301, 0x2302, 0x2304, 0x2308, 0x215d, 0x262f},
          {0x205d, 0x2208, 0x2204, 0x2202, 0x2201, 0x262f}},
      Sample{
          {"scroll-down", "--key", "a", "--modifier", "alt"},
          "Keyboard alt+a",
          0x04,
          0x04,
          {0x2304, 0x2104, 0x2810, 0x2004, 0x2204, 0x262f},
          {}},
  };
  for (const auto& sample : samples) {
    SCOPED_TRACE(sample.label);
    std::vector<const char*> argv{"bloody", "button-set"};
    argv.append_range(sample.arguments);
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    EXPECT_EQ(command.action.modifiers, sample.modifiers);
    const auto record = makeButtonAssignmentRecord(makeButtonProfile(), 0, command.input, command.action);
    const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(binding.action, sample.label);
    EXPECT_EQ(binding.keyboardUsage, sample.usage);
    EXPECT_EQ(binding.keyboardModifiers, sample.modifiers);
    EXPECT_EQ(storedSequence(record, binding.words.press), sample.press);
    if (sample.release.empty()) {
      EXPECT_FALSE(binding.words.release);
    } else {
      ASSERT_TRUE(binding.words.release);
      EXPECT_EQ(storedSequence(record, *binding.words.release), sample.release);
    }
  }
}

TEST(ButtonAssignments, NamesCtrlShortcutsThatMatchOfficeHotKeysAsOffice) {
  const auto record = makeButtonAssignmentRecord(makeButtonProfile(), 0, ButtonInput::back, {ButtonActionKind::keyboard, 0x06, 0x01});
  const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(ButtonInput::back)];
  EXPECT_EQ(binding.action, "Copy (Ctrl+C)");
  EXPECT_FALSE(binding.keyboardUsage);
  EXPECT_EQ(binding.keyboardModifiers, 0);
}

TEST(ButtonAssignments, RejectsModifiersOnAModifierKey) {
  EXPECT_THROW(
      static_cast<void>(makeButtonAssignmentRecord(makeButtonProfile(), 0, ButtonInput::back, {ButtonActionKind::keyboard, 0xe1, 0x01})),
      DeviceError);
  const std::array argv{"bloody", "button-set", "back", "--mouse", "left", "--modifier", "ctrl"};
  const auto parsed = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CommandLineExit>(parsed));
  EXPECT_EQ(std::get<CommandLineExit>(parsed).code, 2);
}

TEST(ButtonAssignments, EncodesCapturedMouseClicksForBothWheelDirections) {
  const auto original = makeButtonProfile();
  const auto up = makeButtonAssignmentRecord(original, 0, ButtonInput::scrollUp, {ButtonActionKind::mouse, 2});
  const auto record = makeButtonAssignmentRecord(up, 0, ButtonInput::scrollDown, {ButtonActionKind::mouse, 3});
  const auto bindings = decodeButtonAssignments(record, true, 0).inputs;
  const auto check = [&](const ButtonInput input, const std::string_view label, const std::array<u16, 3>& expected) {
    const auto& binding = bindings[std::to_underlying(input)];
    EXPECT_EQ(binding.action, label);
    EXPECT_FALSE(binding.words.release);
    ASSERT_EQ(binding.words.press & 0xc000, 0xc000);
    const usize offset = binding.words.press & 0x3fff;
    ASSERT_LE((offset + expected.size()) * kFlashWordSize, record.size());
    for (usize index = 0; index < expected.size(); ++index) {
      EXPECT_EQ(littleEndianWord(record, (offset + index) * kFlashWordSize), expected[index]);
    }
  };
  check(ButtonInput::scrollUp, "Mouse middle", {0x2504, 0x2404, 0x262f});
  check(ButtonInput::scrollDown, "Mouse back", {0x2508, 0x2408, 0x262f});
  const auto otherProfile = decodeButtonAssignments(record, true, 1).inputs;
  EXPECT_EQ(otherProfile[std::to_underlying(ButtonInput::scrollUp)].action, "Scroll Up");
  EXPECT_EQ(otherProfile[std::to_underlying(ButtonInput::scrollDown)].action, "Scroll Down");
}

TEST(ButtonAssignments, RefusesReservedInputs) {
  auto record = makeButtonProfile();
  const ButtonAction key{ButtonActionKind::keyboard, 0x04};
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::top3, key), DeviceError);
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::left, key), DeviceError);
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 1, ButtonInput::top3, key), DeviceError);
  const auto edited = makeButtonAssignmentRecord(record, 1, ButtonInput::left, key);
  EXPECT_EQ(decodeButtonAssignments(edited, true, 1).inputs[std::to_underlying(ButtonInput::left)].action, "Keyboard a");
  EXPECT_EQ(decodeButtonAssignments(edited, true, 0).inputs[std::to_underlying(ButtonInput::left)].action, "No Setting");

  storeLittleEndianWord(record, (40 + 8) * kFlashWordSize, 0x262a);
  storeLittleEndianWord(record, (40 + 20) * kFlashWordSize, 0x262e);
  updateProfileChecksums(record);
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::forward, key), DeviceError);
  EXPECT_NO_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::top3, key));
}

TEST(ButtonAssignments, ReadsTheActiveTableWithButtonStatusFlags) {
  HidReport report{std::byte{7}, std::byte{1}, std::byte{0x10}};
  report[7] = std::byte{2};
  const auto status = decodeLiveCpiStatus(report);
  ASSERT_TRUE(status);
  EXPECT_EQ(status->buttonTableIndex, 2);
}

TEST(ButtonAssignments, ReadsReverseYAxisAndEncodesCpiPresetActions) {
  auto record = makeButtonProfile();
  storeLittleEndianWord(record, (40 + 8) * kFlashWordSize, 0x260b);
  updateProfileChecksums(record);
  const auto reverseBinding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(ButtonInput::forward)];
  EXPECT_EQ(reverseBinding.words, (ButtonActionWords{0x260b, 0x262e}));
  EXPECT_EQ(reverseBinding.action, "Reverse Y-axis");
  EXPECT_FALSE(reverseBinding.cpiAction);

  struct Sample {
    ButtonCpiAction action;
    u16 press;
    std::string_view label;
  };
  constexpr std::array actions{
      Sample{ButtonCpiAction::up, 0x2627, "CPI+"},
      Sample{ButtonCpiAction::down, 0x2625, "CPI-"},
      Sample{ButtonCpiAction::cycle, 0x2626, "CPI Cycling"},
  };
  for (const auto& [action, press, label] : actions) {
    const auto cpi = makeButtonAssignmentRecord(record, 0, ButtonInput::topN, {ButtonActionKind::cpi, std::to_underlying(action)});
    const auto binding = decodeButtonAssignments(cpi, true, 0).inputs[std::to_underlying(ButtonInput::topN)];
    EXPECT_EQ(binding.words, (ButtonActionWords{press, 0x262e}));
    EXPECT_EQ(binding.cpiAction, action);
    EXPECT_EQ(binding.action, label);
  }
}

TEST(ButtonAssignments, EncodesTheHeldCpiOverrideForRightAndSideButtons) {
  const auto record = makeButtonProfile();
  const ButtonAction hold{ButtonActionKind::cpi, std::to_underlying(ButtonCpiAction::hold)};
  for (const auto input : {ButtonInput::right, ButtonInput::back, ButtonInput::forward}) {
    const auto changed = makeButtonAssignmentRecord(record, 0, input, hold);
    const auto binding = decodeButtonAssignments(changed, true, 0).inputs[std::to_underlying(input)];
    EXPECT_EQ(binding.words, (ButtonActionWords{0x2628, 0x2629}));
    EXPECT_EQ(binding.action, "Hold CPI (Sniper Rifle 1)");
  }
  for (const auto input : {ButtonInput::middle, ButtonInput::topN, ButtonInput::scrollUp}) {
    EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, input, hold), DeviceError);
  }
}

TEST(ButtonAssignments, WritesAndRecognizesAllCapturedSniperPresets) {
  struct Sample {
    const char* preset;
    std::string_view label;
    std::vector<u16> press;
    std::vector<u16> release;
  };
  const std::array samples{
      Sample{"1", "Hold CPI (Sniper Rifle 1)", {0x2628}, {0x2629}},
      Sample{"2", "Sniper Rifle 2", {0x2502, 0x2628, 0x262f}, {0x2402, 0x2629, 0x262f}},
      Sample{"3", "Sniper Rifle 3", {0x2502, 0x2810, 0x2402, 0x2628, 0x262f}, {0x2402, 0x2629, 0x262f}},
      Sample{
          "4", "Sniper Rifle 4", {0x2502, 0x2878, 0x2402, 0x2878, 0x2502, 0x2864, 0x2402, 0x2628, 0x262f}, {0x2402, 0x2629, 0x262f}},
      Sample{"5", "Sniper Rifle 5", {0x2502, 0x28e6, 0x2501, 0x2810, 0x2401, 0x2832, 0x2402, 0x280a, 0x262f}, {0x262e}},
      Sample{"6",
             "Sniper Rifle 6",
             {0x2501, 0x2810, 0x2401, 0x2832, 0x2120, 0x2810, 0x2020, 0x2832, 0x2114, 0x2810, 0x2014, 0x2832, 0x262f},
             {0x262e}},
  };
  const auto original = makeButtonProfile();
  for (const auto& sample : samples) {
    SCOPED_TRACE(sample.label);
    const std::array argv{"bloody", "button-set", "forward", "--sniper", sample.preset};
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    const auto record = makeButtonAssignmentRecord(original, 0, command.input, command.action);
    const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(binding.action, sample.label);
    const auto check = [&](const u16 reference, const std::span<const u16> expected) {
      if (expected.size() == 1) {
        EXPECT_EQ(reference, expected.front());
        return;
      }
      ASSERT_EQ(reference & 0xc000, 0xc000);
      const usize offset = reference & 0x3fff;
      ASSERT_LE((offset + expected.size()) * kFlashWordSize, record.size());
      for (usize index = 0; index < expected.size(); ++index) {
        EXPECT_EQ(littleEndianWord(record, (offset + index) * kFlashWordSize), expected[index]);
      }
    };
    check(binding.words.press, sample.press);
    ASSERT_TRUE(binding.words.release);
    check(*binding.words.release, sample.release);
  }

  const std::array outOfRange{"bloody", "button-set", "forward", "--sniper", "7"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(outOfRange.size()), outOfRange.data())).code, 2);
  EXPECT_THROW(
      std::ignore = makeButtonAssignmentRecord(original, 0, ButtonInput::middle, {ButtonActionKind::sniper, 2}), DeviceError);
}

TEST(ButtonAssignments, ReusesTheCapturedOfficeKeySequence) {
  const auto record = makeButtonProfile();
  const ButtonAction copy{ButtonActionKind::office, std::to_underlying(OfficeAction::copy)};
  const auto changed = makeButtonAssignmentRecord(record, 0, ButtonInput::top1, copy);
  const auto binding = decodeButtonAssignments(changed, true, 0).inputs[std::to_underlying(ButtonInput::top1)];
  EXPECT_EQ(binding.action, "Copy (Ctrl+C)");
  const auto assertWords = [&](const u16 reference, const std::array<u16, 3> expected) {
    ASSERT_EQ(reference & 0xc000, 0xc000);
    const auto start = static_cast<usize>(reference & 0x3fff);
    ASSERT_LE(start + expected.size(), changed.size() / kFlashWordSize);
    for (usize index = 0; index < expected.size(); ++index) {
      EXPECT_EQ(littleEndianWord(changed, (start + index) * kFlashWordSize), expected[index]);
    }
  };
  assertWords(binding.words.press, {0x2301, 0x2106, 0x262f});
  ASSERT_TRUE(binding.words.release);
  assertWords(*binding.words.release, {0x2006, 0x2201, 0x262f});
  EXPECT_EQ(makeButtonAssignmentRecord(changed, 0, ButtonInput::top1, copy), changed);
}

TEST(ButtonAssignments, EncodesCapturedOfficeShortcutsFromTheCli) {
  struct Shortcut {
    const char* argument;
    std::string_view label;
    u16 keyDown;
    u16 keyUp;
  };
  constexpr std::array shortcuts{
      Shortcut{"cut", "Cut (Ctrl+X)", 0x211b, 0x201b},
      Shortcut{"search", "Find (Ctrl+F)", 0x2109, 0x2009},
      Shortcut{"select-all", "Select all (Ctrl+A)", 0x2104, 0x2004},
      Shortcut{"undo", "Undo (Ctrl+Z)", 0x211d, 0x201d},
      Shortcut{"redo", "Redo (Ctrl+Y)", 0x211c, 0x201c},
      Shortcut{"new-file", "New file (Ctrl+N)", 0x2111, 0x2011},
      Shortcut{"open-file", "Open file (Ctrl+O)", 0x2112, 0x2012},
      Shortcut{"save-file", "Save file (Ctrl+S)", 0x2116, 0x2016},
      Shortcut{"print", "Print (Ctrl+P)", 0x2113, 0x2013},
  };
  const auto original = makeButtonProfile();
  for (const auto& shortcut : shortcuts) {
    SCOPED_TRACE(shortcut.argument);
    const std::array argv{"bloody", "button-set", "middle", "--office", shortcut.argument};
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    const auto record = makeButtonAssignmentRecord(original, 0, command.input, command.action);
    const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(binding.action, shortcut.label);
    const auto check = [&](u16 pointer, const std::array<u16, 3>& expected) {
      ASSERT_EQ(pointer & 0xc000, 0xc000);
      const usize offset = pointer & 0x3fff;
      ASSERT_LE((offset + expected.size()) * kFlashWordSize, record.size());
      for (usize index = 0; index < expected.size(); ++index) {
        EXPECT_EQ(littleEndianWord(record, (offset + index) * kFlashWordSize), expected[index]);
      }
    };
    check(binding.words.press, {0x2301, shortcut.keyDown, 0x262f});
    ASSERT_TRUE(binding.words.release);
    check(*binding.words.release, {shortcut.keyUp, 0x2201, 0x262f});
  }
}

TEST(ButtonAssignments, ReadsAndWritesCapturedOfficePressSequences) {
  constexpr usize middlePress = 44;
  constexpr usize middleRelease = 45;
  constexpr usize tripleFire = 104;
  constexpr usize allMinimum = 121;
  constexpr std::array<u16, 17> tripleFireWords{
      0x2501, 0x2814, 0x2401, 0x2850, 0x408f, 0x2802, 0x2501, 0x2814, 0x2401,
      0x2850, 0x7f8f, 0x2802, 0x2501, 0x2814, 0x2401, 0x2850, 0x262f};
  constexpr std::array<u16, 8> allMinimumWords{0x2308, 0x280a, 0x2110, 0x2896, 0x2010, 0x280a, 0x2208, 0x262f};
  auto record = makeButtonProfile();
  const auto setWord = [&](const usize offset, const u16 value) {
    storeLittleEndianWord(record, offset * kFlashWordSize, value);
  };
  for (usize index = 0; index < tripleFireWords.size(); ++index) {
    setWord(tripleFire + index, tripleFireWords[index]);
  }
  for (usize index = 0; index < allMinimumWords.size(); ++index) {
    setWord(allMinimum + index, allMinimumWords[index]);
  }
  setWord(middleRelease, 0x262e);
  const auto describeMiddle = [&] {
    updateProfileChecksums(record);
    return decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(ButtonInput::middle)].action;
  };
  setWord(middlePress, 0xc000 | tripleFire);
  EXPECT_EQ(describeMiddle(), "Triple Fire");
  setWord(middlePress, 0xc000 | allMinimum);
  EXPECT_EQ(describeMiddle(), "Minimize all (Win+M)");

  const auto checkWrite = [&](const char* argument, const std::span<const u16> expected) {
    const std::array argv{"bloody", "button-set", "middle", "--office", argument};
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    const auto written = makeButtonAssignmentRecord(makeButtonProfile(), 0, command.input, command.action);
    const auto result = decodeButtonAssignments(written, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(result.words.release, 0x262e);
    ASSERT_EQ(result.words.press & 0xc000, 0xc000);
    const usize offset = result.words.press & 0x3fff;
    ASSERT_LE((offset + expected.size()) * kFlashWordSize, written.size());
    for (usize index = 0; index < expected.size(); ++index) {
      EXPECT_EQ(littleEndianWord(written, (offset + index) * kFlashWordSize), expected[index]);
    }
  };
  // OpenBlood prefixes WorkShop's Triple Fire with 260c and reads both forms.
  std::array<u16, tripleFireWords.size() + 1> unlockedTripleFireWords{0x260c};
  std::ranges::copy(tripleFireWords, unlockedTripleFireWords.begin() + 1);
  checkWrite("triple-fire", unlockedTripleFireWords);
  constexpr usize unlockedTripleFire = allMinimum + allMinimumWords.size();
  for (usize index = 0; index < unlockedTripleFireWords.size(); ++index) {
    setWord(unlockedTripleFire + index, unlockedTripleFireWords[index]);
  }
  setWord(middlePress, 0xc000 | unlockedTripleFire);
  EXPECT_EQ(describeMiddle(), "Triple Fire");
  setWord(middlePress, 0xc000 | allMinimum);
  checkWrite("all-minimum", allMinimumWords);

  setWord(allMinimum + 2, 0x2111);
  EXPECT_TRUE(describeMiddle().starts_with("Unknown"));
}

TEST(ButtonAssignments, DistinguishesTheTwoCapturedStopActions) {
  const auto media = [](const std::string_view name) {
    const auto& actions = bundledButtonCatalog().mediaActions();
    return ButtonAction{ButtonActionKind::media, static_cast<u8>(std::ranges::find(actions, name, &MediaAction::name) - actions.begin())};
  };
  const auto record = makeButtonProfile();
  const auto playback = makeButtonAssignmentRecord(record, 0, ButtonInput::topN, media("playback-stop"));
  const auto browser = makeButtonAssignmentRecord(playback, 0, ButtonInput::top1, media("browser-stop"));
  const auto assignments = decodeButtonAssignments(browser, true, 0);
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::topN)].words, (ButtonActionWords{0x34b7, 0x30b7}));
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::top1)].words, (ButtonActionWords{0x3626, 0x3226}));
}

TEST(ButtonAssignments, EncodesCapturedConsumerAndSystemControlActionsFromTheCli) {
  struct Sample {
    const char* argument;
    std::string_view label;
    ButtonActionWords words;
  };
  constexpr std::array samples{
      Sample{"browser-back", "Browser back", {0x3624, 0x3224}},
      Sample{"browser-forward", "Browser forward", {0x3625, 0x3225}},
      Sample{"browser-stop", "Stop loading", {0x3626, 0x3226}},
      Sample{"browser-refresh", "Refresh page", {0x3627, 0x3227}},
      Sample{"browser-search", "Browser search", {0x3621, 0x3221}},
      Sample{"browser-favorites", "Browser favorites", {0x362a, 0x322a}},
      Sample{"browser-home", "Browser home", {0x3623, 0x3223}},
      Sample{"email", "Email", {0x358a, 0x318a}},
      Sample{"media-player", "Media player", {0x3583, 0x3183}},
      Sample{"previous-track", "Previous track", {0x34b6, 0x30b6}},
      Sample{"next-track", "Next track", {0x34b5, 0x30b5}},
      Sample{"playback-stop", "Stop playback", {0x34b7, 0x30b7}},
      Sample{"play-pause", "Play / pause", {0x34cd, 0x30cd}},
      Sample{"mute", "Mute", {0x34e2, 0x30e2}},
      Sample{"volume-up", "Volume up", {0x34e9, 0x30e9}},
      Sample{"volume-down", "Volume down", {0x34ea, 0x30ea}},
      Sample{"calculator", "Calculator", {0x3592, 0x3192}},
      Sample{"my-computer", "My Computer", {0x3594, 0x3194}},
      Sample{"sleep", "System sleep", {0x3982, 0x3882}},
      Sample{"shutdown", "System power down", {0x3981, 0x3881}},
  };
  const auto original = makeButtonProfile();
  for (const auto& sample : samples) {
    SCOPED_TRACE(sample.argument);
    const std::array argv{"bloody", "button-set", "middle", "--media", sample.argument};
    const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(argv.size()), argv.data()));
    const auto record = makeButtonAssignmentRecord(original, 0, command.input, command.action);
    const auto binding = decodeButtonAssignments(record, true, 0).inputs[std::to_underlying(command.input)];
    EXPECT_EQ(binding.words, sample.words);
    // Windows names the computer This PC.
    const auto windows = buttonCatalogPlatform() == "windows" && sample.argument == std::string_view{"my-computer"};
    EXPECT_EQ(binding.action, windows ? "This PC" : sample.label);
  }
}

TEST(CommandLine, RequiresOneButtonAssignmentAction) {
  const std::array valid{"bloody", "button-set", "middle", "--key", "a"};
  const auto command = std::get<ButtonSetCommand>(parseCommandLine(static_cast<i32>(valid.size()), valid.data()));
  EXPECT_EQ(command.input, ButtonInput::middle);
  EXPECT_EQ(command.action.kind, ButtonActionKind::keyboard);
  EXPECT_EQ(command.action.value, 0x04);
  const std::array missing{"bloody", "button-set", "middle"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(missing.size()), missing.data())).code, 2);
  const std::array both{"bloody", "button-set", "middle", "--key", "a", "--none"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(both.size()), both.data())).code, 2);
}

}  // namespace
}  // namespace ob
