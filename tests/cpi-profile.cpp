#include <gtest/gtest.h>

import std;
import foundation;
import ob;
import ob.cli;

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

constexpr auto factoryRecord = packRecord({
    0xa4a4, 0xa4a4, 0,      0,      4,      0,      0x0040, 0x0040, 0x0017, 0x0040, 0x0040,
    0x001b, 0x0040, 0x0040, 0x0024, 0x0040, 0x0040, 0x002e, 0x0040, 0x0040, 0x004a,
});
constexpr auto customRecord = [] {
  std::array<u16, kCpiRecordWords> words{
      0xa4a4, 0xffff, 0x03e5, 0x37f8, 5,      3,      0x0040, 0x0040, 0x0016, 0x0040, 0x0040, 0x001a,
      0x0040, 0x0040, 0x0023, 0x0040, 0x0040, 0x002c, 0x0040, 0x0040, 0x0048, 0x0040, 0x0041, 0x0016,
  };
  words.back() = 0xffff;
  return packRecord(words);
}();

constexpr auto fourEnabledRecord = packRecord({
    0xa4a4, 0xffff, 0x92ae, 0x98be, 3,      0,      0x0040, 0x0040, 0x0016, 0x0040, 0x0040, 0x001a, 0x0040, 0x0040,
    0x0023, 0x0040, 0x0040, 0x002c, 0x0040, 0x0040, 0x0048, 0,      0,      0,      0,      0,      0,      0,
    0,      0,      0x0011, 0x004c, 0,      0,      0,      0,      0x0007, 0x0040, 0x0140, 0x0240, 0x0440, 0x0540,
    0x0640, 0x0740, 0x0840, 0x0940, 0x0a40, 0x0c40, 0x0d40, 0x0e40, 0x0f40, 0x1040, 0x1140,
});

// The factory record of the A70 Full Key Programming image at word 0x1966.
constexpr auto a70FactoryRecord = packRecord({
    0xa4a4, 0xa4a4, 0x0000, 0x0000, 0x0004, 0x0000, 0x0040, 0x0040, 0x0017, 0x0040, 0x0040, 0x001b, 0x0040, 0x0040,
    0x0024, 0x0040, 0x0040, 0x002e, 0x0040, 0x0040, 0x004a, 0x0067, 0x0067, 0x0091, 0x007b, 0x007b, 0x0091, 0x0040,
    0x0040, 0x0091, 0x0001, 0xff00, 0xffff, 0xffff, 0xffff, 0x0000, 0x0007, 0x0410, 0x0420, 0x0430, 0x0440, 0x0635,
    0x0640, 0x0938, 0x0940, 0x0b3a, 0x0b40, 0x0d3b, 0x0d40, 0x0f3b, 0x0f40, 0x123c, 0x1240, 0x0000,
});

// The record WorkShop wrote on 2026-11-27 when it found the A70 on its factory record. It kept its
// remembered 2000 Hz rate and calibration code 0x4d.
constexpr auto workShopCreatedRecord = packRecord({
    0xa4a4, 0xffff, 0x92b0, 0x98e1, 0x0004, 0x0000, 0x0040, 0x0040, 0x0016, 0x0040, 0x0040, 0x001a, 0x0040, 0x0040,
    0x0023, 0x0040, 0x0040, 0x002c, 0x0040, 0x0040, 0x0048, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0011, 0x004d, 0x0000, 0x0000, 0x0000, 0x0000, 0x0007, 0x0040, 0x0140, 0x0240, 0x0440, 0x0540,
    0x0640, 0x0740, 0x0840, 0x0940, 0x0a40, 0x0c40, 0x0d40, 0x0e40, 0x0f40, 0x1040, 0x1140,
});

TEST(CpiProfile, CreatesTheCustomRecordFromTheFactoryRecordAsWorkShopDoes) {
  auto factory = a70FactoryRecord;
  storeLittleEndianWord(factory, kCpiReportRateWord * kFlashWordSize, 0x0011);
  storeLittleEndianWord(factory, kCpiSensorCalibrationWord * kFlashWordSize, 0xff4d);
  EXPECT_EQ(makeCustomCpiRecordFromFactory(factory, kBc3332aCpiSensor), workShopCreatedRecord);

  const auto created = makeCustomCpiRecordFromFactory(a70FactoryRecord, kBc3332aCpiSensor);
  const auto saved = decodeSavedCpiProfile(a70FactoryRecord, created, kBc3332aCpiSensor);
  EXPECT_EQ(saved.source, CpiProfileSource::custom);
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->reportRateCode, 0x0001);
  EXPECT_EQ(saved.custom->sensorCalibrationCode, 0x00);
  EXPECT_EQ(saved.custom->initialPresetIndex, saved.factory.initialPresetIndex);
  EXPECT_EQ(saved.custom->enabledPresetCount, 5u);
  ASSERT_EQ(saved.custom->presets.size(), saved.factory.presets.size());
  for (usize index = 0; index < saved.factory.presets.size(); ++index) {
    EXPECT_EQ(saved.custom->presets[index].cpi, saved.factory.presets[index].cpi);
  }
}

TEST(CpiProfile, EditsStartFromTheFactoryRecordWithoutAnEnabledCustomRecord) {
  const CpiRecord empty{};
  EXPECT_EQ(editableCustomCpiRecord(a70FactoryRecord, empty, kBc3332aCpiSensor), makeCustomCpiRecordFromFactory(a70FactoryRecord, kBc3332aCpiSensor));
  EXPECT_EQ(editableCustomCpiRecord(a70FactoryRecord, workShopCreatedRecord, kBc3332aCpiSensor), workShopCreatedRecord);

  // A disabled record is not what the mouse shows, so edits start from the factory record.
  const auto disabled = makeCustomCpiStateRecord(workShopCreatedRecord, false);
  EXPECT_EQ(editableCustomCpiRecord(a70FactoryRecord, disabled, kBc3332aCpiSensor), makeCustomCpiRecordFromFactory(a70FactoryRecord, kBc3332aCpiSensor));

  // Choosing the custom source keeps a saved record and creates one only when there is none.
  EXPECT_EQ(makeCustomCpiSourceRecord(a70FactoryRecord, disabled, true, kBc3332aCpiSensor), workShopCreatedRecord);
  EXPECT_EQ(makeCustomCpiSourceRecord(a70FactoryRecord, empty, true, kBc3332aCpiSensor), makeCustomCpiRecordFromFactory(a70FactoryRecord, kBc3332aCpiSensor));
  EXPECT_THROW(static_cast<void>(makeCustomCpiSourceRecord(a70FactoryRecord, empty, false, kBc3332aCpiSensor)), DeviceError);
}

TEST(CpiProfile, ReadsEnabledCustomProfileAndSavedPresetIndex) {
  const auto profile = decodeSavedCpiProfile(factoryRecord, customRecord, kBc3332aCpiSensor);
  EXPECT_EQ(profile.source, CpiProfileSource::custom);
  EXPECT_EQ(profile.factory.initialPresetIndex, 0u);
  ASSERT_EQ(profile.factory.presets.size(), 5u);
  EXPECT_EQ(profile.factory.presets[0].code, 0x0017);
  EXPECT_EQ(profile.factory.presets[0].cpi, (CpiAxes{1000, 1000}));
  EXPECT_EQ(profile.factory.presets[1].cpi, (CpiAxes{1200, 1200}));
  EXPECT_EQ(profile.factory.presets[2].cpi, (CpiAxes{1600, 1600}));
  EXPECT_EQ(profile.factory.presets[3].cpi, (CpiAxes{2000, 2000}));
  EXPECT_EQ(profile.factory.presets[4].cpi, (CpiAxes{3200, 3200}));
  EXPECT_FALSE(profile.factory.enabledPresetCount);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.custom->initialPresetIndex, 3u);
  EXPECT_EQ(profile.custom->enabledPresetCount, 6u);
  ASSERT_EQ(profile.custom->presets.size(), 6u);
  EXPECT_EQ(profile.custom->presets[0].cpi, (CpiAxes{1000, 1000}));
  EXPECT_EQ(profile.custom->presets[1].cpi, (CpiAxes{1200, 1200}));
  EXPECT_EQ(profile.custom->presets[2].cpi, (CpiAxes{1600, 1600}));
  EXPECT_EQ(profile.custom->presets[3].cpi, (CpiAxes{2000, 2000}));
  EXPECT_EQ(profile.custom->presets[4].cpi, (CpiAxes{3200, 3200}));
  EXPECT_EQ(profile.custom->presets[5].xWord, 0x0040);
  EXPECT_EQ(profile.custom->presets[5].yWord, 0x0041);
  EXPECT_FALSE(profile.custom->presets[5].cpi);
}

TEST(CpiProfile, ShowsTheSavedValueOfADisabledTrailingPreset) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, fourEnabledRecord, kBc3332aCpiSensor);
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->enabledPresetCount, 4u);
  ASSERT_EQ(saved.custom->presets.size(), 5u);
  EXPECT_EQ(saved.custom->presets[4].cpi, (CpiAxes{3200, 3200}));

  const auto readable = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 0});
  EXPECT_TRUE(readable.contains("1: 1000 x 1000 CPI (enabled, active, saved startup)\n"));
  EXPECT_TRUE(readable.contains("4: 2000 x 2000 CPI (enabled)\n"));
  EXPECT_TRUE(readable.contains("5: 3200 x 3200 CPI (disabled)\n"));
  EXPECT_TRUE(formatRawCpiProfile(saved).contains("5: raw 0040 0040 0048 (3200 x 3200 CPI) (disabled)\n"));
}

TEST(CpiProfile, EncodesLiveSelectionAndRejectsDisabledPresets) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, fourEnabledRecord, kBc3332aCpiSensor);
  const HidReport expected{
      std::byte{7},
      std::byte{0x0d},
      {},
      {},
      {},
      {},
      {},
      {},
      std::byte{3},
      std::byte{3},
      std::byte{0x40},
      std::byte{0x40},
      std::byte{0x2c},
      std::byte{0x11},
  };
  EXPECT_EQ(makeCpiSelectionReport(saved, 3), expected);
  EXPECT_THROW(static_cast<void>(makeCpiSelectionReport(saved, 4)), DeviceError);
}

TEST(CpiProfile, UpdatesOnlyStartupIndexAndChecksums) {
  auto expected = fourEnabledRecord;
  expected[4] = std::byte{0xb1};
  expected[6] = std::byte{0xcd};
  expected[10] = std::byte{3};
  const auto updated = makeStartupCpiRecord(fourEnabledRecord, 3);
  EXPECT_EQ(updated, expected);
  EXPECT_EQ(makeStartupCpiRecord(fourEnabledRecord, 0), fourEnabledRecord);
  const auto saved = decodeSavedCpiProfile(factoryRecord, updated, kBc3332aCpiSensor);
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->initialPresetIndex, 3u);
}

TEST(CpiProfile, RejectsSavingAnUnavailableStartupPreset) {
  EXPECT_THROW(static_cast<void>(makeStartupCpiRecord(fourEnabledRecord, 4)), DeviceError);
  auto disabled = fourEnabledRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  EXPECT_THROW(static_cast<void>(makeStartupCpiRecord(disabled, 3)), DeviceError);
  auto corrupt = fourEnabledRecord;
  corrupt[4] ^= std::byte{1};
  EXPECT_THROW(static_cast<void>(makeStartupCpiRecord(corrupt, 3)), DeviceError);
}

TEST(CpiProfile, ChangesOnlyTheEditedLinkedPresetAndChecksums) {
  auto expected = fourEnabledRecord;
  expected[4] = std::byte{0xb1};
  expected[6] = std::byte{0xdf};
  expected[22] = std::byte{0x1d};
  EXPECT_EQ(makeEditedCpiRecord(fourEnabledRecord, 1, {1300, 1300}, kBc3332aCpiSensor), expected);
  EXPECT_EQ(makeEditedCpiRecord(fourEnabledRecord, 1, {1200, 1200}, kBc3332aCpiSensor), fourEnabledRecord);
  EXPECT_THROW(static_cast<void>(makeEditedCpiRecord(fourEnabledRecord, 1, {1350, 1350}, kBc3332aCpiSensor)), DeviceError);
}

TEST(CpiProfile, EncodesSeparateAxesWithEitherAxisAboveTheBaseLimit) {
  for (const auto cpi : {CpiAxes{3200, 4700}, CpiAxes{12000, 7400}, CpiAxes{7400, 12000}}) {
    const auto edited = makeEditedCpiRecord(fourEnabledRecord, 2, cpi, kBc3332aCpiSensor);
    const auto saved = decodeSavedCpiProfile(factoryRecord, edited, kBc3332aCpiSensor);
    ASSERT_TRUE(saved.custom);
    EXPECT_EQ(saved.custom->presets[2].cpi, cpi);
    EXPECT_EQ(saved.custom->enabledPresetCount, 4u);
    EXPECT_EQ(saved.custom->initialPresetIndex, 0u);
  }
}

TEST(CpiProfile, EnablesAndDisablesTheTrailingPresetWithoutChangingItsCpi) {
  auto expected = fourEnabledRecord;
  expected[4] = std::byte{0xaf};
  expected[6] = std::byte{0xc2};
  expected[8] = std::byte{4};
  const auto enabled = makeCpiPresetAvailabilityRecord(fourEnabledRecord, 4, true);
  EXPECT_EQ(enabled, expected);
  EXPECT_EQ(makeCpiPresetAvailabilityRecord(enabled, 4, true), enabled);
  EXPECT_EQ(makeCpiPresetAvailabilityRecord(enabled, 4, false), fourEnabledRecord);
  EXPECT_EQ(makeCpiPresetAvailabilityRecord(fourEnabledRecord, 4, false), fourEnabledRecord);
}

TEST(CpiProfile, RejectsDisablingAnInteriorOrStartupPreset) {
  EXPECT_THROW(static_cast<void>(makeCpiPresetAvailabilityRecord(fourEnabledRecord, 1, false)), DeviceError);
  const auto startup = makeStartupCpiRecord(fourEnabledRecord, 3);
  EXPECT_THROW(static_cast<void>(makeCpiPresetAvailabilityRecord(startup, 3, false)), DeviceError);
}

TEST(CpiProfile, SwitchesTheProfileSourceByChangingOnlyTheMarker) {
  auto expected = fourEnabledRecord;
  expected[0] = std::byte{};
  expected[1] = std::byte{};
  const auto disabled = makeCustomCpiStateRecord(fourEnabledRecord, false);
  EXPECT_EQ(disabled, expected);
  EXPECT_EQ(decodeSavedCpiProfile(factoryRecord, disabled, kBc3332aCpiSensor).source, CpiProfileSource::factory);
  EXPECT_EQ(makeCustomCpiStateRecord(disabled, true), fourEnabledRecord);
  EXPECT_EQ(makeCustomCpiStateRecord(fourEnabledRecord, true), fourEnabledRecord);
}

TEST(CpiProfile, BuildsEightWriteChunksWithDeferredValidityMarker) {
  auto expectedPayload = makeStartupCpiRecord(fourEnabledRecord, 3);
  const auto reports = makeProfileWriteReports(0x2400, expectedPayload, 1);
  ASSERT_EQ(reports.size(), 9u);
  const auto chunks = std::span{reports}.first<8>();
  expectedPayload[0] = std::byte{0xff};
  expectedPayload[1] = std::byte{0xff};
  for (usize index = 0; index < chunks.size(); ++index) {
    const std::array header{
        std::byte{7},
        std::byte{0x2f},
        std::byte{0x79},
        std::byte{0x24},
        static_cast<std::byte>(index * 16),
        std::byte{0x80},
        std::byte{},
        std::byte{},
    };
    EXPECT_TRUE(std::ranges::equal(std::span{chunks[index]}.first<8>(), header));
    EXPECT_TRUE(std::ranges::equal(std::span{chunks[index]}.subspan<8, 32>(), std::span{expectedPayload}.subspan(index * 32, 32)));
    EXPECT_TRUE(std::ranges::all_of(std::span{chunks[index]}.subspan<40>(), [](const auto value) { return value == std::byte{}; }));
  }
  const HidReport finish{
      std::byte{7}, std::byte{0x2f}, std::byte{1}, std::byte{0x24},
      std::byte{}, std::byte{}, std::byte{}, std::byte{}, std::byte{0xa4}, std::byte{0xa4}};
  EXPECT_EQ(reports.back(), finish);
}

TEST(CpiProfile, EncodesExactWorkShopStartupSelection) {
  auto record = fourEnabledRecord;
  record[4] = std::byte{0xaf};
  record[6] = std::byte{0xc2};
  record[8] = std::byte{4};
  const auto saved = decodeSavedCpiProfile(factoryRecord, record, kBc3332aCpiSensor);
  const HidReport expected{
      std::byte{7},
      std::byte{0x0d},
      {},
      {},
      {},
      {},
      {},
      {},
      std::byte{4},
      std::byte{4},
      std::byte{0x40},
      std::byte{0x40},
      std::byte{0x48},
      std::byte{0x11},
  };
  EXPECT_EQ(makeCpiSelectionReport(saved, 4), expected);
}

TEST(CpiProfile, EncodesSelectionFromTheFactoryTableWhenCustomIsDisabled) {
  auto factory = factoryRecord;
  factory[kCpiReportRateWord * kFlashWordSize] = std::byte{1};
  auto custom = fourEnabledRecord;
  custom[0] = std::byte{};
  custom[1] = std::byte{};
  const auto saved = decodeSavedCpiProfile(factory, custom, kBc3332aCpiSensor);
  const HidReport expected{
      std::byte{7},
      std::byte{0x0d},
      {},
      {},
      {},
      {},
      {},
      {},
      std::byte{4},
      std::byte{4},
      std::byte{0x40},
      std::byte{0x40},
      std::byte{0x4a},
      std::byte{1},
  };
  EXPECT_EQ(makeCpiSelectionReport(saved, 4), expected);
}

TEST(CpiProfile, DecodesSeparateAxesInTheCapturedCustomRecord) {
  auto record = fourEnabledRecord;
  const auto capturedPrefix = packRecord({
      0xa4a4,
      0xffff,
      0x92aa,
      0x98ea,
      3,
      0,
      0x0040,
      0x0020,
      0x002e,
      0x0030,
      0x0040,
      0x002e,
  });
  std::ranges::copy(std::span{capturedPrefix}.first<12 * kFlashWordSize>(), record.begin());

  const auto saved = decodeSavedCpiProfile(factoryRecord, record, kBc3332aCpiSensor);
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->presets[0].cpi, (CpiAxes{2000, 1000}));
  EXPECT_EQ(saved.custom->presets[1].cpi, (CpiAxes{1500, 2000}));
  EXPECT_EQ(saved.custom->presets[2].cpi, (CpiAxes{1600, 1600}));
  EXPECT_EQ(saved.custom->enabledPresetCount, 4u);

  const auto readable = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 0});
  EXPECT_TRUE(readable.contains("1: 2000 x 1000 CPI (enabled, active, saved startup)\n"));
  EXPECT_TRUE(readable.contains("2: 1500 x 2000 CPI (enabled)\n"));
  EXPECT_TRUE(formatRawCpiProfile(saved).contains("2: raw 0030 0040 002e (1500 x 2000 CPI) (enabled)\n"));
}

TEST(CpiProfile, DecodesCapturedScaledAxesAcrossTheUiRange) {
  auto record = fourEnabledRecord;
  const auto prefix = packRecord({
      0xa4a4,
      0xffff,
      0x9357,
      0xa4cb,
      3,
      0,
      0x0040,
      0x0040,
      0x0016,
      0x0005,
      0x0040,
      0x001b,
      0x002c,
      0x0040,
      0x006d,
      0x007c,
      0x004c,
      0x0091,
  });
  std::ranges::copy(std::span{prefix}.first<18 * kFlashWordSize>(), record.begin());

  const auto saved = decodeSavedCpiProfile(factoryRecord, record, kBc3332aCpiSensor);
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->presets[1].cpi, (CpiAxes{100, 1200}));
  EXPECT_EQ(saved.custom->presets[2].cpi, (CpiAxes{3200, 4700}));
  EXPECT_EQ(saved.custom->presets[3].cpi, (CpiAxes{12000, 7400}));
  const auto readable = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 3});
  EXPECT_TRUE(readable.contains("4: 12000 x 7400 CPI (enabled, active)\n"));
}

TEST(CpiProfile, RetainsDisabledCustomProfileAndSelectsFactory) {
  auto disabled = customRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  const auto profile = decodeSavedCpiProfile(factoryRecord, disabled, kBc3332aCpiSensor);
  ASSERT_TRUE(profile.custom);
  EXPECT_EQ(profile.source, CpiProfileSource::factory);
  EXPECT_EQ(profile.custom->initialPresetIndex, 3u);
}

TEST(CpiProfileOutput, ShowsStartupSelectionAndKeepsWordsInRawView) {
  const auto profile = decodeSavedCpiProfile(factoryRecord, customRecord, kBc3332aCpiSensor);
  const auto readable = formatCpiProfileStatus({.saved = profile, .activePresetIndex = std::nullopt});
  EXPECT_TRUE(readable.starts_with("Factory CPI profile\n  1: 1000 x 1000 CPI (saved startup)\n"));
  EXPECT_TRUE(readable.contains("4: 2000 x 2000 CPI (enabled, saved startup)"));
  EXPECT_TRUE(readable.contains("6: CPI unknown"));
  EXPECT_TRUE(readable.ends_with("Active preset: unavailable\n"));
  EXPECT_FALSE(readable.contains("Saved CPI profile:"));
  EXPECT_FALSE(readable.contains("CPI values unavailable"));
  EXPECT_FALSE(readable.contains("raw"));

  const auto raw = formatRawCpiProfile(profile);
  EXPECT_TRUE(raw.starts_with("Saved profile source: custom\n"));
  EXPECT_TRUE(raw.contains("4: raw 0040 0040 002c (2000 x 2000 CPI)"));
  EXPECT_TRUE(raw.contains("6: raw 0040 0041 0016 (enabled)\n"));
}

TEST(CpiProfile, DecodesActivePresetAndRateCodeFromIdleInputReport) {
  std::array<std::byte, 64> report{std::byte{7}, std::byte{1}};
  report[11] = std::byte{0x11};
  report[12] = std::byte{4};
  const auto status = decodeLiveCpiStatus(report);
  ASSERT_TRUE(status);
  EXPECT_EQ(status->presetIndex, 4);
  EXPECT_EQ(status->reportRateCode, 0x11);
  EXPECT_FALSE(status->cpiOverride);
  report[12] = std::byte{};
  report[6] = std::byte{0x80};
  const auto firstPreset = decodeLiveCpiStatus(report);
  ASSERT_TRUE(firstPreset);
  EXPECT_EQ(firstPreset->presetIndex, 0);
  EXPECT_TRUE(firstPreset->cpiOverride);
}

TEST(ReportingRate, DecodesTheFiveWorkShopCodes) {
  EXPECT_EQ(decodeReportingRate(0x08), 125);
  EXPECT_EQ(decodeReportingRate(0x04), 250);
  EXPECT_EQ(decodeReportingRate(0x02), 500);
  EXPECT_EQ(decodeReportingRate(0x01), 1000);
  EXPECT_EQ(decodeReportingRate(0x11), 2000);
  EXPECT_FALSE(decodeReportingRate(0x0101));
  EXPECT_THROW(std::ignore = encodeReportingRate(750), DeviceError);
}

TEST(ReportingRate, ChangesOnlyTheRateWordAndChecksums) {
  auto expected = fourEnabledRecord;
  const auto change = littleEndianWord(expected, 2 * kCpiReportRateWord) - 2;
  storeLittleEndianWord(expected, 4, static_cast<u16>(littleEndianWord(expected, 4) - change));
  storeLittleEndianWord(expected, 6, static_cast<u16>(littleEndianWord(expected, 6) - change * 30));
  storeLittleEndianWord(expected, 60, 0x02);
  const auto updated = makeReportingRateRecord(fourEnabledRecord, 500);
  EXPECT_EQ(updated, expected);
  const auto saved = decodeSavedCpiProfile(factoryRecord, updated, kBc3332aCpiSensor);
  const auto report = makeCpiSelectionReport(saved, 3);
  EXPECT_EQ(report[9], std::byte{3});
  EXPECT_EQ(report[13], std::byte{2});
}

TEST(SensorCalibration, DecodesPresetAndManualLevels) {
  // Default (Preset) mode keeps the manual level bits.
  EXPECT_EQ(decodeSensorCalibration(0x8c), (SensorCalibration{.level = 4, .manual = false}));
  EXPECT_EQ(decodeSensorCalibration(0x00), (SensorCalibration{.level = 16, .manual = false}));
  EXPECT_EQ(decodeSensorCalibration(0x4c), (SensorCalibration{.level = 4, .manual = true}));
  EXPECT_EQ(decodeSensorCalibration(0xcf), (SensorCalibration{.level = 1, .manual = true}));
  EXPECT_EQ(encodeManualSensorCalibration(16), 0x40);
}

TEST(SensorCalibration, DefaultModeKeepsTheManualLevelBits) {
  EXPECT_EQ(encodeSensorCalibration({.level = 16, .manual = false}, 0x4c), 0x0c);
  EXPECT_EQ(encodeSensorCalibration({.level = 1, .manual = false}, 0x00), 0x00);
  EXPECT_EQ(encodeSensorCalibration({.level = 3, .manual = true}, 0x0c), 0x4d);
  EXPECT_EQ(decodeSensorCalibration(0x0c), (SensorCalibration{.level = 4, .manual = false}));
}

TEST(SensorCalibration, BuildsTheCapturedWriteRequest) {
  const HidReport report{
      std::byte{7}, std::byte{0x13}, {}, {}, std::byte{0x80}, {}, {}, {}, std::byte{0xcf},
  };
  EXPECT_EQ(makeSensorCalibrationWriteReport(encodeManualSensorCalibration(1)), report);
}

TEST(SensorCalibration, BuildsMeasurementStartAndStopReports) {
  HidReport expected{std::byte{7}, std::byte{0x12}};
  EXPECT_EQ(makeSensorCalibrationMeasurementReport(false), expected);
  expected[8] = std::byte{0x80};
  EXPECT_EQ(makeSensorCalibrationMeasurementReport(true), expected);
}

TEST(SensorCalibration, DecodesMeasurementsWithinTheManualRange) {
  EXPECT_EQ(decodeSensorCalibrationMeasurement(0x8d), 3);
  EXPECT_EQ(decodeSensorCalibrationMeasurement(0x80), 16);
  EXPECT_EQ(decodeSensorCalibrationMeasurement(0x8f), 1);
}

TEST(SensorCalibration, RejectsMissingAndOutOfRangeMeasurements) {
  EXPECT_THROW(std::ignore = decodeSensorCalibrationMeasurement(0x1f), DeviceError);
  EXPECT_THROW(std::ignore = decodeSensorCalibrationMeasurement(0x0d), DeviceError);
  EXPECT_THROW(std::ignore = decodeSensorCalibrationMeasurement(0x90), DeviceError);
  EXPECT_THROW(std::ignore = decodeSensorCalibrationMeasurement(0x9f), DeviceError);
}

TEST(SensorCalibration, UpdatesOnlyTheCalibrationByteAndChecksums) {
  auto expected = fourEnabledRecord;
  const auto offset = 2 * kCpiSensorCalibrationWord;
  const auto change = 0x4f - std::to_integer<i32>(expected[offset]);
  storeLittleEndianWord(expected, 4, static_cast<u16>(littleEndianWord(expected, 4) + change));
  storeLittleEndianWord(expected, 6, static_cast<u16>(littleEndianWord(expected, 6) + 31 * change));
  expected[offset] = std::byte{0x4f};
  EXPECT_EQ(makeSensorCalibrationRecord(fourEnabledRecord, {.level = 1, .manual = true}), expected);
}

TEST(SensorCalibration, SavesDefaultModeWithChecksums) {
  const auto manual = makeSensorCalibrationRecord(fourEnabledRecord, {.level = 4, .manual = true});
  auto expected = manual;
  const auto offset = 2 * kCpiSensorCalibrationWord;
  ASSERT_EQ(expected[offset], std::byte{0x4c});
  const auto change = 0x0c - 0x4c;
  storeLittleEndianWord(expected, 4, static_cast<u16>(littleEndianWord(expected, 4) + change));
  storeLittleEndianWord(expected, 6, static_cast<u16>(littleEndianWord(expected, 6) + 31 * change));
  expected[offset] = std::byte{0x0c};
  EXPECT_EQ(makeSensorCalibrationRecord(manual, {.level = 16, .manual = false}), expected);
}

TEST(CpiProfile, IgnoresUnrelatedAndTransientInputReports) {
  std::array<std::byte, 64> report{std::byte{7}, std::byte{1}};
  // The 12K-word chips send 16 bytes.
  EXPECT_TRUE(decodeLiveCpiStatus(std::span{report}.first<16>()));
  EXPECT_FALSE(decodeLiveCpiStatus(std::span{report}.first<12>()));
  report[1] = std::byte{6};
  EXPECT_FALSE(decodeLiveCpiStatus(report));
  report[1] = std::byte{1};
  report[4] = std::byte{2};
  report[12] = std::byte{0x0b};
  EXPECT_FALSE(decodeLiveCpiStatus(report));
  report[4] = std::byte{};
  EXPECT_FALSE(decodeLiveCpiStatus(report));
}

TEST(CpiProfileOutput, LabelsActiveAndSavedStartupRows) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, customRecord, kBc3332aCpiSensor);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 4});
  EXPECT_TRUE(output.contains("4: 2000 x 2000 CPI (enabled, saved startup)\n"));
  EXPECT_TRUE(output.contains("5: 3200 x 3200 CPI (enabled, active)\n"));
  EXPECT_FALSE(output.contains("Active preset:"));

  const auto samePreset = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 3});
  EXPECT_TRUE(samePreset.contains("4: 2000 x 2000 CPI (enabled, active, saved startup)\n"));
  EXPECT_TRUE(samePreset.contains("5: 3200 x 3200 CPI (enabled)\n"));
}

TEST(CpiProfileOutput, LabelsActiveFactoryRow) {
  auto disabled = customRecord;
  disabled[0] = std::byte{};
  disabled[1] = std::byte{};
  const auto saved = decodeSavedCpiProfile(factoryRecord, disabled, kBc3332aCpiSensor);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 0});
  EXPECT_TRUE(output.starts_with("Factory CPI profile\n  1: 1000 x 1000 CPI (active, saved startup)\n"));
  EXPECT_TRUE(output.contains("Custom CPI profile (disabled)\n  1: 1000 x 1000 CPI (enabled)\n"));
}

TEST(CpiProfileOutput, ShowsTheTemporaryOverrideWithoutMarkingTheSelectedPresetActive) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, customRecord, kBc3332aCpiSensor);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 4, .cpiOverride = true});
  EXPECT_TRUE(output.contains("5: 3200 x 3200 CPI (enabled)\n"));
  EXPECT_TRUE(output.ends_with("Temporary CPI override active (selected preset 5)\n"));
}

TEST(CpiProfileOutput, ShowsActiveIndexOutsideSavedTable) {
  const auto saved = decodeSavedCpiProfile(factoryRecord, customRecord, kBc3332aCpiSensor);
  const auto output = formatCpiProfileStatus({.saved = saved, .activePresetIndex = 7});
  EXPECT_TRUE(output.ends_with("Active preset: 8 (outside the displayed profile)\n"));
  EXPECT_FALSE(output.contains(" (active"));
}

TEST(CpiProfile, IgnoresInvalidCustomChecksumAndReportsUnknownSource) {
  auto corrupt = customRecord;
  corrupt[6] ^= std::byte{1};
  const auto profile = decodeSavedCpiProfile(factoryRecord, corrupt, kBc3332aCpiSensor);
  EXPECT_FALSE(profile.custom);
  EXPECT_EQ(profile.source, CpiProfileSource::unknown);
}

TEST(CpiProfile, RejectsOutOfRangeFactoryPresetIndex) {
  auto invalid = factoryRecord;
  invalid[10] = std::byte{5};
  EXPECT_THROW(static_cast<void>(decodeSavedCpiProfile(invalid, customRecord, kBc3332aCpiSensor)), DeviceError);
}

// A status report from a Windows HID trace of an A70 with firmware 0x13. Byte 2 was f0 and the
// other fields matched the settings of the mouse.
TEST(CpiProfile, ReadsALiveStatusWithHighFlagBits) {
  constexpr std::array<u8, 14> captured{0x07, 0x01, 0xf0, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x03, 0xe8, 0x11, 0x00, 0x01};
  HidReport report{};
  std::ranges::transform(captured, report.begin(), [](const u8 value) { return std::byte{value}; });
  const auto status = decodeLiveCpiStatus(report);
  ASSERT_TRUE(status);
  EXPECT_EQ(status->presetIndex, 0);
  EXPECT_EQ(status->reportRateCode, 0x11);
  EXPECT_EQ(status->buttonTableIndex, 0);
}

}  // namespace
}  // namespace ob
