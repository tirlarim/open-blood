#include "pch.h"
#include "Error/DeviceError.hpp"
#include "cli/CpiProfileOutput.hpp"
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
      0xa4a4, 0xffff, 0x03e5, 0x37f8, 5,      3,      0x0040, 0x0040, 0x0016, 0x0040, 0x0040, 0x001a,
      0x0040, 0x0040, 0x0023, 0x0040, 0x0040, 0x002c, 0x0040, 0x0040, 0x0048, 0x0040, 0x0041, 0x0016,
  };
  words.back() = 0xffff;
  return packRecord(words);
}();

TEST(CpiProfile, ReadsEnabledCustomProfileAndSavedPresetIndex) {
  const auto profile = decodeSavedCpiProfile(factoryRecord, customRecord);
  EXPECT_EQ(profile.source, CpiProfileSource::custom);
  EXPECT_EQ(profile.factory.initialPresetIndex, 0u);
  ASSERT_EQ(profile.factory.presets.size(), 2u);
  EXPECT_EQ(profile.factory.presets[0].code, 0x0017);
  EXPECT_FALSE(profile.factory.presets[0].cpi);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.custom->initialPresetIndex, 3u);
  ASSERT_EQ(profile.custom->presets.size(), 6u);
  EXPECT_EQ(profile.custom->presets[0].cpi, 1000);
  EXPECT_EQ(profile.custom->presets[1].cpi, 1200);
  EXPECT_EQ(profile.custom->presets[2].cpi, 1600);
  EXPECT_EQ(profile.custom->presets[3].cpi, 2000);
  EXPECT_EQ(profile.custom->presets[4].cpi, 3200);
  EXPECT_EQ(profile.custom->presets[5].xWord, 0x0040);
  EXPECT_EQ(profile.custom->presets[5].yWord, 0x0041);
  EXPECT_FALSE(profile.custom->presets[5].cpi);
}

TEST(CpiProfile, RetainsDisabledCustomProfileAndSelectsFactory) {
  auto disabled = customRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  const auto profile = decodeSavedCpiProfile(factoryRecord, disabled);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.source, CpiProfileSource::factory);
  EXPECT_EQ(profile.custom->initialPresetIndex, 3u);
}

TEST(CpiProfileOutput, ShowsStartupSelectionAndKeepsWordsInRawView) {
  const auto profile = decodeSavedCpiProfile(factoryRecord, customRecord);
  const auto readable = formatCpiProfileStatus({.saved = profile, .activePresetIndex = std::nullopt});
  EXPECT_TRUE(readable.starts_with("Factory CPI profile: 2 presets, saved startup preset 1\n"));
  EXPECT_TRUE(readable.contains("4: 2000 x 2000 CPI (saved startup)"));
  EXPECT_TRUE(readable.contains("6: CPI unknown"));
  EXPECT_TRUE(readable.ends_with("Active preset: unavailable\n"));
  EXPECT_FALSE(readable.contains("Saved CPI profile:"));
  EXPECT_FALSE(readable.contains("CPI values unavailable"));
  EXPECT_FALSE(readable.contains("raw"));

  const auto raw = formatRawCpiProfile(profile);
  EXPECT_TRUE(raw.starts_with("Saved profile source: custom\n"));
  EXPECT_TRUE(raw.contains("4: raw 0040 0040 002c (2000 x 2000 CPI)"));
  EXPECT_TRUE(raw.contains("6: raw 0040 0041 0016\n"));
}

TEST(CpiProfile, DecodesActivePresetFromIdleInputReport) {
  std::array<std::byte, 64> report{std::byte{7}, std::byte{1}};
  report[12] = std::byte{4};
  EXPECT_EQ(decodeActiveCpiPreset(report), 4);
  report[12] = std::byte{};
  EXPECT_EQ(decodeActiveCpiPreset(report), 0);
}

TEST(CpiProfile, IgnoresUnrelatedAndTransientInputReports) {
  std::array<std::byte, 64> report{std::byte{7}, std::byte{1}};
  EXPECT_FALSE(decodeActiveCpiPreset(std::span{report}.first<63>()));
  report[1] = std::byte{6};
  EXPECT_FALSE(decodeActiveCpiPreset(report));
  report[1] = std::byte{1};
  report[4] = std::byte{2};
  report[12] = std::byte{0x0b};
  EXPECT_FALSE(decodeActiveCpiPreset(report));
  report[4] = std::byte{};
  EXPECT_FALSE(decodeActiveCpiPreset(report));
}

TEST(CpiProfileOutput, LabelsActiveAndSavedStartupRows) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, customRecord);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 4});
  EXPECT_TRUE(output.contains("4: 2000 x 2000 CPI (saved startup)\n"));
  EXPECT_TRUE(output.contains("5: 3200 x 3200 CPI (active)\n"));
  EXPECT_FALSE(output.contains("Active preset:"));

  const auto samePreset = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 3});
  EXPECT_TRUE(samePreset.contains("4: 2000 x 2000 CPI (active, saved startup)\n"));
  EXPECT_FALSE(samePreset.contains("5: 3200 x 3200 CPI (active)"));
}

TEST(CpiProfileOutput, LabelsActiveFactoryRowWithUnknownCpi) {
  auto disabled = customRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  const auto saved = decodeSavedCpiProfile(factoryRecord, disabled);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 0});
  EXPECT_TRUE(output.starts_with("Factory CPI profile\n  1: CPI unknown (active, saved startup)\n"));
  EXPECT_TRUE(output.contains("Custom CPI profile (disabled)\n  1: 1000 x 1000 CPI\n"));
}

TEST(CpiProfileOutput, ShowsActiveIndexOutsideSavedTable) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, customRecord);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 7});
  EXPECT_TRUE(output.ends_with("Active preset: 8 (outside the displayed profile)\n"));
  EXPECT_FALSE(output.contains(" (active"));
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
