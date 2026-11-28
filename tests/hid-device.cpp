#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

namespace ob {
namespace {

using Json = nlohmann::json;

constexpr u16 kA70Family = 0x04ec;
constexpr u16 kA70KeyUsage = 0x04ec;
constexpr u16 kA70ClickUsage = 0x04ef;
constexpr u8 kA70Firmware = 0x13;
constexpr u16 kA70CustomCpiWord = 0x2400;
constexpr u16 kA70CustomButtonWord = 0x2600;
constexpr usize kA70FlashWords = 0x4000;
constexpr u16 kA70SettingsWord = 0x3e00;
constexpr u16 kA70BrightnessWord = kA70SettingsWord + kSettingsBrightnessWord;

std::vector<std::byte> hexBytes(const std::string_view text) {
  std::vector<std::byte> bytes(text.size() / 2);
  for (usize index = 0; index < bytes.size(); ++index) {
    u8 value{};
    std::from_chars(text.data() + 2 * index, text.data() + 2 * index + 2, value, 16);
    bytes[index] = static_cast<std::byte>(value);
  }
  return bytes;
}

// Answers the A70 feature reports used by the configuration commands. Flash starts with the
// factory CPI and button records of the selected mode taken from the WorkShop images.
class VirtualA70 final : public HidReportTransport {
public:
  explicit VirtualA70(const FlashFormat mode)
      : usage_(mode == FlashFormat::keyProgramming ? kA70KeyUsage : kA70ClickUsage), flash_(kA70FlashWords * kFlashWordSize) {
    std::ifstream file(OPEN_BLOOD_A70_RECORDS_FIXTURE);
    const auto fixture = Json::parse(file);
    const auto& records = fixture.at("modes").at(kProgrammingModes[std::to_underlying(mode)]);
    for (const auto* name : {"cpi", "buttons"}) {
      const auto& record = records.at(name);
      u16 address{};
      const auto text = record.at("address").get<std::string>();
      std::from_chars(text.data(), text.data() + text.size(), address, 16);
      std::ranges::copy(hexBytes(record.at("bytes").get<std::string>()), flash_.begin() + address * kFlashWordSize);
      (std::string_view{name} == "cpi" ? factoryCpi_ : factoryButtons_) = address;
    }
    storeWord(kFlashFamilyWord, kA70Family);
    storeWord(kFlashSignatureWord, kFlashProfileMarker);
    storeWord(kFlashSignatureWord + 1, kA70Firmware);
    storeWord(kFlashAccessProbeAddress, 0x2d02);
    storeWord(kA70BrightnessWord, 3);
  }

  [[nodiscard]] u16 usage() const { return usage_; }

  // Stores a custom CPI record copied from the factory record, as WorkShop leaves it.
  void addCustomCpi(const u16 factoryWord) {
    std::vector<std::byte> record(kCpiRecordSize);
    std::ranges::copy_n(flash_.begin() + factoryWord * kFlashWordSize, kCpiRecordSize, record.begin());
    storeLittleEndianWord(record, kFlashWordSize, kCustomCpiHeader);
    updateProfileChecksums(record);
    std::ranges::copy(record, flash_.begin() + kA70CustomCpiWord * kFlashWordSize);
  }

  [[nodiscard]] u16 word(const u16 address) const { return littleEndianWord(flash_, address * kFlashWordSize); }

  void sendFeature(const std::span<const std::byte> report) const override {
    ASSERT_EQ(report.size(), kReportSize);
    ASSERT_EQ(report[0], kReportId);
    std::ranges::copy(report, reply_.begin());
    const auto address = static_cast<u16>(std::to_integer<u16>(report[3]) << 8u | std::to_integer<u16>(report[4]));
    const auto opcode = report[1];
    opcodes.push_back(std::to_integer<u8>(opcode));
    if (opcode == kReadDeviceInfo) {
      storeLittleEndianWord(reply_, kConfigurationUsageOffset, usage_);
      reply_[kFirmwareVersionOffset] = static_cast<std::byte>(kA70Firmware);
    } else if (opcode == kReadRecordAddresses) {
      // The addresses that the A70 reported in both programming modes.
      const std::array<u16, 6> addresses{kA70CustomCpiWord, kA70CustomButtonWord, kA70SettingsWord, factoryCpi_, 0x3ff0, factoryButtons_};
      for (usize index = 0; index < addresses.size(); ++index) {
        storeLittleEndianWord(reply_, kRecordAddressesOffset + index * kFlashWordSize, addresses[index]);
      }
    } else if (opcode == kReadConfiguration && report[5] == kFlashWindowMode) {
      if (address != kFlashAccessProbeAddress) {
        flashReads.push_back(address);
      }
      if (flashReadable_) {
        ASSERT_LE((address + 0x1cu) * kFlashWordSize, flash_.size());
        std::copy_n(flash_.begin() + address * kFlashWordSize, kReportSize - kFlashHeaderSize, reply_.begin() + kFlashHeaderSize);
      }
    } else if (opcode == kReadConfiguration) {
      storeLittleEndianWord(reply_, kFirmwareFamilyOffset, kA70Family);
    } else if (opcode == kFlashAccessRequest[1]) {
      flashReadable_ = report[kFlashHeaderSize] == std::byte{1};
    } else if (opcode == kProfileWriteMode) {
      profileWritable_ = report[kProfileWriteModeOffset] == std::byte{1};
    } else if (opcode == kProfileTransfer) {
      transfer(report, address);
    } else if (opcode == std::byte{0x0d}) {
      livePreset_ = report[kCpiSelectionOffset + 1];
      liveRate_ = report[kCpiSelectionOffset + 5];
    } else if (opcode == kSetLiveStatusReporting || opcode == kRequestLiveStatus) {
      statusPending_ = opcode == kRequestLiveStatus || report[kLiveStatusEnableOffset] == std::byte{1};
    } else if (opcode == kBrightness) {
      if (report[kBrightnessWriteFlagOffset] == kBrightnessWriteFlag) {
        brightness_ = report[kBrightnessLevelOffset];
      }
      reply_[kBrightnessLevelOffset] = brightness_;
    } else if (opcode == kSaveSettings) {
      flash_[kA70BrightnessWord * kFlashWordSize] = brightness_;
    } else if (opcode == kApplyButtonSettings) {
      // The firmware reloads the saved button record. The active table stays 0.
      applies.emplace_back();
      std::ranges::copy(report, applies.back().begin());
    } else if (opcode == kReloadLightingEffect) {
    } else if (opcode == kRestartDevice) {
      restarted = true;
    } else {
      ADD_FAILURE() << "Unexpected feature report opcode " << std::to_integer<unsigned>(opcode);
    }
  }

  usize readFeature(const std::span<std::byte> report) const override {
    std::ranges::copy(reply_, report.begin());
    return reply_.size();
  }

  usize readInput(const std::span<std::byte> report, std::chrono::milliseconds) const override {
    if (!std::exchange(statusPending_, false)) {
      return 0;
    }
    std::ranges::fill(report, std::byte{});
    report[0] = kReportId;
    report[1] = kLiveStatusReport;
    report[kLiveReportRateOffset] = liveRate_;
    report[kLiveCpiPresetOffset] = livePreset_;
    return kReportSize;
  }

  [[nodiscard]] usize count(const std::byte opcode) const { return std::ranges::count(opcodes, std::to_integer<u8>(opcode)); }

  mutable std::vector<u8> opcodes;
  mutable std::vector<u16> flashReads;
  mutable std::vector<u16> profileWrites;
  mutable std::vector<HidReport> applies;
  mutable bool restarted = false;

private:
  void storeWord(const u16 address, const u16 value) { storeLittleEndianWord(flash_, address * kFlashWordSize, value); }

  void transfer(const std::span<const std::byte> report, const u16 address) const {
    if (report[2] == std::byte{}) {
      std::copy_n(
          flash_.begin() + address * kFlashWordSize, kProfileDataWord * kFlashWordSize, reply_.begin() + kFlashHeaderSize);
      return;
    }
    // Chunks need write mode. The WorkShop RESET writes the two markers without it.
    ASSERT_TRUE(profileWritable_ || report[2] == kProfileWriteFinish);
    const auto size = report[2] == kProfileWriteChunk ? kProfileWriteChunkSize : kFlashWordSize;
    ASSERT_LE((address * kFlashWordSize) + size, flash_.size());
    profileWrites.push_back(address);
    std::ranges::copy(report.subspan(kFlashHeaderSize, size), flash_.begin() + address * kFlashWordSize);
  }

  u16 usage_;
  u16 factoryCpi_{};
  u16 factoryButtons_{};
  mutable std::vector<std::byte> flash_;
  mutable HidReport reply_{};
  mutable bool flashReadable_ = false;
  mutable bool profileWritable_ = false;
  mutable bool statusPending_ = false;
  mutable std::byte livePreset_{};
  mutable std::byte liveRate_{0x01};
  mutable std::byte brightness_{3};
};

struct Session {
  explicit Session(const FlashFormat mode) {
    auto transport = std::make_unique<VirtualA70>(mode);
    mouse = transport.get();
    device = std::make_unique<HidDevice>(std::move(transport), mouse->usage());
    profile = bundledDeviceCatalog().resolve(0x09da, 0x5575, 0xff32, device->readHidIdentity());
  }

  VirtualA70* mouse;
  std::unique_ptr<HidDevice> device;
  const DeviceProfile* profile;
};

TEST(HidDevice, ReadsTheFactoryCpiRecordOfEachMode) {
  Session key(FlashFormat::keyProgramming);
  Session click(FlashFormat::clickProgramming);
  ASSERT_NE(key.profile, nullptr);
  ASSERT_EQ(click.profile, key.profile);

  const auto keyCpi = key.device->readSavedCpiProfile(*key.profile, {});
  const auto clickCpi = click.device->readSavedCpiProfile(*click.profile, {});
  EXPECT_TRUE(std::ranges::contains(key.mouse->flashReads, 0x1966));
  EXPECT_FALSE(std::ranges::contains(key.mouse->flashReads, 0x1952));
  EXPECT_TRUE(std::ranges::contains(click.mouse->flashReads, 0x1952));
  EXPECT_FALSE(std::ranges::contains(click.mouse->flashReads, 0x1966));

  // Both images carry the same factory CPI table.
  EXPECT_EQ(clickCpi.source, CpiProfileSource::factory);
  EXPECT_EQ(clickCpi.factory.initialPresetIndex, keyCpi.factory.initialPresetIndex);
  ASSERT_EQ(clickCpi.factory.presets.size(), keyCpi.factory.presets.size());
  for (usize index = 0; index < keyCpi.factory.presets.size(); ++index) {
    EXPECT_EQ(clickCpi.factory.presets[index].code, keyCpi.factory.presets[index].code);
  }
}

TEST(HidDevice, SavesTheCustomCpiRecordInLeftClickProgramming) {
  Session click(FlashFormat::clickProgramming);
  click.mouse->addCustomCpi(0x1952);
  ASSERT_EQ(click.device->readSavedCpiProfile(*click.profile, {}).source, CpiProfileSource::custom);

  click.device->saveStartupCpiPreset(*click.profile, 2, {});
  const std::vector<u16> chunks{0x2400, 0x2410, 0x2420, 0x2430, 0x2440, 0x2450, 0x2460, 0x2470, 0x2400};
  EXPECT_EQ(click.mouse->profileWrites, chunks);
  EXPECT_EQ(click.mouse->word(kA70CustomCpiWord), kFlashProfileMarker);
  const auto saved = click.device->readSavedCpiProfile(*click.profile, {});
  ASSERT_TRUE(saved.custom);
  EXPECT_EQ(saved.custom->initialPresetIndex, 2u);

  click.device->selectCpiPreset(*click.profile, 1, {});
  const auto live = click.device->readLiveCpiStatus();
  ASSERT_TRUE(live);
  EXPECT_EQ(live->presetIndex, 1u);
}

TEST(HidDevice, ReadsSharedButtonRecordSettingsInLeftClickProgramming) {
  Session click(FlashFormat::clickProgramming);
  const auto keyResponse = click.device->readSavedKeyResponse(*click.profile, {});
  EXPECT_FALSE(keyResponse.customProfile);
  EXPECT_EQ(keyResponse.milliseconds, 0u);
  EXPECT_TRUE(std::ranges::contains(click.mouse->flashReads, 0x1988));

  const auto lighting = click.device->readLighting(*click.profile, {});
  EXPECT_EQ(lighting.savedBrightness, 3);
  // Both factory records hold Neon Glare.
  EXPECT_EQ(lighting.savedEffect, LightingEffect::neonGlare);

  click.device->saveBrightness(*click.profile, 1, {});
  EXPECT_EQ(click.mouse->word(kA70BrightnessWord), 1u);

  const auto clicks = click.device->readClickProgramming(*click.profile, {});
  EXPECT_EQ(clicks.factory, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
  EXPECT_FALSE(clicks.custom);
}

TEST(HidDevice, RejectsModeSpecificFeaturesBeforeFlashAccess) {
  Session click(FlashFormat::clickProgramming);
  EXPECT_THROW(static_cast<void>(click.device->readButtonProfileStatus(*click.profile, {})), DeviceError);
  EXPECT_THROW(static_cast<void>(click.device->readButtonProfileTrigger(*click.profile, {})), DeviceError);
  EXPECT_THROW(static_cast<void>(click.device->saveButtonProfileCount(*click.profile, 2, {})), DeviceError);
  EXPECT_THROW(click.device->saveButtonProfileTrigger(*click.profile, ButtonInput::middle, {}), DeviceError);
  EXPECT_THROW(click.device->selectButtonProfile(*click.profile, 1, {}), DeviceError);
  EXPECT_THROW(static_cast<void>(click.device->readButtonAssignments(*click.profile, 1, {})), DeviceError);
  EXPECT_TRUE(click.mouse->flashReads.empty());

  Session key(FlashFormat::keyProgramming);
  EXPECT_THROW(static_cast<void>(key.device->readClickProgramming(*key.profile, {})), DeviceError);
  EXPECT_THROW(key.device->saveClickProgramming(*key.profile, ClickSwapChange{true}, {}), DeviceError);
  EXPECT_TRUE(key.mouse->flashReads.empty());
  EXPECT_TRUE(key.mouse->profileWrites.empty());
}

TEST(HidDevice, CreatesTheCustomCpiRecordOnTheFirstEditAfterAModeSwitch) {
  Session key(FlashFormat::keyProgramming);
  ASSERT_EQ(key.device->readSavedCpiProfile(*key.profile, {}).source, CpiProfileSource::factory);

  key.device->saveCpiPreset(*key.profile, 1, CpiAxes{.x = 1400, .y = 1400}, {});
  EXPECT_EQ(key.mouse->word(kA70CustomCpiWord), kFlashProfileMarker);
  EXPECT_EQ(key.mouse->word(kA70CustomCpiWord + 1), kCustomCpiHeader);
  EXPECT_EQ(key.mouse->word(kA70CustomCpiWord + kCpiWorkShopTableWord), kCpiWorkShopTable.front());

  const auto saved = key.device->readSavedCpiProfile(*key.profile, {});
  EXPECT_EQ(saved.source, CpiProfileSource::custom);
  ASSERT_TRUE(saved.custom);
  ASSERT_EQ(saved.custom->presets.size(), saved.factory.presets.size());
  for (usize index = 0; index < saved.factory.presets.size(); ++index) {
    const auto expected = index == 1 ? std::optional{CpiAxes{.x = 1400, .y = 1400}} : saved.factory.presets[index].cpi;
    EXPECT_EQ(saved.custom->presets[index].cpi, expected);
  }
  EXPECT_EQ(saved.custom->reportRateCode, saved.factory.reportRateCode);

  key.device->saveReportingRate(*key.profile, 500, {});
  EXPECT_EQ(key.device->readSavedCpiProfile(*key.profile, {}).custom->presets[1].cpi, (CpiAxes{.x = 1400, .y = 1400}));
}

TEST(HidDevice, CreatesTheDefaultButtonRecordOnTheFirstEdit) {
  Session key(FlashFormat::keyProgramming);
  const auto factory = key.device->readButtonAssignments(*key.profile, std::nullopt, {});
  ASSERT_FALSE(factory.customProfile);

  const ButtonAction tab{ButtonActionKind::keyboard, 0x2b};
  key.device->saveButtonAssignment(*key.profile, ButtonInput::back, tab, {});
  EXPECT_EQ(key.mouse->word(kA70CustomButtonWord), kFlashProfileMarker);
  EXPECT_EQ(key.mouse->word(kA70CustomButtonWord + 1), kFlashProfileMarker);

  const auto saved = key.device->readButtonAssignments(*key.profile, std::nullopt, {});
  EXPECT_TRUE(saved.customProfile);
  const auto action = [](const ButtonAssignments& assignments, const ButtonInput input) {
    return assignments.inputs[std::to_underlying(input)].action;
  };
  for (const auto input : {ButtonInput::left, ButtonInput::right, ButtonInput::middle, ButtonInput::forward, ButtonInput::scrollUp}) {
    EXPECT_EQ(action(saved, input), action(factory, input)) << kButtonInputNames[std::to_underlying(input)];
  }
  EXPECT_EQ(saved.inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
}

TEST(HidDevice, CreatesTheDefaultButtonRecordForALightingEffect) {
  Session key(FlashFormat::keyProgramming);
  EXPECT_EQ(key.device->readLighting(*key.profile, {}).savedEffect, LightingEffect::neonGlare);
  key.device->saveLightingEffect(*key.profile, LightingEffect::breathing, {});
  EXPECT_EQ(key.device->readLighting(*key.profile, {}).savedEffect, LightingEffect::breathing);
}

TEST(HidDevice, CreatesTheDefaultClickRecordOnTheFirstAssignment) {
  Session click(FlashFormat::clickProgramming);
  const auto factory = click.device->readButtonAssignments(*click.profile, std::nullopt, {});
  ASSERT_FALSE(factory.customProfile);
  EXPECT_EQ(factory.inputs[std::to_underlying(ButtonInput::topN)].action, "Click mode N");

  click.device->saveButtonAssignment(*click.profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {});
  EXPECT_EQ(click.mouse->word(kA70CustomButtonWord), kFlashProfileMarker);
  EXPECT_EQ(click.mouse->word(kA70CustomButtonWord + kButtonProfileModeWord), kCustomClickProfileMode);
  ASSERT_FALSE(click.mouse->applies.empty());
  // WorkShop's 07 0c 00 00 00 00 00 00 06 80 01 after each Left Click Programming upload.
  const auto& apply = click.mouse->applies.back();
  EXPECT_EQ(apply[kApplyButtonTableLimitOffset], std::byte{0x06});
  EXPECT_EQ(apply[kApplyButtonTableSelectOffset], std::byte{kApplyButtonTableSelectFlag});
  EXPECT_EQ(apply[kApplyKeyResponseOffset], std::byte{0x01});

  const auto saved = click.device->readButtonAssignments(*click.profile, std::nullopt, {});
  EXPECT_TRUE(saved.customProfile);
  EXPECT_EQ(saved.inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
  for (const auto input : {ButtonInput::left, ButtonInput::right, ButtonInput::middle, ButtonInput::forward, ButtonInput::top3}) {
    EXPECT_EQ(saved.inputs[std::to_underlying(input)].action, factory.inputs[std::to_underlying(input)].action)
        << kButtonInputNames[std::to_underlying(input)];
  }
  const auto clicks = click.device->readClickProgramming(*click.profile, {});
  ASSERT_TRUE(clicks.custom);
  EXPECT_EQ(clicks.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
  EXPECT_THROW(click.device->saveButtonAssignment(*click.profile, ButtonInput::topN, {ButtonActionKind::keyboard, 0x2b}, {}), DeviceError);
}

TEST(HidDevice, SavesKeyResponseLightingAndClicksFromFactorySettings) {
  Session keyResponse(FlashFormat::clickProgramming);
  keyResponse.device->saveKeyResponse(*keyResponse.profile, 7, {});
  EXPECT_EQ(keyResponse.device->readSavedKeyResponse(*keyResponse.profile, {}).milliseconds, 7u);

  Session lighting(FlashFormat::clickProgramming);
  lighting.device->saveLightingEffect(*lighting.profile, LightingEffect::breathing, {});
  EXPECT_EQ(lighting.device->readLighting(*lighting.profile, {}).savedEffect, LightingEffect::breathing);

  Session swap(FlashFormat::clickProgramming);
  swap.device->saveClickProgramming(*swap.profile, ClickSwapChange{true}, {});
  const auto clicks = swap.device->readClickProgramming(*swap.profile, {});
  ASSERT_TRUE(clicks.custom);
  EXPECT_TRUE(clicks.custom->swappedButtons);
}

TEST(HidDevice, ResetsLeftClickProgramming) {
  Session click(FlashFormat::clickProgramming);
  click.device->saveKeyResponse(*click.profile, 7, {});
  click.device->saveCpiPreset(*click.profile, 1, CpiAxes{.x = 1600, .y = 1600}, {});
  click.device->resetSettings(*click.profile, {});
  EXPECT_EQ(click.mouse->word(kA70CustomCpiWord), 0u);
  EXPECT_EQ(click.mouse->word(kA70CustomButtonWord), 0u);
  EXPECT_TRUE(click.mouse->restarted);
}

TEST(HidDevice, IdentifiesTheFirmwareOncePerConnection) {
  Session click(FlashFormat::clickProgramming);
  const auto before = click.mouse->count(kReadDeviceInfo);
  static_cast<void>(click.device->readSavedCpiProfile(*click.profile, {}));
  static_cast<void>(click.device->readLighting(*click.profile, {}));
  static_cast<void>(click.device->readSavedKeyResponse(*click.profile, {}));
  EXPECT_EQ(click.mouse->count(kReadDeviceInfo), before + 1);
}

}  // namespace
}  // namespace ob
