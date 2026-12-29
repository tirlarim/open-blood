#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

const DeviceCatalog& exampleCatalog() {
  static const auto catalog = DeviceCatalog::load(OPEN_BLOOD_DEVICE_FIXTURE);
  return catalog;
}

TEST(DeviceCatalog, ResolvesAMouseByHidUsageAndFirmwareFamily) {
  const auto& catalog = exampleCatalog();
  EXPECT_TRUE(catalog.hasVendor(0xfffe));
  EXPECT_FALSE(catalog.hasVendor(0xfffd));
  EXPECT_TRUE(catalog.supportsUsage(0xfffe, 0xff32, 0x0002));
  EXPECT_FALSE(catalog.supportsUsage(0xfffd, 0xff32, 0x0002));
  // The usage counts only on the configuration page of the family's chip, never on a loader's page.
  for (const auto page : std::array<u16, 7>{0x0001, 0xff00, 0xff20, 0xff21, 0xff22, 0xff30, 0xff31}) {
    EXPECT_FALSE(catalog.supportsUsage(0xfffe, page, 0x0002)) << page;
  }
  EXPECT_FALSE(catalog.supportsUsage(0xfffe, 0xff32, 0x0005));

  const auto* first = catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0002, 0x0001, 0x13});
  const auto* second = catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0002, 0x0003, 0x13});
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  EXPECT_EQ(first->id, "example-one");
  EXPECT_EQ(second->id, "example-two");
  EXPECT_EQ(catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0002, 0x0005, 0x13}), nullptr);
  EXPECT_EQ(catalog.resolve(0xfffd, 0xff32, HidIdentity{0x0002, 0x0001, 0x13}), nullptr);
}

TEST(DeviceCatalog, RejectsAmbiguousHidIdentity) {
  const auto& catalog = exampleCatalog();
  EXPECT_THROW(static_cast<void>(catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0004, 0x0003, 0x13})), DeviceError);
}

TEST(DeviceCatalog, RequiresAUniqueBootloaderIdentityForRecovery) {
  const auto& catalog = exampleCatalog();
  const auto* first = catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0002, 0x0001, 0x13});
  ASSERT_NE(first, nullptr);
  EXPECT_TRUE(catalog.hasBootloaderUsb(0xfffe, 0x0003));
  EXPECT_FALSE(catalog.hasUniqueBootloader(*first));
}

TEST(DeviceCatalog, GrantsFlashAccessOnlyForADeclaredLayoutAndVersion) {
  const auto& catalog = exampleCatalog();
  constexpr HidIdentity laterFirmware{0x0002, 0x0001, 0x20};
  const auto* first = catalog.resolve(0xfffe, 0xff32, laterFirmware);
  const auto* second = catalog.resolve(0xfffe, 0xff32, HidIdentity{0x0002, 0x0003, 0x13});
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  const auto* layout = first->findFlashLayout(FlashFormat::keyProgramming, 0x0001, 0x0002, 0x13);
  ASSERT_NE(layout, nullptr);
  EXPECT_EQ(layout->wordCount, 0x4000);
  EXPECT_FALSE(layout->recoveryImage);
  EXPECT_EQ(first->findFlashLayout(FlashFormat::keyProgramming, 0x0001, 0x0002, laterFirmware.firmwareVersion), nullptr);
  EXPECT_EQ(first->findFlashLayout(FlashFormat::clickProgramming, 0x0001, 0x0002, 0x13), nullptr);
  EXPECT_EQ(second->findFlashLayout(FlashFormat::keyProgramming, 0x0003, 0x0002, 0x13), nullptr);
}

std::string catalogWithLayout(const std::string_view cpi, const std::string_view buttons) {
  return std::format(
      R"({{"schemaVersion": 1, "models": [{{
        "id": "one", "name": "One", "protocol": "bloody-hid", "vendorId": "fffe",
        "firmwareFamily": "0001", "configurationUsages": ["0002"],
        "sensor": {{"workshop": 3327, "maxCpi": 12000}}, "maxReportRate": 2000,
        "flashLayouts": [{{"mode": "key", "usage": "0002", "version": "13", "wordCount": 16384, "settings": "3e00",
          "cpi": {}, "buttons": {}}}]}}]}})",
      cpi,
      buttons);
}

TEST(DeviceCatalog, ValidatesProfileRecordAddresses) {
  const auto catalog = DeviceCatalog::parse(
      catalogWithLayout(R"({"factory": "1952", "custom": "2400"})", R"({"factory": "1988", "custom": "2600"})"));
  // The span points into the catalog; a named one keeps -Wdangling-gsl from taking it for a temporary owner.
  const auto profiles = catalog.profiles();
  const auto& layout = profiles.front().flashLayouts.front();
  EXPECT_EQ(layout.cpi.factory, 0x1952);
  EXPECT_EQ(layout.buttons.custom, 0x2600);

  // Every layout declares both records.
  EXPECT_THROW(
      static_cast<void>(DeviceCatalog::parse(catalogWithLayout(R"({"factory": "1952", "custom": "2400"})", "null"))), DeviceError);
  // A record must fit in flash.
  EXPECT_THROW(
      static_cast<void>(DeviceCatalog::parse(
          catalogWithLayout(R"({"factory": "1952", "custom": "3fc0"})", R"({"factory": "1988", "custom": "2600"})"))),
      DeviceError);
  // Button profile writes erase whole blocks from the custom record.
  EXPECT_THROW(
      static_cast<void>(DeviceCatalog::parse(
          catalogWithLayout(R"({"factory": "1952", "custom": "2400"})", R"({"factory": "1988", "custom": "2610"})"))),
      DeviceError);
}

TEST(DeviceCatalog, LoadsTheWorkShopFamiliesInTheProductionCatalog) {
  const auto& catalog = bundledDeviceCatalog();
  // The 62 wired firmware families that WorkShop accepts.
  ASSERT_EQ(catalog.profiles().size(), 62);
  const auto* profile = catalog.resolve(0x09da, 0xff32, HidIdentity{0x04ec, 0x04ec, 0x13});
  ASSERT_NE(profile, nullptr);
  EXPECT_EQ(profile->modelName, "A60/A70");
  EXPECT_TRUE(catalog.hasBootloaderUsb(0x09da, 0xd022));
  EXPECT_TRUE(catalog.hasUniqueBootloader(*profile));
  // The loader names the family in its usage. The tested A70's loader has usage ff22:04ed, and an
  // A90's shares the USB ID and the hardware value.
  EXPECT_TRUE(profile->acceptsBootloader(0xff22, 0x04ed));
  EXPECT_FALSE(profile->acceptsBootloader(0xff22, 0x04fd));
  EXPECT_FALSE(profile->acceptsBootloader(0x0001, 0x04ed));
  EXPECT_FALSE(profile->acceptsBootloader(0xff32, 0x04ed));

  // The A60 and A70 share their firmware, which comes in two variants of each mode. The tested A70
  // had usage 04ed and firmware 0x0f before its first update, and a published A60 has usage 04ee.
  EXPECT_EQ(catalog.resolve(0x09da, 0xff32, HidIdentity{0x04ed, 0x04ec, 0x0f}), profile);
  EXPECT_EQ(catalog.resolve(0x09da, 0xff32, HidIdentity{0x04ee, 0x04ec, 0x13}), profile);
  EXPECT_EQ(profile->programmingMode(0x04ec), FlashFormat::keyProgramming);
  EXPECT_EQ(profile->programmingMode(0x04ed), FlashFormat::keyProgramming);
  EXPECT_EQ(profile->programmingMode(0x04ee), FlashFormat::clickProgramming);
  EXPECT_EQ(profile->programmingMode(0x04ef), FlashFormat::clickProgramming);
  EXPECT_EQ(profile->programmingMode(0x04f0), std::nullopt);
  for (const auto& layout : profile->flashLayouts) {
    EXPECT_FALSE(bundledDefaultButtonProfile(layout).empty());
  }

  const auto* a90 = catalog.resolve(0x09da, 0xff32, HidIdentity{0x04fd, 0x04fc, 0x0c});
  ASSERT_NE(a90, nullptr);
  EXPECT_EQ(a90->modelName, "A90cir P3332A");
  EXPECT_EQ(catalog.resolve(0x09da, 0x0001, HidIdentity{0x04fd, 0x04fc, 0x0c}), nullptr);
  const auto* small = catalog.resolve(0x09da, 0xff30, HidIdentity{0x0010, 0x0010, 0xf5});
  ASSERT_NE(small, nullptr);
  EXPECT_EQ(small->findFlashLayout(0x0010, 0x0010, 0xf5)->settings, 0x2700);

  const auto* key = profile->findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ec, 0x13);
  const auto* click = profile->findFlashLayout(FlashFormat::clickProgramming, 0x04ec, 0x04ef, 0x13);
  ASSERT_NE(key, nullptr);
  ASSERT_NE(click, nullptr);
  EXPECT_EQ(key->wordCount, 0x4000);
  EXPECT_EQ(click->wordCount, 0x4000);
  EXPECT_EQ(key->cpi.factory, 0x1966);
  EXPECT_EQ(key->buttons.factory, 0x199c);
  EXPECT_EQ(click->cpi.factory, 0x1952);
  EXPECT_EQ(click->buttons.factory, 0x1988);
  for (const auto* layout : {key, click}) {
    EXPECT_EQ(layout->cpi.custom, 0x2400);
    EXPECT_EQ(layout->buttons.custom, 0x2600);
  }
  EXPECT_EQ(profile->findFlashLayout(0x04ec, 0x04ef, 0x13), click);
  ASSERT_TRUE(key->recoveryImage);
  ASSERT_TRUE(click->recoveryImage);
  EXPECT_EQ(key->recoveryImage->file, "bin/A60cir_P3332A_4EC_0_13.sn8encode5");
  EXPECT_EQ(click->recoveryImage->file, "bin/A60cir_P3332A_4EC_3_13.sn8encode5");
  // Recovery installs the variants that were captured from WorkShop.
  const auto* otherKey = profile->findFlashLayout(FlashFormat::keyProgramming, 0x04ec, 0x04ed, 0x13);
  ASSERT_NE(otherKey, nullptr);
  EXPECT_FALSE(otherKey->recoveryImage);
}

// The loader of the 10K-word and 12K-word chips takes an identity request for a write to the first
// word of the memory. No family may accept a loader's page, whatever its usage.
TEST(DeviceCatalog, NeverTakesALoaderForAMouse) {
  const auto& catalog = bundledDeviceCatalog();
  for (const auto& profile : catalog.profiles()) {
    SCOPED_TRACE(profile.id);
    const auto* chip = profile.chip();
    ASSERT_NE(chip, nullptr);
    for (const auto& layout : profile.flashLayouts) {
      EXPECT_EQ(layout.wordCount, chip->wordCount);
      EXPECT_TRUE(catalog.supportsUsage(profile.vendorId, chip->configurationPage, layout.configurationUsage));
      for (const auto& other : kSn8Chips) {
        EXPECT_FALSE(catalog.supportsUsage(profile.vendorId, other.loaderPage, layout.configurationUsage));
        EXPECT_EQ(profile.acceptsBootloader(other.loaderPage, layout.configurationUsage), other.loaderPage == chip->loaderPage);
      }
    }
  }
  EXPECT_FALSE(catalog.hasBootloaderUsb(0x09da, 0xd020));
  EXPECT_FALSE(catalog.hasBootloaderUsb(0x09da, 0xd021));
}

TEST(DeviceCatalog, TakesTheRecordAddressesOfAnotherFirmwareVersionFromTheMouse) {
  const auto* profile = bundledDeviceCatalog().resolve(0x09da, 0xff32, HidIdentity{0x04ec, 0x04ec, 0x13});
  ASSERT_NE(profile, nullptr);
  const auto& known = *profile->findFlashLayout(0x04ec, 0x04ec, 0x13);
  // What firmware 0x0f of the A70 reports.
  const RecordAddresses reported{
      .cpi = {.factory = 0x182a, .custom = 0x2400}, .buttons = {.factory = 0x1860, .custom = 0x2600}, .settings = 0x3e00};
  const auto older = layoutForVersion(known, 0x0f, reported);
  ASSERT_TRUE(older);
  EXPECT_EQ(older->firmwareVersion, 0x0f);
  EXPECT_EQ(recordAddresses(*older), reported);
  EXPECT_EQ(older->wordCount, known.wordCount);
  EXPECT_FALSE(older->recoveryImage);

  // Two families keep the saved records one erase block lower in their older firmware.
  auto lower = reported;
  lower.cpi.custom -= 0x100;
  lower.buttons.custom -= 0x100;
  const auto moved = layoutForVersion(known, 0x0f, lower);
  ASSERT_TRUE(moved);
  EXPECT_EQ(recordAddresses(*moved), lower);

  auto movedSettings = reported;
  movedSettings.settings = 0x3d00;
  EXPECT_FALSE(layoutForVersion(known, 0x0f, movedSettings));
  // The saved records start erase blocks between the factory records and the settings.
  for (const auto address : std::array<u16, 6>{0x0000, 0x2400, 0x2610, 0x3a00, 0x3b00, 0x3e00}) {
    auto outside = reported;
    outside.buttons.custom = address;
    EXPECT_FALSE(layoutForVersion(known, 0x0f, outside)) << address;
  }
  // A factory record lies between the start of the firmware and the saved records.
  for (const auto address : std::array<u16, 5>{0x0000, 0x0100, 0x23c1, 0x2600, 0xffff}) {
    auto outside = reported;
    outside.cpi.factory = address;
    EXPECT_FALSE(layoutForVersion(known, 0x0f, outside)) << address;
  }
}

TEST(DeviceCatalog, DecodesTheFirmwareBundledInTheExecutable) {
  for (const auto mode : {FlashFormat::keyProgramming, FlashFormat::clickProgramming}) {
    const auto image = bundledRecoveryImage("a70", mode);
    EXPECT_EQ(image.device().id, "a70");
    EXPECT_EQ(image.layout().format, mode);
    EXPECT_EQ(image.layout().firmwareVersion, 0x13);
  }
  EXPECT_FALSE(bundledResource("devices.json").empty());
  EXPECT_TRUE(bundledResource("bin/missing.sn8encode5").empty());
  EXPECT_THROW(static_cast<void>(bundledRecoveryImage("a70", FlashFormat::keyProgramming, 0x14)), DeviceError);
  EXPECT_THROW(static_cast<void>(bundledRecoveryImage("unknown", FlashFormat::keyProgramming)), DeviceError);
}

TEST(FirmwareRecovery, DerivesTheUsbProductIdFromTheMouseId) {
  // The tested A70 reports mouse ID f3 8c 6a 50 in its bootloader and enumerates as 09da:5575.
  EXPECT_EQ(usbProductIdForMouseId(0x8cf3), 0x5575);
  // A published A60 has ID 65 ea a4 26 and product ID 72e7, and an A90 has ce 9b a0 8f and 5450.
  EXPECT_EQ(usbProductIdForMouseId(0xea65), 0x72e7);
  EXPECT_EQ(usbProductIdForMouseId(0x9bce), 0x5450);
  EXPECT_EQ(usbProductIdForMouseId(0x0000), 0x1882);
  EXPECT_EQ(usbProductIdForMouseId(0xffff), 0x7881);
  // 0x8c17 computes 0x5499, which WorkShop's UsbID.txt replaces.
  EXPECT_EQ(usbProductIdForMouseId(0x8c17), 0x549a);
}

TEST(FirmwareRecovery, PatchesOnlyTheListedWordsOfBothA70Images) {
  for (const auto mode : {FlashFormat::keyProgramming, FlashFormat::clickProgramming}) {
    for (const auto& patch : kFirmwarePatches) {
      const auto image = bundledRecoveryImage("a70", mode);
      const auto patched = image.patched(patch);
      EXPECT_EQ(patched.patch(), &patch);
      const auto before = image.reports();
      const auto after = patched.reports();
      ASSERT_EQ(after.size(), before.size());
      std::map<u16, u16> changed;
      for (usize report = 0; report + 2 < after.size(); ++report) {
        for (usize word = 0; word < 16; ++word) {
          const auto offset = 8 + word * 2;
          const auto value = littleEndianWord(after[report], offset);
          if (value != littleEndianWord(before[report], offset)) {
            changed[static_cast<u16>(0x0100 + report * 16 + word)] = value;
          }
        }
      }
      std::map<u16, u16> expected;
      for (const auto& [word, original, replacement] : patch.words) {
        if (original != replacement) {
          expected[word] = replacement;
        }
      }
      EXPECT_EQ(changed, expected);
      EXPECT_TRUE(std::ranges::equal(after.last(2), before.last(2)));
      EXPECT_THROW(static_cast<void>(patched.patched(patch)), DeviceError);
    }
  }
}

TEST(FirmwareRecovery, RefusesAPatchForOtherFirmware) {
  const auto image = bundledRecoveryImage("a70", FlashFormat::keyProgramming);
  constexpr std::array wrong{FirmwareWordPatch{0x18de, 0x1234, 0x0000}};
  EXPECT_THROW(static_cast<void>(image.patched(FirmwarePatch{"wrong", "", wrong})), DeviceError);
  constexpr std::array marker{FirmwareWordPatch{0x0100, 0xffff, 0x0000}};
  EXPECT_THROW(static_cast<void>(image.patched(FirmwarePatch{"marker", "", marker})), DeviceError);
}

TEST(FirmwareRecovery, WritesTheConnectedMouseProductIdIntoTheReports) {
  const auto image = bundledRecoveryImage("a70", FlashFormat::keyProgramming);
  const auto captured = image.reports();
  // The placeholders of the two factory images.
  EXPECT_EQ(image.factoryProductId(), 0xfeec);
  EXPECT_EQ(bundledRecoveryImage("a70", FlashFormat::clickProgramming).factoryProductId(), 0xfeef);
  const auto same = image.reportsFor(0x5575);
  EXPECT_TRUE(std::ranges::equal(same, captured));

  const auto other = image.reportsFor(0x1234);
  ASSERT_EQ(other.size(), captured.size());
  std::vector<std::pair<usize, usize>> changed;
  for (usize report = 0; report < other.size(); ++report) {
    for (usize index = 0; index < other[report].size(); ++index) {
      if (other[report][index] != captured[report][index]) {
        changed.emplace_back(report, index);
      }
    }
  }
  // Words 0x0528 and 0x0529 are words 8 and 9 of the block report for 0x0520.
  const usize block = (0x0520 - 0x0100) / 16;
  ASSERT_EQ(changed, (std::vector<std::pair<usize, usize>>{{block, 8 + 16}, {block, 8 + 18}}));
  EXPECT_EQ(other[block][8 + 16], std::byte{0x34});
  EXPECT_EQ(other[block][8 + 18], std::byte{0x12});
}

}  // namespace
}  // namespace ob
