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

}  // namespace
}  // namespace ob
