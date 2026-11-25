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
    .flashLayouts = {},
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

TEST(DeviceCatalog, SelectsTheVerifiedLayoutForEachA70ProgrammingMode) {
  const auto* key = kA70Profile.findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ec, 0x13);
  const auto* click = kA70Profile.findFlashLayout(FlashFormat::clickProgramming, 0x04ec, 0x04ef, 0x13);
  ASSERT_NE(key, nullptr);
  ASSERT_NE(click, nullptr);
  EXPECT_EQ(key->wordCount, 0x4000);
  EXPECT_EQ(click->wordCount, 0x4000);

  EXPECT_EQ(kA70Profile.findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ef, 0x13), nullptr);
  EXPECT_EQ(kA70Profile.findFlashLayout(FlashFormat::clickProgramming, 0x04ec, 0x04ec, 0x13), nullptr);
  EXPECT_EQ(kA70Profile.findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ed, 0x13), nullptr);
  EXPECT_EQ(kA70Profile.findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ec, 0x0f), nullptr);
  EXPECT_EQ(kA70Profile.findFlashLayout(FlashFormat::clickProgramming, 0x0003, 0x04ef, 0x13), nullptr);
}

TEST(DeviceCatalog, ProvidesFlashAccessOnlyForLayoutsDeclaredByTheSelectedModel) {
  const auto* detected = findDeviceProfile(kTestCatalog, 0xfffe, 0x0001);
  ASSERT_NE(detected, nullptr);
  EXPECT_EQ(detected->findFlashLayout(FlashFormat::keyProgramming, 0x0003, 0x0002, 0x01), nullptr);

  constexpr std::array layouts{
      FlashLayout{.format = FlashFormat::keyProgramming, .configurationUsage = 0x0002, .firmwareVersion = 0x01, .wordCount = 0x2000}};
  auto example = *detected;
  example.flashLayouts = layouts;
  const auto* layout = example.findFlashLayout(FlashFormat::keyProgramming, 0x0003, 0x0002, 0x01);
  ASSERT_NE(layout, nullptr);
  EXPECT_EQ(layout->wordCount, 0x2000);
  EXPECT_EQ(example.findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ec, 0x13), nullptr);
}

}  // namespace
}  // namespace ob
