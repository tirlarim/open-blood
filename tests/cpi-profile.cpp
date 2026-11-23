#include "pch.h"
#include "Error/DeviceError.hpp"
#include "device/CpiProfile.hpp"
#include <gtest/gtest.h>

namespace ob {
namespace {

constexpr auto packRecord(const std::array<u16, kCpiRecordWords>& words) {
  std::array<std::byte, kCpiRecordSize> record{};
  for (usize index = 0; index < words.size(); ++index) {
    record[2 * index] = static_cast<std::byte>(words[index] & 0xffu);
    record[2 * index + 1] = static_cast<std::byte>(words[index] >> 8u);
  }
  return record;
}

constexpr auto factoryRecord = packRecord({0xa4a4, 0xa4a4, 0, 0, 1, 0, 0x0040, 0x0040, 0x0017, 0x0040, 0x0040, 0x004a});
constexpr auto customRecord = [] {
  std::array<u16, kCpiRecordWords> words{
      0xa4a4, 0xffff, 0x01f7, 0x12d7, 2, 1, 0x0040, 0x0040, 0x0016, 0x0040, 0x0040, 0x0048, 0x0040, 0x0041, 0x0016};
  words.back() = 0xffff;
  return packRecord(words);
}();

TEST(CpiProfile, ReadsEnabledCustomProfileAndSavedPresetIndex) {
  const auto profile = decodeSavedCpiProfile(factoryRecord, customRecord);
  EXPECT_EQ(profile.source, CpiProfileSource::custom);
  EXPECT_EQ(profile.factory.initialPresetIndex, 0u);
  ASSERT_EQ(profile.factory.presets.size(), 2u);
  EXPECT_EQ(profile.factory.presets[0].code, 0x0017);
  EXPECT_FALSE(profile.factory.presets[0].measuredCpi);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.custom->initialPresetIndex, 1u);
  ASSERT_EQ(profile.custom->presets.size(), 3u);
  EXPECT_EQ(profile.custom->presets[0].measuredCpi, 1000);
  EXPECT_EQ(profile.custom->presets[1].measuredCpi, 3200);
  EXPECT_EQ(profile.custom->presets[2].xWord, 0x0040);
  EXPECT_EQ(profile.custom->presets[2].yWord, 0x0041);
  EXPECT_FALSE(profile.custom->presets[2].measuredCpi);
}

TEST(CpiProfile, RetainsDisabledCustomProfileAndSelectsFactory) {
  auto disabled = customRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  const auto profile = decodeSavedCpiProfile(factoryRecord, disabled);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.source, CpiProfileSource::factory);
  EXPECT_EQ(profile.custom->initialPresetIndex, 1u);
}

TEST(CpiProfile, IgnoresInvalidCustomChecksumAndReportsUnknownSource) {
  auto corrupt = customRecord;
  corrupt[6] ^= std::byte{1};
  const auto profile = decodeSavedCpiProfile(factoryRecord, corrupt);
  EXPECT_FALSE(profile.custom);
  EXPECT_EQ(profile.source, CpiProfileSource::unknown);
}

TEST(CpiProfile, RejectsOutOfRangeFactoryPresetIndex) {
  auto invalid = factoryRecord;
  invalid[10] = std::byte{2};
  EXPECT_THROW(static_cast<void>(decodeSavedCpiProfile(invalid, customRecord)), DeviceError);
}

}  // namespace
}  // namespace ob
