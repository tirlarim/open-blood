#include "Error/DeviceError.hpp"
#include "commons/LittleEndian.hpp"
#include "device/KeyResponse.hpp"
#include <gtest/gtest.h>
#include <tuple>

namespace ob {
namespace {

constexpr auto kFactoryHeader = [] {
  KeyResponseHeader header{};
  storeLittleEndianWord(header, 0, 0xa4a4);
  storeLittleEndianWord(header, 2, 0xa4a4);
  storeLittleEndianWord(header, 12, 0x0001);
  return header;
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

}  // namespace
}  // namespace ob
