#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

#include "key-locks.hpp"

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

// What a virtual mouse reports about itself: its configuration usage, firmware version and family,
// and the six record addresses of its 07 05 reply.
struct VirtualIdentity {
  u16 usage;
  u8 version;
  u16 family;
  std::array<u16, 6> addresses;
  usize featureSize = kReportSize;
  usize inputSize = kReportSize;
};

// Answers the feature reports used by the configuration commands from a flash image.
class VirtualMouse final : public HidReportTransport {
public:
  VirtualMouse(std::vector<std::byte> flash, const VirtualIdentity& identity)
      : identity_(identity), flash_(std::move(flash)), reply_(identity.featureSize) {}

  [[nodiscard]] usize featureReportSize() const override { return identity_.featureSize; }

  [[nodiscard]] u16 usage() const { return identity_.usage; }

  [[nodiscard]] u16 brightnessWord() const { return static_cast<u16>(identity_.addresses[2] + kSettingsBrightnessWord); }

  // Stores a custom CPI record copied from the factory record, as WorkShop leaves it.
  void addCustomCpi(const u16 factoryWord) {
    std::vector<std::byte> record(kCpiRecordSize);
    std::ranges::copy_n(flash_.begin() + factoryWord * kFlashWordSize, kCpiRecordSize, record.begin());
    storeLittleEndianWord(record, kFlashWordSize, kCustomCpiHeader);
    updateProfileChecksums(record);
    std::ranges::copy(record, flash_.begin() + identity_.addresses[0] * kFlashWordSize);
  }

  [[nodiscard]] u16 word(const u16 address) const { return littleEndianWord(flash_, address * kFlashWordSize); }

  void storeWord(const u16 address, const u16 value) { storeLittleEndianWord(flash_, address * kFlashWordSize, value); }

  void sendFeature(const std::span<const std::byte> report) const override {
    if (beforeReport) {
      beforeReport(report);
    }
    // The firmware ignores a report of another length.
    ASSERT_EQ(report.size(), identity_.featureSize);
    ASSERT_EQ(report[0], kReportId);
    std::ranges::copy(report, reply_.begin());
    const auto address = static_cast<u16>(std::to_integer<u16>(report[3]) << 8u | std::to_integer<u16>(report[4]));
    const auto opcode = report[1];
    opcodes.push_back(std::to_integer<u8>(opcode));
    if (opcode == kReadDeviceInfo) {
      storeLittleEndianWord(reply_, kConfigurationUsageOffset, identity_.usage);
      reply_[kFirmwareVersionOffset] = static_cast<std::byte>(identity_.version);
    } else if (opcode == kReadRecordAddresses) {
      for (usize index = 0; index < identity_.addresses.size(); ++index) {
        storeLittleEndianWord(reply_, kRecordAddressesOffset + index * kFlashWordSize, identity_.addresses[index]);
      }
    } else if (opcode == kReadConfiguration && report[5] == kFlashWindowMode) {
      if (address != kFlashAccessProbeAddress) {
        flashReads.push_back(address);
      }
      if (flashReadable_) {
        ASSERT_LE((address + 0x1cu) * kFlashWordSize, flash_.size());
        const auto window = identity_.featureSize - kFlashHeaderSize;
        std::copy_n(
            flash_.begin() + address * kFlashWordSize,
            std::min(window, flash_.size() - address * kFlashWordSize),
            reply_.begin() + kFlashHeaderSize);
        if (identity_.featureSize > kReportSize) {
          // The 10K-word and 12K-word chips count the address up while they copy.
          const auto next = address + window / kFlashWordSize;
          reply_[3] = static_cast<std::byte>(next >> 8u);
          reply_[4] = static_cast<std::byte>(next & 0xffu);
        }
      }
    } else if (opcode == kReadConfiguration) {
      storeLittleEndianWord(reply_, kFirmwareFamilyOffset, identity_.family);
    } else if (opcode == kFlashAccessRequest[1]) {
      flashReadable_ = report[kFlashHeaderSize] == std::byte{1};
    } else if (opcode == kProfileWriteMode) {
      profileWritable_ = report[kProfileWriteModeOffset] == std::byte{1};
    } else if (opcode == kProfileTransfer) {
      transfer(report, address);
    } else if (opcode == std::byte{0x0d}) {
      std::ranges::copy(report.first<kReportSize>(), selection.begin());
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
      flash_[brightnessWord() * kFlashWordSize] = brightness_;
    } else if (opcode == kApplyButtonSettings) {
      // The firmware reloads the saved button record. Bit 7 of byte 9 selects a table.
      if ((report[kApplyButtonTableSelectOffset] & std::byte{kApplyButtonTableSelectFlag}) != std::byte{}) {
        liveTable = report[kApplyButtonTableSelectOffset] & kLiveButtonTableMask;
      }
      applies.emplace_back();
      std::ranges::copy(report.first<kReportSize>(), applies.back().begin());
    } else if (opcode == kReloadLightingEffect) {
    } else if (opcode == kSetLightingColorSource || opcode == kSetLiveLighting) {
      lighting.emplace_back();
      std::ranges::copy(report.first<kReportSize>(), lighting.back().begin());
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
    report[kLiveButtonTableOffset] = liveTable;
    return identity_.inputSize;
  }

  void settle(std::chrono::milliseconds) const override {}

  [[nodiscard]] usize count(const std::byte opcode) const { return static_cast<usize>(std::ranges::count(opcodes, std::to_integer<u8>(opcode))); }

  // Can throw a HidError, as for a report that does not reach the mouse.
  std::function<void(std::span<const std::byte>)> beforeReport;
  mutable std::vector<u8> opcodes;
  mutable std::vector<u16> flashReads;
  mutable std::vector<u16> profileWrites;
  mutable std::vector<HidReport> applies;
  mutable std::vector<HidReport> lighting;
  mutable HidReport selection{};
  mutable bool restarted = false;
  mutable std::byte liveTable{};

private:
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

  VirtualIdentity identity_;
  mutable std::vector<std::byte> flash_;
  mutable std::vector<std::byte> reply_;
  mutable bool flashReadable_ = false;
  mutable bool profileWritable_ = false;
  mutable bool statusPending_ = false;
  mutable std::byte livePreset_{};
  mutable std::byte liveRate_{0x01};
  mutable std::byte brightness_{3};
};

struct VirtualFirmware {
  u8 version = kA70Firmware;
  // How far below their addresses in firmware 0x13 the factory records lie.
  u16 factoryShift = 0;
  u16 customButtons = kA70CustomButtonWord;
};

// The A70 with the factory CPI and button records of the selected mode, taken from its images.
std::unique_ptr<VirtualMouse> makeVirtualA70(const FlashFormat mode, const VirtualFirmware& firmware = {}) {
  std::vector<std::byte> flash(kA70FlashWords * kFlashWordSize);
  const auto store = [&](const u16 address, const u16 value) { storeLittleEndianWord(flash, address * kFlashWordSize, value); };
  std::ifstream file(OPEN_BLOOD_A70_RECORDS_FIXTURE);
  const auto fixture = Json::parse(file);
  const auto& records = fixture.at("modes").at(kProgrammingModes[std::to_underlying(mode)]);
  std::array<u16, 2> factory{};
  for (usize index = 0; const auto* name : {"cpi", "buttons"}) {
    const auto& record = records.at(name);
    const auto text = record.at("address").get<std::string>();
    std::from_chars(text.data(), text.data() + text.size(), factory[index], 16);
    factory[index] -= firmware.factoryShift;
    std::ranges::copy(hexBytes(record.at("bytes").get<std::string>()), flash.begin() + factory[index++] * kFlashWordSize);
  }
  store(kFlashFamilyWord, kA70Family);
  store(kFlashSignatureWord, kFlashProfileMarker);
  store(kFlashSignatureWord + 1, firmware.version);
  store(kFlashAccessProbeAddress, 0x2d02);
  store(kA70BrightnessWord, 3);
  // The addresses that the A70 reported in both programming modes.
  const VirtualIdentity identity{
      .usage = mode == FlashFormat::keyProgramming ? kA70KeyUsage : kA70ClickUsage,
      .version = firmware.version,
      .family = kA70Family,
      .addresses = {kA70CustomCpiWord, firmware.customButtons, kA70SettingsWord, factory[0], 0x3ff0, factory[1]},
  };
  return std::make_unique<VirtualMouse>(std::move(flash), identity);
}

struct Session {
  explicit Session(const FlashFormat mode, const VirtualFirmware& firmware = {}) : Session(makeVirtualA70(mode, firmware), 0xff32) {}

  Session(std::unique_ptr<VirtualMouse> transport, const u16 page) {
    mouse = transport.get();
    device = std::make_unique<HidDevice>(std::move(transport), mouse->usage());
    profile = bundledDeviceCatalog().resolve(0x09da, page, device->readHidIdentity());
  }

  VirtualMouse* mouse;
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

// The tested A70 had firmware 0x0f before its first WorkShop update.
TEST(HidDevice, ReadsAndSavesSettingsOnAnotherFirmwareVersion) {
  for (const auto mode : {FlashFormat::keyProgramming, FlashFormat::clickProgramming}) {
    SCOPED_TRACE(kProgrammingModes[std::to_underlying(mode)]);
    Session known(mode);
    Session older(mode, {.version = 0x0f, .factoryShift = 0x13c});
    ASSERT_EQ(older.profile, known.profile);

    const auto cpi = older.device->readSavedCpiProfile(*older.profile, {});
    const auto expected = known.device->readSavedCpiProfile(*known.profile, {});
    ASSERT_EQ(cpi.factory.presets.size(), expected.factory.presets.size());
    for (usize index = 0; index < cpi.factory.presets.size(); ++index) {
      EXPECT_EQ(cpi.factory.presets[index].cpi, expected.factory.presets[index].cpi) << "preset " << index + 1;
    }
    EXPECT_EQ(
        older.device->readLighting(*older.profile, {}).savedEffect, known.device->readLighting(*known.profile, {}).savedEffect);

    // The first edit creates the custom button record.
    EXPECT_FALSE(older.device->readSavedKeyResponse(*older.profile, {}).customProfile);
    older.device->saveKeyResponse(*older.profile, 7, {});
    const auto keyResponse = older.device->readSavedKeyResponse(*older.profile, {});
    EXPECT_TRUE(keyResponse.customProfile);
    EXPECT_EQ(keyResponse.milliseconds, 7u);
    older.device->saveCpiPreset(*older.profile, 0, CpiAxes{.x = 1600, .y = 1600}, {});
    const auto edited = older.device->readSavedCpiProfile(*older.profile, {});
    ASSERT_TRUE(edited.custom);
    EXPECT_EQ(edited.custom->presets[0].cpi, (CpiAxes{.x = 1600, .y = 1600}));
  }
}

TEST(HidDevice, RefusesAnotherFirmwareVersionWithUnknownRecordAddresses) {
  Session moved(FlashFormat::keyProgramming, {.version = 0x20, .customButtons = 0x3d00});
  ASSERT_NE(moved.profile, nullptr);
  EXPECT_THROW(static_cast<void>(moved.device->readSavedKeyResponse(*moved.profile, {})), DeviceError);
  EXPECT_THROW(moved.device->saveKeyResponse(*moved.profile, 7, {}), DeviceError);
  EXPECT_TRUE(moved.mouse->flashReads.empty());
  EXPECT_TRUE(moved.mouse->profileWrites.empty());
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

TEST(HidDevice, ShowsAHostLightingColorWithoutWritingFlash) {
  Session key(FlashFormat::keyProgramming);
  key.device->applyLightingColor(*key.profile, {.red = 0xff, .green = 0x80, .blue = 0x00}, {});
  ASSERT_EQ(key.mouse->lighting.size(), 2u);
  EXPECT_EQ(key.mouse->lighting[0], makeLightingColorSourceReport(true));
  EXPECT_EQ(key.mouse->lighting[1], makeLiveLightingReport(LightingEffect::constant, {.red = 0xff, .green = 0x80, .blue = 0x00}));
  EXPECT_TRUE(key.mouse->profileWrites.empty());

  key.mouse->lighting.clear();
  key.device->resetLightingColor(*key.profile, {});
  ASSERT_EQ(key.mouse->lighting.size(), 1u);
  EXPECT_EQ(key.mouse->lighting[0], makeLightingColorSourceReport(false));
  EXPECT_EQ(key.mouse->opcodes.back(), std::to_integer<u8>(kReloadLightingEffect));
}

TEST(HidDevice, SavesTheBreathingSpeedAndWaveOnlyWithTheSmoothPalettePatch) {
  Session key(FlashFormat::keyProgramming);
  EXPECT_THROW(key.device->saveLightingSpeed(*key.profile, 5, {}), DeviceError);
  EXPECT_THROW(key.device->saveLightingWave(*key.profile, LightingWave::sine, {}), DeviceError);
  EXPECT_THROW(key.device->saveLightingAnimation(*key.profile, kLightingPresets.front().animation, {}), DeviceError);
  EXPECT_FALSE(key.device->readLighting(*key.profile, {}).smoothPalettePatch);
  EXPECT_TRUE(key.mouse->profileWrites.empty());

  const auto& patch = *std::ranges::find(kFirmwarePatches, kSmoothPalettePatch, &FirmwarePatch::argument);
  for (const auto& [word, original, replacement] : patch.words) {
    key.mouse->storeWord(word, replacement);
  }
  key.device->saveLightingSpeed(*key.profile, 5, {});
  EXPECT_EQ(key.mouse->opcodes.back(), std::to_integer<u8>(kReloadLightingEffect));
  key.device->saveLightingWave(*key.profile, LightingWave::log, {});
  const auto lighting = key.device->readLighting(*key.profile, {});
  EXPECT_EQ(lighting.savedSpeed, 5);
  EXPECT_EQ(lighting.savedWave, LightingWave::log);
  EXPECT_EQ(lighting.savedEffect, LightingEffect::breathing);
  EXPECT_FALSE(lighting.savedChannels);
  EXPECT_TRUE(lighting.smoothPalettePatch);

  key.device->saveLightingChannel(*key.profile, 1, {.speed = 9, .curve = LightingCurve::steps, .high = 0x80}, {});
  EXPECT_EQ(key.mouse->opcodes.back(), std::to_integer<u8>(kReloadLightingEffect));
  const auto channels = key.device->readLighting(*key.profile, {});
  EXPECT_EQ(channels.savedWave, LightingWave::channels);
  EXPECT_EQ(channels.savedSpeed, 5);
  ASSERT_TRUE(channels.savedChannels);
  EXPECT_EQ((*channels.savedChannels)[1], (LightingChannel{.speed = 9, .curve = LightingCurve::steps, .phase = 0, .low = 0, .high = 0x80}));

  // The animation takes as many record chunk writes as one speed change.
  auto writes = key.mouse->profileWrites.size();
  key.device->saveLightingSpeed(*key.profile, 1, {});
  const auto speedWrites = key.mouse->profileWrites.size() - writes;
  writes = key.mouse->profileWrites.size();
  key.device->saveLightingAnimation(*key.profile, kLightingPresets[3].animation, {});
  EXPECT_EQ(key.mouse->profileWrites.size() - writes, speedWrites);
  const auto ocean = key.device->readLighting(*key.profile, {});
  EXPECT_EQ(ocean.savedWave, LightingWave::fade);
  EXPECT_EQ(ocean.savedSpeed, 1);
  EXPECT_EQ(ocean.savedPalette, kLightingPresets[3].animation.palette);
}

TEST(HidDevice, SavesWheelColorsWithThePatchWithoutChangingTheCpiSource) {
  Session key(FlashFormat::keyProgramming);
  EXPECT_THROW(key.device->saveWheelColor(*key.profile, 1, {.red = 0x20, .green = 0xff}, {}), DeviceError);
  EXPECT_TRUE(key.mouse->profileWrites.empty());
  EXPECT_FALSE(key.device->readWheelColors(*key.profile, {}).patch);

  const auto& patch = *std::ranges::find(kFirmwarePatches, kWheelColorPatch, &FirmwarePatch::argument);
  for (const auto& [word, original, replacement] : patch.words) {
    key.mouse->storeWord(word, replacement);
  }
  const auto lighting = key.device->readLighting(*key.profile, {});
  EXPECT_TRUE(lighting.wheelColorPatch);
  EXPECT_TRUE(lighting.smoothPalettePatch);
  EXPECT_EQ(lighting.wheelColors, kStockWheelColors);

  key.device->saveWheelColor(*key.profile, 1, {.red = 0x20, .green = 0xff}, {});
  auto expected = kStockWheelColors;
  expected[1] = {.red = 0x20, .green = 0xff};
  const auto status = key.device->readWheelColors(*key.profile, {});
  EXPECT_TRUE(status.patch);
  EXPECT_EQ(status.saved, expected);
  // The record exists now, disabled, so the mouse keeps its factory CPI presets.
  EXPECT_EQ(key.mouse->word(kA70CustomCpiWord), 0);
  EXPECT_EQ(key.device->readSavedCpiProfile(*key.profile, {}).source, CpiProfileSource::factory);

  // A CPI edit enables a custom record built from the factory one and keeps the colors.
  key.device->saveCpiPreset(*key.profile, 1, CpiAxes{.x = 1400, .y = 1400}, {});
  EXPECT_EQ(key.device->readSavedCpiProfile(*key.profile, {}).source, CpiProfileSource::custom);
  EXPECT_EQ(key.device->readWheelColors(*key.profile, {}).saved, expected);

  key.device->resetWheelColors(*key.profile, {});
  EXPECT_FALSE(key.device->readWheelColors(*key.profile, {}).saved);
  const auto cpi = key.device->readSavedCpiProfile(*key.profile, {});
  EXPECT_EQ(cpi.source, CpiProfileSource::custom);
  EXPECT_EQ(cpi.custom->presets[1].cpi, (CpiAxes{.x = 1400, .y = 1400}));
  const auto writes = key.mouse->profileWrites.size();
  key.device->resetWheelColors(*key.profile, {});
  EXPECT_EQ(key.mouse->profileWrites.size(), writes);

  // The apps save all slots at once, and an unchanged set writes nothing.
  const WheelColors all{{{.red = 0xff, .green = 0x40}, {.red = 0x20, .green = 0xff}, {.red = 0xff, .green = 0x90}}};
  key.device->saveWheelColors(*key.profile, all, {});
  EXPECT_EQ(key.device->readLighting(*key.profile, {}).wheelColors, all);
  const auto saved = key.mouse->profileWrites.size();
  key.device->saveWheelColors(*key.profile, all, {});
  EXPECT_EQ(key.mouse->profileWrites.size(), saved);
  EXPECT_EQ(key.device->readSavedCpiProfile(*key.profile, {}).custom->presets[1].cpi, (CpiAxes{.x = 1400, .y = 1400}));
}

TEST(HidDevice, CreatesTheDefaultClickRecordOnTheFirstAssignment) {
  Session click(FlashFormat::clickProgramming);
  const auto factory = click.device->readButtonAssignments(*click.profile, std::nullopt, {});
  ASSERT_FALSE(factory.customProfile);
  EXPECT_EQ(factory.inputs[std::to_underlying(ButtonInput::topN)].action, "Click mode N");

  click.device->saveButtonAssignment(*click.profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {});
  EXPECT_EQ(click.mouse->word(kA70CustomButtonWord), kFlashProfileMarker);
  EXPECT_EQ(click.mouse->word(kA70CustomButtonWord + kButtonProfileModeWord), kClickProfileMode);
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

TEST(HidDevice, AppliesAnEditedCpiPresetAtOnce) {
  for (const auto format : {FlashFormat::keyProgramming, FlashFormat::clickProgramming}) {
    Session session(format);
    session.device->saveCpiPreset(*session.profile, 0, CpiAxes{.x = 100, .y = 100}, {});
    const auto saved = session.device->readSavedCpiProfile(*session.profile, {});
    ASSERT_EQ(saved.custom->presets[0].cpi, (CpiAxes{.x = 100, .y = 100}));
    EXPECT_EQ(session.mouse->selection, makeCpiSelectionReport(saved, 0));
  }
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

struct FirmwareImage {
  std::filesystem::path path;
  u16 usage;
  u8 version;
};

// The wired WorkShop images, named <family name>_<family>_<variant>_<version>.sn8encode5.
std::vector<FirmwareImage> firmwareImages() {
  static const std::regex name(R"(.+_([0-9A-Fa-f]+)_([0-3])_([0-9A-Fa-f]{2})\.sn8encode5)");
  std::vector<FirmwareImage> images;
  for (const auto& entry : std::filesystem::directory_iterator(OPEN_BLOOD_FIRMWARE_DIRECTORY)) {
    std::smatch match;
    const auto filename = entry.path().filename().string();
    if (!std::regex_match(filename, match, name)) {
      continue;
    }
    images.push_back({
        .path = entry.path(),
        .usage = static_cast<u16>(std::stoul(match[1].str(), nullptr, 16) + std::stoul(match[2].str())),
        .version = static_cast<u8>(std::stoul(match[3].str(), nullptr, 16)),
    });
  }
  std::ranges::sort(images, {}, &FirmwareImage::path);
  return images;
}

// A mouse of any wired family: the factory flash of its WorkShop image and the identity and
// record addresses that the image's handlers report.
std::optional<Session> familySession(const FirmwareImage& image) {
  std::ifstream file(image.path, std::ios::binary);
  const std::vector<char> contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  auto flash = decodeSn8Image(std::as_bytes(std::span{contents}), image.path.filename().string());
  const u16 family = image.usage & 0xfffc;
  const auto* chip = std::ranges::find(kSn8Chips, flash.size() / kFlashWordSize, &Sn8Chip::wordCount);
  if (chip == kSn8Chips.end()) {
    ADD_FAILURE() << image.path.filename() << " has an unknown memory size";
    return std::nullopt;
  }
  const auto* profile = bundledDeviceCatalog().resolve(0x09da, chip->configurationPage, HidIdentity{image.usage, family, image.version});
  if (!profile) {
    return std::nullopt;
  }
  const auto* layout = profile->findFlashLayout(family, image.usage, image.version);
  if (!layout) {
    ADD_FAILURE() << image.path.filename() << " has no layout";
    return std::nullopt;
  }
  storeLittleEndianWord(flash, savedBrightnessWord(*layout) * kFlashWordSize, 3);
  const VirtualIdentity identity{
      .usage = image.usage,
      .version = image.version,
      .family = family,
      .addresses = {layout->cpi.custom, layout->buttons.custom, layout->settings, layout->cpi.factory, 0, layout->buttons.factory},
      // The descriptors of the images: 72 and 16 bytes on the 10K-word and 12K-word chips.
      .featureSize = layout->wordCount == 0x4000 ? 64u : 72u,
      .inputSize = layout->wordCount == 0x4000 ? 64u : 16u,
  };
  return std::optional<Session>{std::in_place, std::make_unique<VirtualMouse>(std::move(flash), identity), chip->configurationPage};
}

// Every wired family that WorkShop accepts reads its settings through the shared code. CPI values
// are known for the BC3332-A sensor, which the A70 uses; other sensors report unknown values.
TEST(FirmwareFamilies, ReadsTheFactorySettingsOfEveryWiredImage) {
  usize checked = 0;
  // The edit runs once per sensor and factory table.
  std::set<std::vector<u16>> editedTables;
  for (const auto& image : firmwareImages()) {
    auto session = familySession(image);
    if (!session) {
      continue;
    }
    ++checked;
    SCOPED_TRACE(image.path.filename().string());
    auto& [mouse, device, profile] = *session;
    const auto cpi = device->readSavedCpiProfile(*profile, {});
    EXPECT_EQ(cpi.source, CpiProfileSource::factory);
    for (const auto& preset : cpi.factory.presets) {
      EXPECT_TRUE(preset.cpi) << std::format("words {:04x} {:04x} {:04x}", preset.xWord, preset.yWord, preset.code);
    }
    EXPECT_GE(cpi.maxCpi, profile->cpiSensor.maxCpi);
    EXPECT_NO_THROW(static_cast<void>(device->readSavedKeyResponse(*profile, {})));
    EXPECT_NO_THROW(static_cast<void>(device->readLighting(*profile, {})));
    EXPECT_NO_THROW(static_cast<void>(device->readButtonAssignments(*profile, std::nullopt, {})));
    EXPECT_NO_THROW(device->saveBrightness(*profile, 1, {}));
    EXPECT_EQ(mouse->word(mouse->brightnessWord()), 1u);

    std::vector<u16> table{profile->cpiSensor.workshopId};
    for (const auto& preset : cpi.factory.presets) {
      table.insert(table.end(), {preset.xWord, preset.yWord, preset.code});
    }
    if (!editedTables.insert(table).second) {
      continue;
    }
    // The first CPI edit creates the custom record in the sensor's encoding.
    ASSERT_NO_THROW(device->saveCpiPreset(*profile, 0, CpiAxes{.x = 1600, .y = 1600}, {}));
    const auto edited = device->readSavedCpiProfile(*profile, {});
    ASSERT_EQ(edited.source, CpiProfileSource::custom);
    EXPECT_EQ(edited.custom->presets[0].cpi, (CpiAxes{.x = 1600, .y = 1600}));
    for (usize index = 1; index < cpi.factory.presets.size(); ++index) {
      EXPECT_EQ(edited.custom->presets[index].cpi, cpi.factory.presets[index].cpi) << "preset " << index + 1;
    }
  }
  // All 252 images but the four of family 02dc, which WorkShop's family check does not accept.
  EXPECT_EQ(checked, 248u);
}

// OpenBlood rebuilds a button record in WorkShop's layout. Applied to WorkShop's default records, which
// store three or seven profiles and effects of up to 15 separate LEDs, that changes nothing.
TEST(FirmwareFamilies, RebuildsTheDefaultButtonRecordsUnchanged) {
  std::set<std::string> records;
  for (const auto& profile : bundledDeviceCatalog().profiles()) {
    for (const auto& layout : profile.flashLayouts) {
      if (!layout.defaultButtonProfile) {
        continue;
      }
      records.insert(*layout.defaultButtonProfile);
      SCOPED_TRACE(profile.id + " " + *layout.defaultButtonProfile);
      const auto record = bundledDefaultButtonProfile(layout);
      EXPECT_TRUE(std::ranges::equal(normalizeButtonProfile(record), record));
      // The write erases whole blocks, which have to stay clear of the firmware's command table.
      EXPECT_LE(buttonProfileWriteSize(record.size()), buttonProfileCapacityWords(layout) * kFlashWordSize);
      EXPECT_TRUE(storedButtonProfiles(record) == 3u || storedButtonProfiles(record) == 7u);
      EXPECT_NO_THROW(requireButtonProfileMode(record, layout.format));
    }
  }
  EXPECT_EQ(records.size(), 16u);
}

// A mouse on its factory record gets WorkShop's default record with the first button edit.
TEST(FirmwareFamilies, SavesButtonsFromFactorySettings) {
  std::set<std::pair<std::string, u16>> saved;
  for (const auto& image : firmwareImages()) {
    auto session = familySession(image);
    if (!session) {
      continue;
    }
    SCOPED_TRACE(image.path.filename().string());
    auto& [mouse, device, profile] = *session;
    const auto& layout = *profile->findFlashLayout(image.usage & 0xfffc, image.usage, image.version);
    const bool click = layout.format == FlashFormat::clickProgramming;
    if (click) {
      EXPECT_NO_THROW(static_cast<void>(device->readClickProgramming(*profile, {})));
    }
    if (!layout.defaultButtonProfile || !saved.emplace(*layout.defaultButtonProfile, layout.wordCount).second) {
      continue;
    }
    ASSERT_NO_THROW(device->saveButtonAssignment(*profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {}));
    ASSERT_NO_THROW(device->saveKeyResponse(*profile, 7, {}));
    ASSERT_NO_THROW(device->saveLightingEffect(*profile, LightingEffect::constant, {}));
    const auto assignments = device->readButtonAssignments(*profile, 0, {});
    EXPECT_TRUE(assignments.customProfile);
    EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
    EXPECT_EQ(device->readSavedKeyResponse(*profile, {}).milliseconds, 7);
    EXPECT_EQ(device->readLighting(*profile, {}).savedEffect, LightingEffect::constant);
    if (click) {
      ASSERT_NO_THROW(device->saveClickProgramming(*profile, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::tripleHit}, {}));
      const auto programming = device->readClickProgramming(*profile, {});
      ASSERT_TRUE(programming.custom);
      EXPECT_EQ(programming.custom->assignments[0], ClickPreset::tripleHit);
    }

    // A reset disables the record. Mice with separate LEDs get WorkShop's default record instead, since
    // the saved record can have overwritten the factory LED effects.
    const bool ledEffects = hasLedEffects(bundledDefaultButtonProfile(layout));
    EXPECT_EQ(ledEffects, layout.defaultButtonProfile->contains("leds") || layout.defaultButtonProfile->contains("s93r"));
    ASSERT_NO_THROW(device->resetSettings(*profile, {}));
    EXPECT_TRUE(mouse->restarted);
    EXPECT_NE(mouse->word(layout.cpi.custom), kFlashProfileMarker);
    EXPECT_EQ(mouse->word(layout.buttons.custom), ledEffects ? kFlashProfileMarker : 0u);
    const auto reset = device->readButtonAssignments(*profile, 0, {});
    EXPECT_EQ(reset.customProfile, ledEffects);
    EXPECT_EQ(reset.inputs[std::to_underlying(ButtonInput::back)].action, "Mouse back");
  }
}

// The custom button record in the memory of the mouse, enabled or not.
std::vector<std::byte> savedButtonRecord(const VirtualMouse& mouse, const FlashLayout& layout) {
  ButtonProfileHeader header{};
  const auto read = [&](const std::span<std::byte> bytes) {
    for (usize index = 0; index < bytes.size() / kFlashWordSize; ++index) {
      storeLittleEndianWord(bytes, index * kFlashWordSize, mouse.word(static_cast<u16>(layout.buttons.custom + index)));
    }
  };
  read(header);
  std::vector<std::byte> record(buttonProfileSize(header, true));
  read(record);
  return record;
}

void storeButtonRecord(VirtualMouse& mouse, const FlashLayout& layout, const std::span<const std::byte> record) {
  for (usize index = 0; index < record.size() / kFlashWordSize; ++index) {
    mouse.storeWord(static_cast<u16>(layout.buttons.custom + index), littleEndianWord(record, index * kFlashWordSize));
  }
}

// WorkShop's click presets and Triple Fire stop key presses until the mouse restarts. No save and no reset
// may put them into the mouse, neither from the default record nor from a record that WorkShop left there.
TEST(FirmwareFamilies, NeverSavesASequenceThatStopsKeyPresses) {
  using Edit = std::function<void(const HidDevice&, const DeviceProfile&)>;
  const std::array<std::pair<std::string_view, Edit>, 6> edits{{
      {"button", [](const auto& device, const auto& profile) { device.saveButtonAssignment(profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {}); }},
      {"key response", [](const auto& device, const auto& profile) { device.saveKeyResponse(profile, 7, {}); }},
      {"effect", [](const auto& device, const auto& profile) { device.saveLightingEffect(profile, LightingEffect::constant, {}); }},
      {"palette", [](const auto& device, const auto& profile) { device.saveLightingPalette(profile, LightingPalette{}, {}); }},
      {"swap", [](const auto& device, const auto& profile) { device.saveClickProgramming(profile, ClickSwapChange{true}, {}); }},
      {"preset", [](const auto& device, const auto& profile) { device.saveClickProgramming(profile, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::rightClick}, {}); }},
  }};
  std::set<std::string> records;
  for (const auto& image : firmwareImages()) {
    const auto probe = familySession(image);
    if (!probe) {
      continue;
    }
    const auto& layout = *probe->profile->findFlashLayout(image.usage & 0xfffc, image.usage, image.version);
    if (layout.format != FlashFormat::clickProgramming || !layout.defaultButtonProfile || !records.insert(*layout.defaultButtonProfile).second) {
      continue;
    }
    const auto defaults = bundledDefaultButtonProfile(layout);
    EXPECT_EQ(keyLockWords(defaults), 8u);
    for (const bool workshopRecord : {false, true}) {
      for (const auto& [name, edit] : edits) {
        if (name == "palette" && storedButtonProfiles(defaults) != kLightingPaletteSize) {
          continue;
        }
        SCOPED_TRACE(std::format("{} {} {}", image.path.filename().string(), workshopRecord ? "WorkShop record" : "factory", name));
        auto session = familySession(image);
        ASSERT_TRUE(session);
        auto& [mouse, device, profile] = *session;
        if (workshopRecord) {
          storeButtonRecord(*mouse, layout, defaults);
          EXPECT_EQ(device->readClickProgramming(*profile, {}).custom->keyLocks, (ClickKeyLocks{true, true}));
          // A reset leaves WorkShop's record disabled, or replaces it on a mouse with separate LEDs.
          auto untouched = familySession(image);
          storeButtonRecord(*untouched->mouse, layout, defaults);
          ASSERT_NO_THROW(untouched->device->resetSettings(*untouched->profile, {}));
          const auto reset = savedButtonRecord(*untouched->mouse, layout);
          EXPECT_EQ(littleEndianWord(reset, 0) == kFlashProfileMarker, hasLedEffects(defaults));
          EXPECT_EQ(keyLockWords(reset), hasLedEffects(defaults) ? 0u : 8u);
        }
        ASSERT_NO_THROW(edit(*device, *profile));
        EXPECT_EQ(keyLockWords(savedButtonRecord(*mouse, layout)), 0u);
        // The rebuilt record has its tables elsewhere, and WorkShop sends 07 0c after every upload.
        EXPECT_FALSE(mouse->applies.empty());
        const auto clicks = device->readClickProgramming(*profile, {});
        ASSERT_TRUE(clicks.custom);
        EXPECT_EQ(clicks.custom->assignments, (ClickAssignments{name == "preset" ? ClickPreset::rightClick : ClickPreset::doubleHit, ClickPreset::tripleHit}));
        EXPECT_EQ(clicks.custom->keyLocks, ClickKeyLocks{});
        ASSERT_NO_THROW(device->resetSettings(*profile, {}));
        EXPECT_EQ(keyLockWords(savedButtonRecord(*mouse, layout)), 0u);
        // A second reset has nothing to write.
        const auto writes = mouse->profileWrites.size();
        ASSERT_NO_THROW(device->resetSettings(*profile, {}));
        EXPECT_EQ(mouse->profileWrites.size(), writes);
      }
    }
  }
  EXPECT_EQ(records.size(), 9u);
}

// The apps replace these sequences when they open a mouse. That must not touch any other record.
TEST(FirmwareFamilies, RepairsOnlyRecordsThatStopKeyPresses) {
  std::set<std::string> records;
  for (const auto& image : firmwareImages()) {
    auto session = familySession(image);
    if (!session) {
      continue;
    }
    auto& [mouse, device, profile] = *session;
    const auto& layout = *profile->findFlashLayout(image.usage & 0xfffc, image.usage, image.version);
    if (!layout.defaultButtonProfile || !records.insert(*layout.defaultButtonProfile).second) {
      continue;
    }
    SCOPED_TRACE(image.path.filename().string());
    const bool click = layout.format == FlashFormat::clickProgramming;
    const auto defaults = bundledDefaultButtonProfile(layout);
    EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));

    // WorkShop's record with settings of the user.
    auto workshop = makeButtonAssignmentRecord(defaults, 0, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, layout.format);
    workshop = makeKeyResponseRecord(makeLightingEffectRecord(workshop, LightingEffect::breathing), 7);
    // A reset leaves a record in the memory that the mouse does not use.
    auto disabled = workshop;
    storeLittleEndianWord(disabled, 0, 0);
    storeButtonRecord(*mouse, layout, disabled);
    EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));
    storeButtonRecord(*mouse, layout, workshop);
    const auto before = device->readButtonAssignments(*profile, 0, {});
    EXPECT_TRUE(mouse->profileWrites.empty());

    EXPECT_EQ(device->replaceKeyLocks(*profile, {}), click);
    EXPECT_EQ(mouse->profileWrites.empty(), !click);
    const auto repaired = savedButtonRecord(*mouse, layout);
    EXPECT_EQ(keyLockWords(repaired), 0u);
    EXPECT_NO_THROW(verifyCustomButtonProfile(repaired));
    const auto after = device->readButtonAssignments(*profile, 0, {});
    for (usize input = 0; input < before.inputs.size(); ++input) {
      EXPECT_EQ(after.inputs[input].action, before.inputs[input].action) << kButtonInputNames[input];
    }
    EXPECT_EQ(after.inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
    EXPECT_EQ(device->readSavedKeyResponse(*profile, {}).milliseconds, 7);
    EXPECT_EQ(device->readLighting(*profile, {}).savedEffect, LightingEffect::breathing);
    if (click) {
      EXPECT_EQ(device->readClickProgramming(*profile, {}).custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
    }

    // Opening the mouse again writes nothing.
    const auto writes = mouse->profileWrites.size();
    EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));
    ASSERT_NO_THROW(device->saveKeyResponse(*profile, 3, {}));
    const auto saved = mouse->profileWrites.size();
    EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));
    EXPECT_EQ(mouse->profileWrites.size(), saved);
    EXPECT_GT(saved, writes);
  }
  EXPECT_EQ(records.size(), 16u);
}

// The mouse uses its factory record until the last report of a save. One lost report must not leave it there.
TEST(HidDevice, RepeatsAButtonSaveThatFails) {
  // Repairs WorkShop's record while the numbered reports, counted from the start of the write, get lost.
  const auto repair = [](const std::function<bool(usize)>& lost) {
    Session click(FlashFormat::clickProgramming);
    const auto& layout = *std::ranges::find(click.profile->flashLayouts, FlashFormat::clickProgramming, &FlashLayout::format);
    storeButtonRecord(*click.mouse, layout, bundledDefaultButtonProfile(layout));
    usize report = 0;
    bool writing = false;
    click.mouse->beforeReport = [&](const std::span<const std::byte> bytes) {
      writing = writing || (bytes[1] == kProfileWriteMode && bytes[kProfileWriteModeOffset] == std::byte{1});
      if (writing && lost(report++)) {
        throw HidError("The report did not reach the mouse.");
      }
    };
    std::string message;
    try {
      EXPECT_TRUE(click.device->replaceKeyLocks(*click.profile, {}));
      click.mouse->beforeReport = {};
      EXPECT_EQ(keyLockWords(savedButtonRecord(*click.mouse, layout)), 0u);
      EXPECT_EQ(click.device->readClickProgramming(*click.profile, {}).custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
    } catch (const DeviceError& error) {
      message = error.message();
    }
    return std::pair{message, click.mouse->word(kA70CustomButtonWord)};
  };
  // More reports than the write and its verification have together.
  constexpr usize kReports = 200;
  for (usize report = 0; report < kReports; ++report) {
    const auto [message, marker] = repair([&](const usize index) { return index == report; });
    EXPECT_EQ(marker, kFlashProfileMarker) << report;
    EXPECT_EQ(message, "") << report;
  }

  // A mouse that is unplugged during the write is on its factory record. The first chunk erases the record.
  usize complete = 2;
  for (; complete < kReports; ++complete) {
    const auto [message, marker] = repair([&](const usize index) { return index >= complete; });
    if (marker == kFlashProfileMarker) {
      break;
    }
    EXPECT_EQ(marker, kDeferredProfileMarker);
    EXPECT_TRUE(message.starts_with("The button profile was not saved completely")) << message;
  }
  ASSERT_LT(complete, kReports);
  EXPECT_GT(complete, 20u);
  // A complete record is not erased again, whichever later report is lost before the mouse is unplugged.
  for (usize report = complete; report < kReports; ++report) {
    for (const auto later : std::array<usize, 5>{1, 2, 5, 12, 40}) {
      const auto [message, marker] = repair([&](const usize index) { return index == report || index >= report + later; });
      EXPECT_EQ(marker, kFlashProfileMarker) << report << " " << later << " " << message;
    }
  }
}

// A record with an invalid checksum or in an unknown layout is not repaired.
TEST(HidDevice, LeavesUnreadableRecordsToTheUser) {
  Session click(FlashFormat::clickProgramming);
  const auto& layout = *std::ranges::find(click.profile->flashLayouts, FlashFormat::clickProgramming, &FlashLayout::format);
  const auto defaults = bundledDefaultButtonProfile(layout);
  std::vector<std::byte> record(defaults.begin(), defaults.end());
  storeLittleEndianWord(record, kProfileChecksumWord * kFlashWordSize, 0);
  storeButtonRecord(*click.mouse, layout, record);
  EXPECT_THROW(static_cast<void>(click.device->replaceKeyLocks(*click.profile, {})), DeviceError);
  storeLittleEndianWord(record, kButtonDirectoryWord * kFlashWordSize, 0x3ff0);
  updateProfileChecksums(record);
  storeButtonRecord(*click.mouse, layout, record);
  EXPECT_FALSE(click.device->replaceKeyLocks(*click.profile, {}));
  EXPECT_TRUE(click.mouse->profileWrites.empty());

  // The mouse also uses a record whose save stopped between the markers.
  std::ranges::copy(defaults, record.begin());
  storeLittleEndianWord(record, kFlashWordSize, kDeferredProfileMarker);
  Session stopped(FlashFormat::clickProgramming);
  storeButtonRecord(*stopped.mouse, layout, record);
  EXPECT_TRUE(stopped.device->replaceKeyLocks(*stopped.profile, {}));
  EXPECT_EQ(keyLockWords(savedButtonRecord(*stopped.mouse, layout)), 0u);
  EXPECT_EQ(stopped.mouse->word(kA70CustomButtonWord + 1), kFlashProfileMarker);

  // A client that has left stops the repair before the first write.
  storeButtonRecord(*click.mouse, layout, defaults);
  EXPECT_THROW(static_cast<void>(click.device->replaceKeyLocks(*click.profile, [] { return true; })), DeviceError);
  EXPECT_TRUE(click.mouse->profileWrites.empty());
}

std::optional<Session> familySession(const std::string_view name) {
  const auto images = firmwareImages();
  const auto image = std::ranges::find_if(images, [&](const FirmwareImage& each) { return each.path.filename().string().starts_with(name); });
  return image == images.end() ? std::nullopt : familySession(*image);
}

// WorkShop's Triple Fire can be on any button, in both programming modes.
TEST(FirmwareFamilies, ReplacesWorkShopsTripleFireWithTheNextSave) {
  for (const auto& [name, format] : {std::pair{"A60cir_P3332A_4EC_0", FlashFormat::keyProgramming}, {"A60cir_P3332A_4EC_2", FlashFormat::clickProgramming}}) {
    SCOPED_TRACE(name);
    auto session = familySession(name);
    ASSERT_TRUE(session);
    auto& [mouse, device, profile] = *session;
    const auto& layout = *std::ranges::find(profile->flashLayouts, format, &FlashLayout::format);
    const auto defaults = bundledDefaultButtonProfile(layout);
    std::vector<std::byte> record(defaults.begin(), defaults.end());
    const auto reference = storeButtonProfileSequence(record, kWorkShopTripleFireWords);
    const usize table = littleEndianWord(record, (littleEndianWord(record, kButtonDirectoryWord * kFlashWordSize) & kButtonPointerMask) * kFlashWordSize) & kButtonPointerMask;
    storeLittleEndianWord(record, (table + 4) * kFlashWordSize, reference);
    storeLittleEndianWord(record, (table + 5) * kFlashWordSize, kButtonNoAction);
    updateProfileChecksums(record);
    const auto middle = [&] { return device->readButtonAssignments(*profile, 0, {}).inputs[std::to_underlying(ButtonInput::middle)].action; };
    for (const bool repair : {false, true}) {
      storeButtonRecord(*mouse, layout, record);
      ASSERT_EQ(middle(), "Triple Fire");
      EXPECT_GE(keyLockWords(savedButtonRecord(*mouse, layout)), 2u);
      if (repair) {
        EXPECT_TRUE(device->replaceKeyLocks(*profile, {}));
      } else {
        ASSERT_NO_THROW(device->saveKeyResponse(*profile, 7, {}));
      }
      EXPECT_EQ(middle(), "Triple Fire");
      EXPECT_EQ(keyLockWords(savedButtonRecord(*mouse, layout)), 0u);
      EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));
    }
  }
}

// The factory record lets the mouse select seven profiles, and WorkShop's default record of this family
// stores three. A profile that is still selected would make the buttons read past the directory.
TEST(FirmwareFamilies, ReturnsToTheFirstProfileBeforeTheFirstSave) {
  for (const auto* name : {"Fc_A3050_034_0", "Fc_A3050_034_3"}) {
    for (const int edit : {0, 1, 2, 3}) {
      SCOPED_TRACE(std::format("{} {}", name, edit));
      auto session = familySession(name);
      ASSERT_TRUE(session);
      auto& [mouse, device, profile] = *session;
      mouse->liveTable = std::byte{4};
      // Without a selected profile above the new record's last one, the profile button could still reach it.
      if (edit == 3) {
        mouse->liveTable = std::byte{0};
      }
      if (edit == 0) {
        ASSERT_NO_THROW(device->saveKeyResponse(*profile, 7, {}));
      } else if (edit == 1 || edit == 3) {
        ASSERT_NO_THROW(device->saveLightingEffect(*profile, LightingEffect::constant, {}));
      } else {
        ASSERT_NO_THROW(device->saveButtonAssignment(*profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {}));
        EXPECT_EQ(device->readButtonAssignments(*profile, 0, {}).inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
      }
      EXPECT_EQ(mouse->liveTable, std::byte{0});
      ASSERT_FALSE(mouse->applies.empty());
      EXPECT_EQ(mouse->applies.back()[kApplyButtonTableLimitOffset], std::byte{2});
    }
  }
}

TEST(FirmwareFamilies, SelectsProfileOneOnFactorySettings) {
  auto session = familySession("V_A3050_238_0");
  ASSERT_TRUE(session);
  auto& [mouse, device, profile] = *session;
  mouse->liveTable = std::byte{1};
  ASSERT_NO_THROW(device->selectButtonProfile(*profile, 0, {}));
  EXPECT_EQ(mouse->liveTable, std::byte{0});
  EXPECT_THROW(device->selectButtonProfile(*profile, 1, {}), DeviceError);
}

// A save that stopped before the second marker leaves a complete record that the mouse uses.
TEST(FirmwareFamilies, KeepsTheAssignmentsOfASaveThatStoppedBetweenTheMarkers) {
  auto session = familySession("V_A3050_238_0");
  ASSERT_TRUE(session);
  auto& [mouse, device, profile] = *session;
  const u16 custom = profile->flashLayouts.front().buttons.custom;
  device->saveButtonAssignment(*profile, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, {});
  mouse->storeWord(static_cast<u16>(custom + 1), kDeferredProfileMarker);
  EXPECT_EQ(device->readButtonAssignments(*profile, 0, {}).inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
  ASSERT_NO_THROW(device->saveKeyResponse(*profile, 7, {}));
  EXPECT_EQ(device->readButtonAssignments(*profile, 0, {}).inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
  EXPECT_EQ(mouse->word(static_cast<u16>(custom + 1)), kFlashProfileMarker);
}

// OpenBlood 1.2.2 cleared only the first marker, also on mice whose record had overwritten the factory
// LED effects.
TEST(FirmwareFamilies, RestoresTheLedEffectsAfterAnEarlierReset) {
  auto session = familySession("J95S_P3332S_4E0_0");
  ASSERT_TRUE(session);
  auto& [mouse, device, profile] = *session;
  const u16 custom = profile->flashLayouts.front().buttons.custom;
  ASSERT_NO_THROW(device->resetSettings(*profile, {}));
  EXPECT_NE(mouse->word(custom), kFlashProfileMarker);  // Nothing was saved yet, so the factory effects are intact.
  device->saveKeyResponse(*profile, 7, {});
  mouse->storeWord(custom, 0);
  ASSERT_NO_THROW(device->resetSettings(*profile, {}));
  EXPECT_EQ(mouse->word(custom), kFlashProfileMarker);
  EXPECT_EQ(device->readSavedKeyResponse(*profile, {}).milliseconds, 0);
}

// The factory firmware has code at the addresses of both records. On seven families with separate LEDs, the
// factory effects follow it.
TEST(FirmwareFamilies, ResetsAnUntouchedMouseWithoutAWrite) {
  for (const auto& image : firmwareImages()) {
    SCOPED_TRACE(image.path.filename().string());
    auto session = familySession(image);
    if (!session) {
      continue;
    }
    auto& [mouse, device, profile] = *session;
    const auto wordCount = static_cast<u16>(profile->flashLayouts.front().wordCount);
    const auto contents = [&] { return std::views::iota(u16{0}, wordCount) | std::views::transform([&](const u16 address) { return mouse->word(address); }) | std::ranges::to<std::vector>(); };
    const auto before = contents();
    ASSERT_NO_THROW(device->resetSettings(*profile, {}));
    EXPECT_TRUE(mouse->restarted);
    EXPECT_EQ(contents(), before);
  }
}

// A CPI edit alone leaves the factory LED effects intact, so the reset only removes the CPI record.
TEST(FirmwareFamilies, ResetsOnlyTheCpiRecordWithoutAButtonRecord) {
  for (const auto* name : {"S95ProRcir_P3389_2B8_0", "P91ProRcir_P3389_4A4_3", "SP80cir_P3389_4BC_0"}) {
    SCOPED_TRACE(name);
    auto session = familySession(name);
    ASSERT_TRUE(session);
    auto& [mouse, device, profile] = *session;
    const auto& layout = profile->flashLayouts.front();
    const auto code = mouse->word(layout.buttons.custom);
    ASSERT_NO_THROW(device->saveCpiPreset(*profile, 0, CpiAxes{.x = 800, .y = 800}, {}));
    ASSERT_EQ(mouse->word(layout.cpi.custom), kFlashProfileMarker);
    ASSERT_NO_THROW(device->resetSettings(*profile, {}));
    EXPECT_EQ(mouse->word(layout.cpi.custom), 0u);
    EXPECT_EQ(mouse->word(layout.buttons.custom), code);
  }
}

std::vector<std::byte> externalFlashRecord(const std::string_view mode) {
  std::ifstream file(std::format("{}/external-flash-{}-record.bin", OPEN_BLOOD_EXTERNAL_FLASH_RECORDS, mode), std::ios::binary);
  const std::vector<char> contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const auto bytes = std::as_bytes(std::span{contents});
  return {bytes.begin(), bytes.end()};
}

// WorkShop keeps the key sequences and LED effects of the S95Pro in an external flash chip. OpenBlood
// edits a record that WorkShop created and does not write that chip. In Left Click Programming, the
// sequences there stop key presses, so OpenBlood stores its own ones inside the record.
TEST(FirmwareFamilies, EditsAWorkShopRecordWithExternalFlash) {
  for (const auto& [mode, image] : {std::pair{"key", "S95ProRcir_P3389_2B8_0"}, {"click", "S95ProRcir_P3389_2B8_3"}}) {
    SCOPED_TRACE(mode);
    const auto record = externalFlashRecord(mode);
    ASSERT_TRUE(usesExternalFlash(record));
    // Only the checksums differ, since WorkShop's cover the external flash as well.
    const auto rebuilt = normalizeButtonProfile(record);
    ASSERT_EQ(rebuilt.size(), record.size());
    EXPECT_TRUE(std::ranges::equal(std::span{rebuilt}.subspan(kProfileDataWord * kFlashWordSize), std::span{record}.subspan(kProfileDataWord * kFlashWordSize)));
    auto session = familySession(image);
    ASSERT_TRUE(session);
    auto& [mouse, device, profile] = *session;
    const auto tab = ButtonAction{ButtonActionKind::keyboard, 0x2b};
    // Without WorkShop's record there is nothing to edit.
    EXPECT_THROW(device->saveButtonAssignment(*profile, ButtonInput::back, tab, {}), DeviceError);
    EXPECT_TRUE(mouse->profileWrites.empty());

    const u16 custom = profile->flashLayouts.front().buttons.custom;
    for (usize index = 0; index < record.size() / kFlashWordSize; ++index) {
      mouse->storeWord(static_cast<u16>(custom + index), littleEndianWord(record, index * kFlashWordSize));
    }
    EXPECT_NO_THROW(static_cast<void>(device->readLighting(*profile, {})));
    const bool click = std::string_view{mode} == "click";
    if (click) {
      const auto clicks = device->readClickProgramming(*profile, {});
      ASSERT_TRUE(clicks.custom);
      EXPECT_EQ(clicks.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
      EXPECT_EQ(clicks.custom->keyLocks, (ClickKeyLocks{true, true}));
    }
    auto opened = familySession(image);
    storeButtonRecord(*opened->mouse, opened->profile->flashLayouts.front(), record);
    EXPECT_EQ(opened->device->replaceKeyLocks(*opened->profile, {}), click);
    EXPECT_EQ(opened->mouse->profileWrites.empty(), !click);
    EXPECT_EQ(keyLockWords(savedButtonRecord(*opened->mouse, opened->profile->flashLayouts.front())), 0u);
    EXPECT_FALSE(opened->device->replaceKeyLocks(*opened->profile, {}));
    ASSERT_NO_THROW(device->saveButtonAssignment(*profile, ButtonInput::back, tab, {}));
    ASSERT_NO_THROW(device->saveButtonAssignment(*profile, ButtonInput::scrollUp, tab, {}));
    ASSERT_NO_THROW(device->saveKeyResponse(*profile, 7, {}));
    ASSERT_NO_THROW(device->saveLightingEffect(*profile, LightingEffect::constant, {}));
    const auto assignments = device->readButtonAssignments(*profile, 0, {});
    EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::back)].keyboardUsage, 0x2b);
    EXPECT_EQ(assignments.inputs[std::to_underlying(ButtonInput::scrollUp)].keyboardUsage, 0x2b);
    EXPECT_EQ(device->readSavedKeyResponse(*profile, {}).milliseconds, 7);

    // Of the references to the chip, the ones to sequences that stop key presses are gone: three click modes
    // and the extra button with Triple Fire.
    const auto externalReferences = [](const std::span<const std::byte> bytes) {
      const auto at = [&](const usize index) { return littleEndianWord(bytes, index * kFlashWordSize); };
      const usize table = at(at(kButtonDirectoryWord) & kButtonPointerMask) & kButtonPointerMask;
      usize modes = 0;
      for (usize index = 0; index < kReferenceWords; ++index) {
        modes += (at((at(kFirstButtonTablePointerWord) & kButtonPointerMask) + index) & 0xf000) == kExternalSequenceFlag ? 1u : 0u;
      }
      return std::pair{modes, (at(table + 12) & 0xf000) == kExternalSequenceFlag};
    };
    const auto saved = savedButtonRecord(*mouse, profile->flashLayouts.front());
    EXPECT_EQ(externalReferences(record), (std::pair{usize{3}, true}));
    EXPECT_EQ(externalReferences(saved), click ? (std::pair{usize{0}, false}) : (std::pair{usize{3}, true}));
    if (click) {
      EXPECT_EQ(keyLockWords(saved), 0u);
      const auto clicks = device->readClickProgramming(*profile, {});
      ASSERT_TRUE(clicks.custom);
      EXPECT_EQ(clicks.custom->assignments, (ClickAssignments{ClickPreset::doubleHit, ClickPreset::tripleHit}));
      EXPECT_EQ(clicks.custom->keyLocks, ClickKeyLocks{});
    }

    // The table of external sequences and the five effect addresses are the ones that WorkShop wrote.
    const auto word = [&](const usize index) { return mouse->word(static_cast<u16>(custom + index)); };
    const auto original = [&](const usize index) { return littleEndianWord(record, index * kFlashWordSize); };
    const usize count = original(kExternalSequenceCountWord);
    ASSERT_EQ(word(kExternalSequenceCountWord), count);
    for (usize index = 0; index < 2 * count; ++index) {
      EXPECT_EQ(word(word(kExternalSequenceTableWord) + index), original(original(kExternalSequenceTableWord) + index));
    }
    for (usize index = 0; index < kButtonProfileEndWords; ++index) {
      EXPECT_EQ(word(word(kButtonProfileLastSectionWord) + index), original(original(kButtonProfileLastSectionWord) + index));
    }

    // A reset would leave the LEDs dark, so it is refused before anything is written.
    const auto writes = mouse->profileWrites.size();
    EXPECT_THROW(device->resetSettings(*profile, {}), DeviceError);
    EXPECT_EQ(mouse->profileWrites.size(), writes);
    EXPECT_FALSE(mouse->restarted);
  }
}

// A combo of the user can have the length of a preset, so other contents of the chip are left alone.
TEST(FirmwareFamilies, LeavesUnknownSequencesInTheExternalFlashAlone) {
  auto record = externalFlashRecord("click");
  const auto word = [](const std::span<const std::byte> bytes, const usize index) { return littleEndianWord(bytes, index * kFlashWordSize); };
  storeLittleEndianWord(record, kProfileChecksumWord * kFlashWordSize, static_cast<u16>(word(record, kProfileChecksumWord) + 1));
  auto session = familySession("S95ProRcir_P3389_2B8_3");
  ASSERT_TRUE(session);
  auto& [mouse, device, profile] = *session;
  const auto& layout = profile->flashLayouts.front();
  storeButtonRecord(*mouse, layout, record);
  const auto presets = [&] { return device->readClickProgramming(*profile, {}).custom->assignments; };
  EXPECT_EQ(presets(), (ClickAssignments{ClickPreset::unknown, ClickPreset::unknown}));
  EXPECT_FALSE(device->replaceKeyLocks(*profile, {}));
  EXPECT_TRUE(mouse->profileWrites.empty());
  ASSERT_NO_THROW(device->saveLightingEffect(*profile, LightingEffect::constant, {}));
  EXPECT_EQ(presets(), (ClickAssignments{ClickPreset::unknown, ClickPreset::unknown}));
  const auto saved = savedButtonRecord(*mouse, layout);
  const usize references = word(record, kFirstButtonTablePointerWord) & kButtonPointerMask;
  const usize savedReferences = word(saved, kFirstButtonTablePointerWord) & kButtonPointerMask;
  for (usize index = 0; index < kReferenceWords; ++index) {
    EXPECT_EQ(word(saved, savedReferences + index), word(record, references + index)) << index;
  }
  // Choosing a preset stores it inside the record.
  ASSERT_NO_THROW(device->saveClickProgramming(*profile, ClickPresetChange{.modeIndex = 0, .preset = ClickPreset::doubleHit}, {}));
  EXPECT_EQ(presets(), (ClickAssignments{ClickPreset::doubleHit, ClickPreset::unknown}));
}

// 07 04 makes the firmware of the mice with separate LEDs rewrite a block of its memory.
TEST(FirmwareFamilies, ShowsAHostColorOnlyWithoutAMemoryWrite) {
  for (const auto& [name, allowed] : {std::pair{"A60cir_P3332A_4EC_0", true}, {"Acir2_P3332A_0B8_0", true}, {"J95S_P3332S_4E0_0", false}, {"S95ProRcir_P3389_2B8_0", false}}) {
    SCOPED_TRACE(name);
    auto session = familySession(name);
    ASSERT_TRUE(session);
    auto& [mouse, device, profile] = *session;
    if (allowed) {
      EXPECT_NO_THROW(device->applyLightingColor(*profile, LightingColor{.red = 255, .green = 0, .blue = 0}, {}));
      EXPECT_NO_THROW(device->resetLightingColor(*profile, {}));
    } else {
      EXPECT_THROW(device->applyLightingColor(*profile, LightingColor{.red = 255, .green = 0, .blue = 0}, {}), DeviceError);
      EXPECT_THROW(device->resetLightingColor(*profile, {}), DeviceError);
      EXPECT_EQ(mouse->count(kSetLightingColorSource), 0u);
    }
  }
}

// The colors of a frame can look like the end of an LED effect.
TEST(FirmwareFamilies, KeepsLedEffectsWhoseColorsLookLikeAnEnd) {
  const auto* profile = bundledDeviceCatalog().resolve(0x09da, 0xff32, HidIdentity{0x04e0, 0x04e0, 0x0d});
  ASSERT_NE(profile, nullptr);
  const auto defaults = bundledDefaultButtonProfile(profile->flashLayouts.front());
  std::vector<std::byte> record(defaults.begin(), defaults.end());
  const usize end = littleEndianWord(record, kButtonProfileLastSectionWord * kFlashWordSize);
  const usize last = littleEndianWord(record, (end + 8) * kFlashWordSize);
  // 0001 0000, then a frame: 0003, its time, and the colors.
  ASSERT_EQ(littleEndianWord(record, (last + 2) * kFlashWordSize), 0x0003);
  for (usize index = 0; const auto color : std::array<u16, 3>{0x0004, 0x0000, 0xa4a4}) {
    storeLittleEndianWord(record, (last + 4 + index++) * kFlashWordSize, color);
  }
  updateProfileChecksums(record);
  EXPECT_EQ(normalizeButtonProfile(record), record);
  const auto edited = normalizeButtonProfile(makeButtonAssignmentRecord(record, 0, ButtonInput::back, {ButtonActionKind::keyboard, 0x2b}, FlashFormat::keyProgramming));
  const usize editedEnd = littleEndianWord(edited, kButtonProfileLastSectionWord * kFlashWordSize);
  const usize editedLast = littleEndianWord(edited, (editedEnd + 8) * kFlashWordSize);
  ASSERT_EQ(editedEnd - editedLast, end - last);
  EXPECT_TRUE(std::ranges::equal(
      std::span{edited}.subspan(editedLast * kFlashWordSize, (end - last) * kFlashWordSize),
      std::span{record}.subspan(last * kFlashWordSize, (end - last) * kFlashWordSize)));
}

// Answers the loader's requests and records the upload.
class VirtualLoader final : public HidReportTransport {
public:
  VirtualLoader(const std::array<std::byte, 2> hardware, const std::array<std::byte, kBootloaderMouseIdSize> mouseId)
      : hardware_(hardware), mouseId_(mouseId) {}

  [[nodiscard]] usize featureReportSize() const override { return kReportSize; }

  void sendFeature(const std::span<const std::byte> report) const override {
    ASSERT_EQ(report.size(), kReportSize);
    std::ranges::fill(reply_, std::byte{});
    std::ranges::copy(report.first(2), reply_.begin());
    if (report[1] == kBootloaderReadHardware) {
      std::ranges::copy(hardware_, reply_.begin() + kFlashHeaderSize);
    } else if (report[1] == kBootloaderReadMouseId) {
      std::ranges::copy(mouseId_, reply_.begin() + kFlashHeaderSize);
    } else {
      HidReport& sent = upload.emplace_back();
      std::ranges::copy(report.first<kReportSize>(), sent.begin());
    }
  }

  usize readFeature(const std::span<std::byte> report) const override {
    std::ranges::copy(reply_, report.begin());
    return reply_.size();
  }

  usize readInput(std::span<std::byte>, std::chrono::milliseconds) const override { return 0; }

  mutable std::vector<HidReport> upload;

private:
  std::array<std::byte, 2> hardware_;
  std::array<std::byte, kBootloaderMouseIdSize> mouseId_;
  mutable HidReport reply_{};
};

std::vector<HidReport> uploadToLoader(const std::string_view hardware, const std::string_view mouseId) {
  std::array<std::byte, 2> hardwareBytes{};
  std::array<std::byte, kBootloaderMouseIdSize> mouseIdBytes{};
  std::ranges::copy(hexBytes(hardware), hardwareBytes.begin());
  std::ranges::copy(hexBytes(mouseId), mouseIdBytes.begin());
  auto transport = std::make_unique<VirtualLoader>(hardwareBytes, mouseIdBytes);
  const auto& loader = *transport;
  const HidDevice device(std::move(transport), 0);
  EXPECT_FALSE(device.writeRecoveryFirmware(bundledRecoveryImage("a70", FlashFormat::keyProgramming), 0, {}));
  return loader.upload;
}

TEST(FirmwareRecovery, UploadsTheProductIdOfTheMouse) {
  const auto image = bundledRecoveryImage("a70", FlashFormat::keyProgramming);
  EXPECT_TRUE(std::ranges::equal(uploadToLoader("0f4a", "f38c6a50"), image.reports()));
  EXPECT_EQ(uploadToLoader("0f4a", "65eaa426"), image.reportsFor(0x72e7));
}

// WorkShop creates the ID when it first finds the mouse, so a mouse that never met it has none.
TEST(FirmwareRecovery, KeepsTheFactoryProductIdOfAMouseWithoutAnId) {
  const auto image = bundledRecoveryImage("a70", FlashFormat::keyProgramming);
  EXPECT_EQ(uploadToLoader("0f4a", "ffffffff"), image.reportsFor(0xfeec));
}

TEST(FirmwareRecovery, RefusesAnotherBootloaderHardware) {
  EXPECT_THROW(static_cast<void>(uploadToLoader("0f4b", "f38c6a50")), DeviceError);
  // An upload interrupted after its first erase leaves the value erased.
  EXPECT_FALSE(uploadToLoader("ffff", "f38c6a50").empty());
}

TEST(RecoveryRetries, KeepsGoingWhileTheUploadAdvances) {
  // The Linux guest trace: resets at reports 588 and 876, then again at the sector start 873.
  RecoveryRetries retries;
  EXPECT_TRUE(retries.allowAfter(0, 584));
  EXPECT_TRUE(retries.allowAfter(584, 872));
  EXPECT_TRUE(retries.allowAfter(872, 872));
  EXPECT_TRUE(retries.allowAfter(872, 872));
  EXPECT_TRUE(retries.allowAfter(872, 900));
}

TEST(RecoveryRetries, StopsAfterThreeAttemptsWithoutProgress) {
  RecoveryRetries retries;
  EXPECT_TRUE(retries.allowAfter(0, 0));
  EXPECT_TRUE(retries.allowAfter(0, 0));
  EXPECT_FALSE(retries.allowAfter(0, 0));
}

TEST(RecoveryRetries, LimitsTheAttempts) {
  RecoveryRetries retries;
  usize allowed = 0;
  for (usize report = 0; report < 200 && retries.allowAfter(report, report + 1); ++report) {
    ++allowed;
  }
  EXPECT_EQ(allowed, kRecoveryAttemptLimit - 1);
}

}  // namespace
}  // namespace ob
