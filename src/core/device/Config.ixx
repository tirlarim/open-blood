export module ob:core.device.Config;

import std;
import foundation;

export namespace ob {

// The part of a configuration report that the protocol uses. The mouse's descriptor can declare a
// longer report, 72 bytes on the 10K-word and 12K-word chips.
inline constexpr usize kReportSize = 64;
using HidReport = std::array<std::byte, kReportSize>;

inline constexpr std::byte kReportId{0x07};
inline constexpr std::byte kRestartDevice{0x00};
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
// 07 04 byte 9 picks where firmware 0x13 takes the body color from: 02 the host's 07 18 bytes, 01 the saved entries.
inline constexpr std::byte kSetLightingColorSource{0x04};
inline constexpr usize kLightingColorSourceOffset = 9;
inline constexpr std::byte kHostLightingColor{0x02};
inline constexpr std::byte kSavedLightingColor{0x01};
// 07 18 sets the live effect (byte 8) and color (bytes 9-11) without writing flash.
inline constexpr std::byte kSetLiveLighting{0x18};
inline constexpr usize kLiveLightingEffectOffset = 8;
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
// Bits 4-7 of byte 2 in a status report are set in some valid reports for reasons unknown.
inline constexpr std::byte kLiveStatusFlagsMask{0x0f};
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
// The 10K-word and 12K-word chips send 16-byte input reports, the 16K-word chips 64-byte ones. The
// fields have the same offsets.
inline constexpr usize kLiveStatusReportMinimumSize = kLiveCpiPresetOffset + 1;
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
// The settings block address comes from the flash layout. The saved brightness is its word 4.
inline constexpr u16 kSettingsBrightnessWord = 4;
// 07 05 reports the record addresses that the firmware uses, as little-endian words from byte 12:
// custom CPI, custom buttons, the settings block, factory CPI, another block, factory buttons.
inline constexpr std::byte kReadRecordAddresses{0x05};
inline constexpr usize kRecordAddressesOffset = 12;
// The usage page of the configuration collection names the chip: ff30, ff31, or ff32 for 10K, 12K,
// or 16K words of memory. The loader of the same chip is on page ff20, ff21, or ff22 with product ID
// d020, d021, or d022. All 1050 images of five WorkShop releases follow this. A loader must never get
// a request of the normal mode: the one with 10K or 12K words takes 07 1f for a write to word 0x0000.
struct Sn8Chip {
  u16 wordCount;
  u16 configurationPage;
  u16 loaderPage;
  u16 loaderProductId;
};
inline constexpr std::array<Sn8Chip, 3> kSn8Chips{{
    {.wordCount = 0x2800, .configurationPage = 0xff30, .loaderPage = 0xff20, .loaderProductId = 0xd020},
    {.wordCount = 0x3000, .configurationPage = 0xff31, .loaderPage = 0xff21, .loaderProductId = 0xd021},
    {.wordCount = 0x4000, .configurationPage = 0xff32, .loaderPage = 0xff22, .loaderProductId = 0xd022},
}};
// A configuration usage is the firmware family plus one of four image variants.
inline constexpr u16 kImageVariantMask = 0x0003;
inline constexpr u16 kFlashProfileMarker = 0xa4a4;
inline constexpr usize kCpiRecordWords = 0x80;
inline constexpr usize kCpiRecordSize = kCpiRecordWords * kFlashWordSize;
using CpiRecord = std::array<std::byte, kCpiRecordSize>;

inline constexpr usize kFactoryClickProfileWords = 0x90;
inline constexpr usize kKeyResponseCodeOffset = 6 * kFlashWordSize;
inline constexpr usize kKeyResponseHeaderSize = kKeyResponseCodeOffset + kFlashWordSize;
inline constexpr u8 kCustomButtonProfileMarker = 0xa4;
inline constexpr u8 kMinKeyResponseCode = 1;
inline constexpr u8 kMaxKeyResponseCode = 17;
inline constexpr u8 kMaxKeyResponseMilliseconds = kMaxKeyResponseCode - kMinKeyResponseCode;
inline constexpr usize kButtonProfileLastSectionWord = 13;
inline constexpr usize kButtonProfileHeaderSize = (kButtonProfileLastSectionWord + 1) * kFlashWordSize;
inline constexpr usize kLightingSectionPointerWord = 10;
// The firmware reads the effect from the low two bits of each entry's effect byte. The smooth-palette patch
// reads a brightness wave from bits 2-4 and a Breathing speed from bits 5-7.
inline constexpr u8 kLightingEffectMask = 0x03;
inline constexpr u8 kLightingWaveShift = 2;
inline constexpr u8 kLightingWaveMask = 0x07;
inline constexpr u8 kLightingSpeedShift = 5;
inline constexpr usize kFirstButtonTablePointerWord = 11;
// The reference section starts with 16 references. In Left Click Programming, the first four belong to the
// click modes 1, N, 3, and 4.
inline constexpr usize kReferenceWords = 16;
// The words from the reference section to the lighting section that follows it.
inline constexpr usize kReferenceSectionWords = 22;
// A lighting entry holds the effect and the color of one profile.
inline constexpr usize kLightingEntryWords = 2;
// A factory record sets this flag on its pointers. WorkShop's records do not.
inline constexpr u16 kFactoryPointerFlag = 0x4000;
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
// The longest default record of WorkShop, for the mice with 15 separate LEDs, has 0xe6d words.
// WorkShop can make it longer with other effects. The largest room of any mouse is 0x1700 words.
inline constexpr usize kMaxButtonProfileWords = 0x1700;
// The last words of the memory hold the second half of the firmware's command table, the settings
// block, and the loader. The table starts at 0x3d00, 0x2d00, or 0x2500 in all wired images of five
// WorkShop releases, so a button record has to end before it.
inline constexpr usize kFirmwareWordsAtMemoryEnd = 0x300;
// The memory that every mouse reserves for the custom button record.
inline constexpr usize kMinButtonProfileCapacityWords = 0x400;
inline constexpr usize kButtonProfileEraseBlockWords = 0x100;
inline constexpr std::byte kApplyButtonSettings{0x0c};
inline constexpr usize kButtonTableLimitWord = 4;
inline constexpr usize kButtonProfileModeWord = 5;
inline constexpr u16 kFullKeyProfileMode = 0x0040;
inline constexpr u16 kClickProfileMode = 0x0000;
// Options for the separate LEDs and the weapon keys, which WorkShop and the factory records set on
// some families in both programming modes.
inline constexpr u16 kButtonProfileOptionFlags = 0x001c;
inline constexpr u16 kClickSwapButtonsFlag = 0x0080;
inline constexpr u16 kFactoryClickDirectoryFlag = 0x4000;
inline constexpr std::array kProgrammableClickModes{"N", "3"};
inline constexpr usize kClickModeCount = 1 + kProgrammableClickModes.size();
inline constexpr std::array<u16, 3> kFactoryClickPressRelease{0x2501, 0x2819, 0x2401};
inline constexpr std::array<u16, 1> kFactoryClickGap{0x2855};
inline constexpr std::array<u16, 3> kCustomClickPress{0x2501, 0x2608, 0x2814};
// WorkShop ends each gap with 2609 4000, a movement word. Without 260c the firmware then skips
// every key press until it restarts, so OpenBlood writes the gap without that word.
inline constexpr std::array<u16, 3> kCustomClickGap{0x2401, 0x2608, 0x2850};
inline constexpr std::array<u16, 5> kWorkShopClickGap{0x2401, 0x2608, 0x2850, 0x2609, 0x4000};
inline constexpr std::array<u16, 2> kCustomClickLastRelease{0x2401, 0x262f};
inline constexpr std::array<u16, 3> kClickRightSequence{0x2502, 0x2840, 0x262f};
// WorkShop's Triple Fire pulls the pointer down between the shots. Without 260c in front, the firmware
// skips every later movement and key press after the first pull until it restarts.
inline constexpr std::array<u16, 17> kWorkShopTripleFireWords{
    0x2501, 0x2814, 0x2401, 0x2850, 0x408f, 0x2802, 0x2501, 0x2814, 0x2401,
    0x2850, 0x7f8f, 0x2802, 0x2501, 0x2814, 0x2401, 0x2850, 0x262f};
inline constexpr usize kButtonDirectoryWord = 7;
inline constexpr usize kWheelDirectoryWord = 8;
inline constexpr usize kButtonAuxiliaryDirectoryWord = 9;
inline constexpr usize kButtonProfileLimit = 7;
// Four families keep key sequences and LED effects in an external flash chip. These words of the
// record then hold the address and the length of a table with the addresses of the sequences.
inline constexpr usize kExternalSequenceTableWord = 14;
inline constexpr usize kExternalSequenceCountWord = 15;
// A reference to such a sequence holds its number in the table.
inline constexpr u16 kExternalSequenceFlag = 0xb000;
inline constexpr u16 kExternalSequenceMask = 0x0fff;
inline constexpr u16 kExternalEffectFlag = 0x8000;
inline constexpr usize kButtonTableWords = 48;
inline constexpr usize kWheelTableWords = 2;
inline constexpr usize kFactoryButtonProfileReadWords = 0x90;
inline constexpr u16 kButtonPointerMask = 0x3fff;
inline constexpr u16 kButtonSequenceFlag = 0xc000;
inline constexpr u16 kButtonNoAction = 0x262e;
inline constexpr u16 kButtonSequenceEnd = 0x262f;
// Lets the movement words of a sequence run without the firmware's movement lock, until 262d or 262f.
inline constexpr u16 kSequenceMovementAllowed = 0x260c;
inline constexpr auto kTripleFireWords = [] {
  std::array<u16, kWorkShopTripleFireWords.size() + 1> words{kSequenceMovementAllowed};
  std::ranges::copy(kWorkShopTripleFireWords, words.begin() + 1);
  return words;
}();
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
// Left Click Programming binds 1, N, and 3 to these words, which select the click mode.
inline constexpr std::array<u16, 3> kButtonClickModeSelectors{0x2610, 0x2611, 0x2612};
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
inline constexpr usize kProfileWriteAttempts = 3;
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
    {u16{125}, u8{0x08}},
    {u16{250}, u8{0x04}},
    {u16{500}, u8{0x02}},
    {u16{1000}, u8{0x01}},
    {u16{2000}, u8{0x11}},
}};
inline constexpr usize kWorkShopCpiPresetCount = 5;
// WorkShop writes this table to words 36-52 of every custom CPI record it creates. The
// factory records hold other values there, and their meaning is not known.
inline constexpr usize kCpiWorkShopTableWord = 36;
inline constexpr std::array<u16, 17> kCpiWorkShopTable{
    0x0007, 0x0040, 0x0140, 0x0240, 0x0440, 0x0540, 0x0640, 0x0740, 0x0840,
    0x0940, 0x0a40, 0x0c40, 0x0d40, 0x0e40, 0x0f40, 0x1040, 0x1140,
};
inline constexpr usize kMaxCpiPresets = 8;

inline constexpr u16 kCpiStep = 100;
inline constexpr u16 kCpiUnitScale = 64;
inline constexpr u16 kLinkedCpiRegisterStep = 44;

// WorkShop 8 sensor table for factory and scaled axis codes, starting at 100 CPI.
inline constexpr std::array<u16, 62> kScaledCpiCodes{
    0x00, 0x04, 0x06, 0x09, 0x0b, 0x0e, 0x10, 0x12, 0x15, 0x17, 0x19, 0x1b, 0x1d, 0x20, 0x22, 0x24, 0x27, 0x29, 0x2b, 0x2e, 0x30,
    0x32, 0x34, 0x37, 0x39, 0x3b, 0x3e, 0x40, 0x42, 0x45, 0x48, 0x4a, 0x4d, 0x4e, 0x51, 0x54, 0x55, 0x58, 0x5b, 0x5d, 0x5f, 0x62,
    0x64, 0x66, 0x69, 0x6b, 0x6d, 0x70, 0x72, 0x74, 0x77, 0x79, 0x7b, 0x7e, 0x80, 0x82, 0x85, 0x87, 0x89, 0x8c, 0x8e, 0x91,
};
inline constexpr auto kMaxCpiBeforeScaling = kScaledCpiCodes.size() * kCpiStep;
// The highest CPI of any catalog sensor, the PMW3389. Each sensor limits it further.
inline constexpr u16 kMaxSupportedCpi = 16000;

// WorkShop 8's CPI encoders (sub_45D740) take these tables from its initializer sub_45BA48.
// BC3332-S: the code for each 100 CPI from 100 to 5000.
inline constexpr std::array<u16, 50> kBc3332sCpiCodes{
    0x00, 0x04, 0x06, 0x09, 0x0b, 0x0d, 0x0f, 0x12, 0x14, 0x16, 0x19, 0x1b, 0x1d, 0x20, 0x22, 0x24, 0x27,
    0x29, 0x2b, 0x2e, 0x30, 0x32, 0x34, 0x37, 0x39, 0x3b, 0x3e, 0x40, 0x42, 0x45, 0x47, 0x49, 0x4c, 0x4e,
    0x50, 0x53, 0x55, 0x57, 0x5a, 0x5c, 0x5e, 0x61, 0x63, 0x65, 0x68, 0x6a, 0x6c, 0x6f, 0x71, 0x73,
};
// The native resolutions of the A3050 and PMW3305 steps, scaled in units of 1/16.
inline constexpr std::array<u16, 8> kA3050CpiSteps{250, 500, 750, 1000, 1250, 1500, 1750, 2000};
inline constexpr std::array<u16, 8> kPmw3305CpiSteps{388, 787, 1192, 1582, 1974, 2359, 2749, 3153};

}  // namespace ob
