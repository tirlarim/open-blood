#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

std::vector<std::byte> hexBytes(const std::string_view text) {
  std::vector<std::byte> bytes(text.size() / 2);
  for (usize index = 0; index < bytes.size(); ++index) {
    u8 value{};
    std::from_chars(text.data() + 2 * index, text.data() + 2 * index + 2, value, 16);
    bytes[index] = static_cast<std::byte>(value);
  }
  return bytes;
}

// The descriptors of the configuration interface that the factory firmware returned in the SN8 emulator.
constexpr std::string_view kA70Descriptor =
    "05010906a1018501050719e029e7150025017501950881020507190029971500250175019698008102c005010980a1018502190029b7150026b7009501"
    "75088100c0050c0901a10185031a00002a3c021500263c02751095018100c005010902a10185040901a10005010930093116018026ff7f751095028106"
    "c0c00632ff0aec04a10185071901293f150026ff007508953f81001901293f150026ff007508953fb102c0";
constexpr std::string_view kAcir2Descriptor =
    "05010906a1018501050719e029e715002501750195088102050719002967150025017501956881020985098709880989098a098b099109927501960800"
    "8102c005010980a1018502190029b7150026b700950175088100c0050c0901a10185031a00002a3c021500263c02751095018100c00631ff0ab800a101"
    "85071901290f150026ff007508950f810019012947150026ff0075089547b102c0";

TEST(HidConnection, ReadsTheReportLengthFromTheDescriptor) {
  EXPECT_EQ(featureReportSize(hexBytes(kA70Descriptor), kReportId), 64u);
  EXPECT_EQ(featureReportSize(hexBytes(kAcir2Descriptor), kReportId), 72u);
  // The keyboard and media reports of the same interface have no feature report.
  for (const auto other : {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{8}}) {
    EXPECT_FALSE(featureReportSize(hexBytes(kA70Descriptor), other));
  }
}

TEST(HidConnection, FollowsGlobalItemsAndRejectsMalformedDescriptors) {
  // Two feature fields of 8 and 3 bits, with a Push and Pop around the second.
  EXPECT_EQ(featureReportSize(hexBytes("850775089501b100a475019503b100b4b100"), kReportId), 1u + 3u);
  // A long item is skipped with its data.
  EXPECT_EQ(featureReportSize(hexBytes("fe02f0b1b1850775089504b102"), kReportId), 5u);
  EXPECT_FALSE(featureReportSize({}, kReportId));
  EXPECT_FALSE(featureReportSize(hexBytes("fe"), kReportId));
  EXPECT_FALSE(featureReportSize(hexBytes("850775089504b102b4"), kReportId));
  EXPECT_FALSE(featureReportSize(hexBytes("850775089504b10226ff"), kReportId));
  EXPECT_FALSE(featureReportSize(hexBytes("850777ffffffff97ffffffffb102"), kReportId));
}

}  // namespace
}  // namespace ob
