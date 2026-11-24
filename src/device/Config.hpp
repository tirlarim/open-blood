#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <span>
#include <string_view>
#include <types/types.h>
#include <utility>

namespace ob {

struct FlashLayout {
  u16 configurationUsage;
  u8 firmwareVersion;
  u16 wordCount;
};

struct DeviceProfile {
  std::string_view modelName;
  u16 vendorId;
  u16 normalProductId;
  u16 bootloaderProductId;
  u16 configurationPage;
  u16 firmwareFamily;
  std::span<const u16> configurationUsages;
  FlashLayout flash;
};

inline constexpr std::array<u16, 3> kConfigurationUsages{0x04ec, 0x04ed, 0x04ef};
inline constexpr DeviceProfile kDeviceProfile{
    .modelName = "A70",
    .vendorId = 0x09da,
    .normalProductId = 0x5575,
    .bootloaderProductId = 0xd022,
    .configurationPage = 0xff32,
    .firmwareFamily = 0x04ec,
    .configurationUsages = kConfigurationUsages,
    .flash = {.configurationUsage = 0x04ec, .firmwareVersion = 0x13, .wordCount = 0x4000},
};
inline constexpr FlashLayout kA70ClickProgrammingFlash{
    .configurationUsage = 0x04ef,
    .firmwareVersion = 0x13,
    .wordCount = kDeviceProfile.flash.wordCount,
};

inline constexpr usize kReportSize = 64;
using HidReport = std::array<std::byte, kReportSize>;

inline constexpr std::byte kReportId{0x07};
inline constexpr std::byte kRestartDevice{0x00};
inline constexpr HidReport kA70EnterBootloaderReport{
    kReportId,
    std::byte{0x28},
    std::byte{0x01},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    std::byte{0x44},
    std::byte{0xf2},
};
inline constexpr auto kA70EnterBootloaderSettleTime = std::chrono::milliseconds{850};
inline constexpr auto kResetReconnectTimeout = std::chrono::seconds{5};
inline constexpr auto kResetReconnectInterval = std::chrono::milliseconds{100};
inline constexpr std::byte kReadDeviceInfo{0x1f};
inline constexpr std::byte kReadConfiguration{0x02};
inline constexpr std::byte kRequestLiveStatus{0x06};
inline constexpr std::byte kSetLiveStatusReporting{0x09};
inline constexpr std::byte kSaveSettings{0x0a};
inline constexpr std::byte kSetLiveCpiPreset{0x0d};
inline constexpr std::byte kBrightness{0x11};
inline constexpr std::byte kReloadLightingEffect{0x17};
inline constexpr usize kBrightnessWriteFlagOffset = 4;
inline constexpr std::byte kBrightnessWriteFlag{0x80};
inline constexpr usize kBrightnessLevelOffset = 8;
inline constexpr u8 kMaxBrightness = 3;
inline constexpr std::byte kSensorCalibration{0x13};
inline constexpr std::byte kSensorCalibrationMeasurement{0x12};
inline constexpr std::byte kSensorCalibrationMeasureFlag{0x80};
inline constexpr usize kSensorCalibrationMeasurementOffset = 9;
inline constexpr u8 kSensorCalibrationSampleFlag = 0x80;
inline constexpr u8 kSensorCalibrationSampleMask = 0x1f;
inline constexpr u8 kSensorCalibrationIdleSample = 0x1f;
inline constexpr usize kSensorCalibrationWriteFlagOffset = 4;
inline constexpr std::byte kSensorCalibrationWriteFlag{0x80};
inline constexpr usize kSensorCalibrationCodeOffset = 8;
inline constexpr u8 kSensorCalibrationManualFlag = 0x40;
inline constexpr u8 kSensorCalibrationLiveFlag = 0x80;
inline constexpr u8 kSensorCalibrationLevelMask = 0x0f;
inline constexpr u8 kMinSensorCalibrationLevel = 1;
inline constexpr u8 kMaxSensorCalibrationLevel = 16;
inline constexpr usize kCpiSelectionOffset = 8;
inline constexpr std::byte kLiveStatusReport{0x01};
inline constexpr std::byte kLiveButtonTableStatusFlagsMask{0x0f};
inline constexpr usize kLiveButtonOffset = 4;
inline constexpr usize kLiveStatusEnableOffset = 8;
inline constexpr usize kLiveCpiOverrideOffset = 6;
inline constexpr std::byte kLiveCpiOverrideFlag{0x80};
inline constexpr usize kLiveButtonTableOffset = 7;
inline constexpr std::byte kLiveButtonTableMask{0x07};
inline constexpr usize kLiveReportRateOffset = 11;
inline constexpr usize kLiveCpiPresetOffset = 12;
inline constexpr std::byte kLiveCpiPresetMask{0x07};
inline constexpr std::byte kLiveCpiPressFlag{0x08};
inline constexpr std::chrono::milliseconds kLiveStatusWarmup{100};
inline constexpr std::chrono::milliseconds kLiveStatusTimeout{500};
inline constexpr usize kLiveStatusDrainLimit = 64;
inline constexpr usize kConfigurationUsageOffset = 10;
inline constexpr usize kFirmwareVersionOffset = 12;
inline constexpr usize kFirmwareFamilyOffset = 20;
inline constexpr usize kButtonSlotsOffset = 24;
inline constexpr usize kButtonSlotSize = 2;
inline constexpr usize kButtonSlotCount = 16;
inline constexpr u8 kFirstButtonSlotId = 0x08;

inline constexpr usize kFlashWordSize = 2;
inline constexpr usize kFlashHeaderSize = 8;
inline constexpr u16 kFlashWindowStride = 0x18;
inline constexpr std::byte kFlashWindowMode{0x60};
enum class A70RecoveryMode : u8 {
  key,
  click,
};

struct A70RecoveryProfile {
  std::string_view argument;
  std::string_view name;
  std::string_view firmwareFile;
  std::string_view firmwareSha256;
  std::string_view reportsSha256;
  u16 configurationUsage;
  u8 firmwareVersion;
};

inline constexpr std::array kA70RecoveryProfiles{
    A70RecoveryProfile{
        .argument = "key",
        .name = "Key Programming",
        .firmwareFile = "A60cir_P3332A_4EC_0_13.sn8encode5",
        .firmwareSha256 = "0bf2967f6b9a268ce87dd3b1a9dad48f4c90fc953c6756932ff2ac2119656464",
        .reportsSha256 = "6c5466a3d666c3d4a9e9e82979569c9f38ff2ac278d05996698886a9fcd7e3ef",
        .configurationUsage = 0x04ec,
        .firmwareVersion = 0x13,
    },
    A70RecoveryProfile{
        .argument = "click",
        .name = "Click Programming",
        .firmwareFile = "A60cir_P3332A_4EC_3_13.sn8encode5",
        .firmwareSha256 = "8bd024ac4184cd5ca33f221afbec24cc098dcda1569767467edb50978802db49",
        .reportsSha256 = "5690b12e0e9b1564b9f98fc5a7add6cac654d1c802e2bb48e937f92532fc2524",
        .configurationUsage = kA70ClickProgrammingFlash.configurationUsage,
        .firmwareVersion = kA70ClickProgrammingFlash.firmwareVersion,
    },
};

[[nodiscard]] constexpr const A70RecoveryProfile& recoveryProfile(const A70RecoveryMode mode) {
  return kA70RecoveryProfiles.at(std::to_underlying(mode));
}

inline constexpr std::array<u8, 16> kWorkShopFirmwareContainerKey{
    0x56, 0x28, 0xfa, 0x96, 0xcc, 0xb5, 0x19, 0x8f, 0x48, 0x09, 0x82, 0x99, 0xda, 0x02, 0xac, 0x67,
};
inline constexpr usize kA70RecoveryEncodedBodySize = 0x8100;
inline constexpr usize kWorkShopFirmwareSeedSize = 4;
inline constexpr usize kA70RecoveryImageHeaderSize = 0x100;
inline constexpr u16 kA70RecoveryFirstWord = 0x0100;
inline constexpr u16 kA70RecoveryEndWord = 0x3e00;
inline constexpr u16 kA70RecoverySectorWords = 128;
inline constexpr u16 kA70RecoveryBlockWords = 16;
inline constexpr usize kA70RecoveryBlockCount = (kA70RecoveryEndWord - kA70RecoveryFirstWord) / kA70RecoveryBlockWords;
inline constexpr usize kA70RecoveryBlocksPerSector = kA70RecoverySectorWords / kA70RecoveryBlockWords;
static_assert(kA70RecoveryFirstWord % kA70RecoverySectorWords == 0 && kA70RecoveryEndWord % kA70RecoverySectorWords == 0);
inline constexpr usize kA70RecoveryLowProductIdWord = 0x0528;
inline constexpr usize kA70RecoveryHighProductIdWord = 0x0529;
inline constexpr u16 kA70RecoveryCommitMarker = 0xa4a4;
inline constexpr std::byte kBootloaderReadHardware{0x06};
inline constexpr std::byte kBootloaderReadSignature{0x04};
inline constexpr std::array kA70BootloaderHardware{std::byte{0x0f}, std::byte{0x4a}};
inline constexpr std::array kA70BootloaderSignature{std::byte{0xf3}, std::byte{0x8c}, std::byte{0x6a}, std::byte{0x50}};
inline constexpr usize kBootloaderSignatureReads = 2;
inline constexpr std::byte kBootloaderWrite{0x01};
inline constexpr std::byte kBootloaderWriteBlock{0x78};
inline constexpr std::byte kBootloaderWriteMode{0x60};
inline constexpr std::byte kBootloaderEraseSector{0x80};
inline constexpr usize kRecoveryRetries = 3;
inline constexpr auto kBootloaderReconnectTimeout = std::chrono::seconds{2};
inline constexpr auto kRecoveryReconnectTimeout = std::chrono::seconds{15};
inline constexpr u16 kFlashAccessProbeAddress = 0x0200;
inline constexpr std::array<std::byte, kReportSize> kFlashAccessRequest{
    kReportId,
    std::byte{0x25},
    std::byte{},
    std::byte{},
    std::byte{0x52},
    std::byte{0x49},
    std::byte{0x18},
    std::byte{0x22},
};

inline constexpr u16 kFlashFamilyWord = 0x0006;
inline constexpr u16 kFlashSignatureWord = 0x0100;
inline constexpr u16 kSavedBrightnessWord = 0x3e04;
inline constexpr u16 kFlashProfileMarker = 0xa4a4;
inline constexpr u16 kFactoryCpiWord = 0x1966;
inline constexpr u16 kCustomCpiWord = 0x2400;
inline constexpr usize kCpiRecordWords = 0x80;
inline constexpr usize kCpiRecordSize = kCpiRecordWords * kFlashWordSize;
using CpiRecord = std::array<std::byte, kCpiRecordSize>;

inline constexpr u16 kFactoryButtonProfileWord = 0x199c;
inline constexpr u16 kFactoryClickProfileWord = 0x1988;
inline constexpr usize kFactoryClickProfileWords = 0x90;
inline constexpr u16 kCustomButtonProfileWord = 0x2600;
inline constexpr usize kKeyResponseCodeOffset = 6 * kFlashWordSize;
inline constexpr usize kKeyResponseHeaderSize = kKeyResponseCodeOffset + kFlashWordSize;
inline constexpr u8 kCustomButtonProfileMarker = 0xa4;
inline constexpr u8 kMinKeyResponseCode = 1;
inline constexpr u8 kMaxKeyResponseCode = 17;
inline constexpr u8 kMaxKeyResponseMilliseconds = kMaxKeyResponseCode - kMinKeyResponseCode;
inline constexpr usize kButtonProfileLastSectionWord = 13;
inline constexpr usize kButtonProfileHeaderSize = (kButtonProfileLastSectionWord + 1) * kFlashWordSize;
inline constexpr usize kLightingSectionPointerWord = 10;
inline constexpr usize kFirstButtonTablePointerWord = 11;
inline constexpr usize kFirstButtonTableOffset = 36;
// Only the high bytes of the even words encode the WorkShop effect preset.
inline constexpr std::array<u16, 14> kLightingOffWords{
    0x00ff,
    0x0000,
    0x0000,
    0xff00,
    0x00ff,
    0xff00,
    0x0000,
    0x00ff,
    0x0000,
    0xffff,
    0x00ff,
    0x00ff,
    0x00ff,
    0xffff,
};
inline constexpr usize kButtonProfileEndWords = 10;
inline constexpr usize kMaxButtonProfileWords = 0x400;
inline constexpr usize kButtonProfileEraseBlockWords = 0x100;
inline constexpr std::byte kApplyButtonSettings{0x0c};
inline constexpr usize kButtonTableLimitWord = 4;
inline constexpr usize kButtonProfileModeWord = 5;
inline constexpr u16 kFullKeyProfileMode = 0x0040;
inline constexpr u16 kFactoryClickProfileMode = 0x0010;
inline constexpr u16 kCustomClickProfileMode = 0x0000;
inline constexpr u16 kClickSwapButtonsFlag = 0x0080;
inline constexpr u16 kFactoryClickDirectoryFlag = 0x4000;
inline constexpr std::array kProgrammableClickModes{"N", "3"};
inline constexpr usize kClickModeCount = 1 + kProgrammableClickModes.size();
inline constexpr std::array<u16, 3> kFactoryClickPressRelease{0x2501, 0x2819, 0x2401};
inline constexpr std::array<u16, 1> kFactoryClickGap{0x2855};
inline constexpr std::array<u16, 3> kCustomClickPress{0x2501, 0x2608, 0x2814};
inline constexpr std::array<u16, 5> kCustomClickGap{0x2401, 0x2608, 0x2850, 0x2609, 0x4000};
inline constexpr std::array<u16, 2> kCustomClickLastRelease{0x2401, 0x262f};
inline constexpr std::array<u16, 3> kClickRightSequence{0x2502, 0x2840, 0x262f};
inline constexpr usize kButtonDirectoryWord = 7;
inline constexpr usize kWheelDirectoryWord = 8;
inline constexpr usize kButtonAuxiliaryDirectoryWord = 9;
inline constexpr usize kButtonProfileLimit = 7;
inline constexpr usize kButtonTableWords = 48;
inline constexpr usize kWheelTableWords = 2;
inline constexpr usize kFactoryButtonProfileReadWords = 0x90;
inline constexpr u16 kButtonPointerMask = 0x3fff;
inline constexpr u16 kButtonSequenceFlag = 0xc000;
inline constexpr u16 kButtonNoAction = 0x262e;
inline constexpr u16 kButtonSequenceEnd = 0x262f;
inline constexpr u16 kWheelKeyDelay = 0x2810;
inline constexpr u16 kMousePress = 0x2500;
inline constexpr u16 kMouseRelease = 0x2400;
inline constexpr u16 kKeyboardPress = 0x2100;
inline constexpr u16 kKeyboardRelease = 0x2000;
inline constexpr u16 kKeyboardModifierPress = 0x2300;
inline constexpr u16 kKeyboardModifierRelease = 0x2200;
inline constexpr u8 kFirstKeyboardModifier = 0xe0;
inline constexpr u8 kLastKeyboardModifier = 0xe7;
inline constexpr u16 kKeyboardCtrlPress = kKeyboardModifierPress | 1;
inline constexpr u16 kKeyboardCtrlRelease = kKeyboardModifierRelease | 1;
inline constexpr u16 kConsumerPress = 0x3400;
inline constexpr u16 kConsumerRelease = 0x3000;
inline constexpr u16 kSystemControlPress = 0x3900;
inline constexpr u16 kSystemControlRelease = 0x3800;
inline constexpr u16 kRepeatedClickDelay = 0x2840;
inline constexpr u16 kButtonSniperPress = 0x2628;
inline constexpr u16 kButtonSniperRelease = 0x2629;
inline constexpr u16 kButtonProfileSwitch = 0x262a;
inline constexpr u16 kButtonCpiUp = 0x2627;
inline constexpr u16 kButtonCpiDown = 0x2625;
inline constexpr u16 kButtonCpiCycle = 0x2626;
inline constexpr u16 kButtonReverseY = 0x260b;
inline constexpr u16 kButtonScrollUp = 0x262b;
inline constexpr u16 kButtonScrollDown = 0x262c;
inline constexpr usize kApplyButtonTableLimitOffset = 8;
inline constexpr usize kApplyButtonTableSelectOffset = 9;
inline constexpr u8 kApplyButtonTableSelectFlag = 0x80;
inline constexpr usize kApplyKeyResponseOffset = 10;

inline constexpr std::byte kProfileWriteMode{0x20};
inline constexpr usize kProfileWriteModeOffset = 7;
inline constexpr std::byte kProfileTransfer{0x2f};
inline constexpr std::byte kProfileWriteChunk{0x79};
inline constexpr std::byte kProfileWriteFinish{0x01};
inline constexpr std::byte kProfileWriteFlag{0x80};
inline constexpr usize kProfileWriteChunkWords = 0x10;
inline constexpr usize kProfileWriteChunkSize = kProfileWriteChunkWords * kFlashWordSize;
inline constexpr auto kProfileFlashSettleTime = std::chrono::milliseconds{30};
inline constexpr usize kProfileChecksumWord = 2;
inline constexpr usize kProfileWeightedChecksumWord = 3;
inline constexpr usize kProfileDataWord = 4;
inline constexpr u16 kDeferredProfileMarker = 0xffff;
inline constexpr u16 kCustomCpiHeader = 0xffff;
inline constexpr usize kCpiPresetCountWord = 4;
inline constexpr usize kCpiInitialPresetWord = 5;
inline constexpr usize kFirstCpiPresetWord = 6;
inline constexpr usize kCpiPresetWords = 3;
inline constexpr usize kCpiReportRateWord = 30;
inline constexpr usize kCpiSensorCalibrationWord = 31;
inline constexpr std::array<std::pair<u16, u8>, 5> kReportingRates{{
    {125, 0x08},
    {250, 0x04},
    {500, 0x02},
    {1000, 0x01},
    {2000, 0x11},
}};
inline constexpr usize kWorkShopCpiPresetCount = 5;
inline constexpr usize kMaxCpiPresets = 8;

inline constexpr u16 kCpiStep = 100;
inline constexpr u16 kMaxCpi = 12000;
inline constexpr u16 kCpiUnitScale = 64;
inline constexpr u16 kLinkedCpiRegisterStep = 44;

// WorkShop 8 sensor table for factory and scaled axis codes, starting at 100 CPI.
inline constexpr std::array<u16, 62> kScaledCpiCodes{
    0x00, 0x04, 0x06, 0x09, 0x0b, 0x0e, 0x10, 0x12, 0x15, 0x17, 0x19, 0x1b, 0x1d, 0x20, 0x22, 0x24, 0x27, 0x29, 0x2b, 0x2e, 0x30,
    0x32, 0x34, 0x37, 0x39, 0x3b, 0x3e, 0x40, 0x42, 0x45, 0x48, 0x4a, 0x4d, 0x4e, 0x51, 0x54, 0x55, 0x58, 0x5b, 0x5d, 0x5f, 0x62,
    0x64, 0x66, 0x69, 0x6b, 0x6d, 0x70, 0x72, 0x74, 0x77, 0x79, 0x7b, 0x7e, 0x80, 0x82, 0x85, 0x87, 0x89, 0x8c, 0x8e, 0x91,
};
inline constexpr auto kMaxCpiBeforeScaling = kScaledCpiCodes.size() * kCpiStep;

}  // namespace ob
