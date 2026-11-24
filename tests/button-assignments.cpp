#include "Error/DeviceError.hpp"
#include "cli/CommandLine.hpp"
#include "commons/LittleEndian.hpp"
#include "device/ButtonAssignments.hpp"
#include "device/CpiProfile.hpp"
#include "device/ProfileRecord.hpp"
#include <gtest/gtest.h>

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

TEST(ButtonAssignments, ReadsPhysicalAndWheelAssignmentsFromTheirDirectories) {
  const auto record = makeButtonProfile();
  const auto assignments = decodeButtonAssignments(record, true, 1);
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::middle)].action, "Mouse middle");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::top3)].action, "Profile switch");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::scrollUp)].action, "Scroll Up");
  EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::scrollDown)].action, "Scroll Down");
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
  EXPECT_EQ(decodeButtonAssignments(changed, true, 0).inputs[scrollUp].action, "Keyboard f9");
  EXPECT_EQ(decodeButtonAssignments(changed, true, 0).inputs[scrollDown].action, "Scroll Down");
  EXPECT_EQ(decodeButtonAssignments(changed, true, 1).inputs[scrollUp].action, "Scroll Up");
}

TEST(ButtonAssignments, RefusesReservedInputs) {
  const auto record = makeButtonProfile();
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::top3, {ButtonActionKind::keyboard, 0x04}), DeviceError);
  EXPECT_THROW(std::ignore = makeButtonAssignmentRecord(record, 0, ButtonInput::left, {ButtonActionKind::keyboard, 0x04}), DeviceError);
}

TEST(ButtonAssignments, ReadsTheActiveTableWithButtonStatusFlags) {
  HidReport report{std::byte{7}, std::byte{1}, std::byte{0x10}};
  report[7] = std::byte{2};
  EXPECT_FALSE(decodeLiveCpiStatus(report));
  const auto status = decodeLiveCpiStatus(report, kLiveButtonTableStatusFlagsMask);
  ASSERT_TRUE(status);
  EXPECT_EQ(status->buttonTableIndex, 2);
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
