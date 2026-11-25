#include "device/DeviceCatalog.hpp"
#include <array>
#include <gtest/gtest.h>

namespace ob {
namespace {

constexpr std::array<u16, 1> kExampleUsages{0x0002};
constexpr DeviceProfile kExampleProfile{
    .modelName = "Example mouse",
    .vendorId = 0xfffe,
    .normalProductId = 0x0001,
    .bootloaderProductId = std::nullopt,
    .configurationPage = 0xff00,
    .firmwareFamily = 0x0003,
    .configurationUsages = kExampleUsages,
    .flash = {},
};
constexpr std::array kTestCatalog{&kA70Profile, &kExampleProfile};

TEST(DeviceCatalog, SelectsTheModelCandidateFromBothUsbIds) {
  EXPECT_EQ(findDeviceProfile(kTestCatalog, 0x09da, 0x5575), &kA70Profile);
  EXPECT_EQ(findDeviceProfile(kTestCatalog, 0xfffe, 0x0001), &kExampleProfile);
  EXPECT_EQ(findDeviceProfile(kTestCatalog, 0x09da, 0x0001), nullptr);
  EXPECT_EQ(findDeviceProfile(kDeviceCatalog, 0xfffe, 0x0001), nullptr);
}

TEST(DeviceCatalog, RejectsAmbiguousNormalModeUsbIds) {
  auto conflicting = kExampleProfile;
  conflicting.vendorId = kA70Profile.vendorId;
  conflicting.normalProductId = kA70Profile.normalProductId;
  const std::array<const DeviceProfile*, 2> catalog{&kA70Profile, &conflicting};
  EXPECT_EQ(findDeviceProfile(catalog, 0x09da, 0x5575), nullptr);
}

TEST(DeviceCatalog, ChecksTheHidPageAndUsageOfTheSelectedModel) {
  ASSERT_NE(findDeviceProfile(kTestCatalog, 0xfffe, 0x0001), nullptr);
  const auto& profile = *findDeviceProfile(kTestCatalog, 0xfffe, 0x0001);
  EXPECT_TRUE(profile.acceptsConfiguration(0xff00, 0x0002));
  EXPECT_FALSE(profile.acceptsConfiguration(0xff32, 0x0002));
  EXPECT_FALSE(profile.acceptsConfiguration(0xff00, 0x04ec));
  EXPECT_TRUE(kA70Profile.acceptsConfiguration(0xff32, 0x04ec));
  EXPECT_TRUE(kA70Profile.acceptsConfiguration(0xff32, 0x04ed));
  EXPECT_TRUE(kA70Profile.acceptsConfiguration(0xff32, 0x04ef));
}

TEST(DeviceCatalog, DistinguishesABootloaderFromANormalModeCandidate) {
  EXPECT_TRUE(isKnownBootloader(kTestCatalog, 0x09da, 0xd022));
  EXPECT_FALSE(isKnownBootloader(kTestCatalog, 0x09da, 0x5575));
  EXPECT_FALSE(isKnownBootloader(kTestCatalog, 0xfffe, 0));
  EXPECT_EQ(findDeviceProfile(kTestCatalog, 0x09da, 0xd022), nullptr);
}

}  // namespace
}  // namespace ob
