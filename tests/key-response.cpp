#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

// The A70 custom CPI and button records.
constexpr u16 kA70CustomCpiWord = 0x2400;
constexpr u16 kA70CustomButtonWord = 0x2600;

TEST(ProfileRecord, BuildsTheCapturedResetReports) {
  const HidReport cpiClear{std::byte{7}, std::byte{0x2f}, std::byte{1}, std::byte{0x24}};
  const HidReport buttonClear{std::byte{7}, std::byte{0x2f}, std::byte{1}, std::byte{0x26}};
  EXPECT_EQ(makeProfileMarkerReport(kA70CustomCpiWord, 0), cpiClear);
  EXPECT_EQ(makeProfileMarkerReport(kA70CustomButtonWord, 0), buttonClear);
}

TEST(ProfileRecord, RoundsButtonWritesToCompleteEraseBlocks) {
  EXPECT_EQ(buttonProfileWriteSize(0x280 * kFlashWordSize), 0x300 * kFlashWordSize);
  EXPECT_EQ(buttonProfileWriteSize(0x300 * kFlashWordSize), 0x300 * kFlashWordSize);
  EXPECT_EQ(buttonProfileWriteSize(0x360 * kFlashWordSize), 0x400 * kFlashWordSize);
  EXPECT_EQ(buttonProfileWriteSize(0x400 * kFlashWordSize), 0x400 * kFlashWordSize);
  EXPECT_EQ(buttonProfileWriteSize(0xe50 * kFlashWordSize), 0xf00 * kFlashWordSize);
  EXPECT_THROW(std::ignore = buttonProfileWriteSize(0x1710 * kFlashWordSize), DeviceError);
  EXPECT_THROW(std::ignore = buttonProfileWriteSize(0x361 * kFlashWordSize), DeviceError);
  EXPECT_THROW(std::ignore = buttonProfileWriteSize(0), DeviceError);
}

constexpr auto kFactoryHeader = [] {
  KeyResponseHeader header{};
  storeLittleEndianWord(header, 0, 0xa4a4);
  storeLittleEndianWord(header, 2, 0xa4a4);
  storeLittleEndianWord(header, 12, 0x0001);
  return header;
}();

constexpr auto kCustomRecord = [] {
  std::array<std::byte, 1280> record{};
  storeLittleEndianWord(record, 0, 0xa4a4);
  storeLittleEndianWord(record, 2, 0xa4a4);
  storeLittleEndianWord(record, 4, 0x0960);
  storeLittleEndianWord(record, 6, 0x4a69);
  storeLittleEndianWord(record, 8, 0x0600);
  storeLittleEndianWord(record, 12, 0x0001);
  storeLittleEndianWord(record, 26, 0x026f);
  storeLittleEndianWord(record, 40, 0x00f0);
  return record;
}();

TEST(KeyResponse, UsesFactoryDelayWhenCustomProfileIsDisabled) {
  KeyResponseHeader custom{};
  storeLittleEndianWord(custom, 0, 0xa400);
  storeLittleEndianWord(custom, 12, 0x0011);
  const auto response = decodeKeyResponse(kFactoryHeader, custom);
  EXPECT_EQ(response.milliseconds, 0u);
  EXPECT_FALSE(response.customProfile);
}

TEST(KeyResponse, ReadsDelayFromCustomButtonProfile) {
  auto custom = kFactoryHeader;
  storeLittleEndianWord(custom, 0, 0x00a4);
  storeLittleEndianWord(custom, 12, 0x0008);
  const auto response = decodeKeyResponse(kFactoryHeader, custom);
  EXPECT_EQ(response.milliseconds, 7u);
  EXPECT_TRUE(response.customProfile);
}

TEST(KeyResponse, DecodesMaximumDelayFromLowByte) {
  auto custom = kFactoryHeader;
  storeLittleEndianWord(custom, 12, 0xff11);
  EXPECT_EQ(decodeKeyResponse(kFactoryHeader, custom).milliseconds, 16u);
}

TEST(KeyResponse, RejectsInvalidDelayCodes) {
  auto custom = kFactoryHeader;
  storeLittleEndianWord(custom, 12, 0x0000);
  EXPECT_THROW(std::ignore = decodeKeyResponse(kFactoryHeader, custom), DeviceError);
  storeLittleEndianWord(custom, 12, 0x0012);
  EXPECT_THROW(std::ignore = decodeKeyResponse(kFactoryHeader, custom), DeviceError);
}

TEST(KeyResponse, RejectsUnrecognizedFactoryHeader) {
  EXPECT_THROW(std::ignore = decodeKeyResponse(KeyResponseHeader{}, kFactoryHeader), DeviceError);
}

TEST(KeyResponse, ChangesOnlyTheSavedDelayAndChecksums) {
  auto expected = kCustomRecord;
  storeLittleEndianWord(expected, 4, 0x0967);
  storeLittleEndianWord(expected, 6, 0x4a93);
  storeLittleEndianWord(expected, 12, 0x0008);
  EXPECT_TRUE(std::ranges::equal(makeKeyResponseRecord(kCustomRecord, 7), expected));
  EXPECT_TRUE(std::ranges::equal(makeKeyResponseRecord(kCustomRecord, 0), kCustomRecord));
}

TEST(KeyResponse, RejectsUnrecognizedButtonProfilesAndDelays) {
  EXPECT_THROW(std::ignore = makeKeyResponseRecord(kCustomRecord, 17), DeviceError);
  EXPECT_THROW(std::ignore = makeKeyResponseRecord(std::span{kCustomRecord}.first<32>(), 7), DeviceError);
  auto damaged = kCustomRecord;
  damaged.back() = std::byte{1};
  EXPECT_THROW(std::ignore = makeKeyResponseRecord(damaged, 7), DeviceError);
  storeLittleEndianWord(damaged, 0, 0);
  EXPECT_THROW(std::ignore = makeKeyResponseRecord(damaged, 7), DeviceError);
}

// The mouse uses the record as soon as the first marker is there, so that one comes last.
TEST(KeyResponse, PublishesBothButtonMarkersAfterTheFullUpload) {
  const auto updated = makeKeyResponseRecord(kCustomRecord, 16);
  const auto reports = makeProfileWriteReports(kA70CustomButtonWord, updated, 2);
  ASSERT_EQ(reports.size(), 42u);
  EXPECT_EQ(littleEndianWord(reports.front(), 8), 0xffffu);
  EXPECT_EQ(littleEndianWord(reports.front(), 10), 0xffffu);
  EXPECT_EQ(reports.front()[20], std::byte{0x11});
  EXPECT_EQ(reports[39][3], std::byte{0x28});
  EXPECT_EQ(reports[39][4], std::byte{0x70});
  HidReport finish{
      std::byte{7}, std::byte{0x2f}, std::byte{1}, std::byte{0x26},
      std::byte{}, std::byte{}, std::byte{}, std::byte{}, std::byte{0xa4}, std::byte{0xa4}};
  EXPECT_EQ(reports[41], finish);
  finish[4] = std::byte{1};
  EXPECT_EQ(reports[40], finish);
}

TEST(KeyResponse, AppliesDelayWithoutAButtonTableSwitch) {
  const auto updated = makeKeyResponseRecord(kCustomRecord, 7);
  HidReport expected{std::byte{7}, std::byte{0x0c}};
  expected[8] = std::byte{6};
  expected[10] = std::byte{8};
  EXPECT_EQ(makeKeyResponseApplyReport(std::span{updated}.first<kButtonProfileHeaderSize>()), expected);
}

}  // namespace
}  // namespace ob
