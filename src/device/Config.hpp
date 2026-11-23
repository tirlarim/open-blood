#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <types/types.h>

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

inline constexpr usize kReportSize = 64;
inline constexpr std::byte kReportId{0x07};
inline constexpr std::byte kReadDeviceInfo{0x1f};
inline constexpr std::byte kReadConfiguration{0x02};
inline constexpr std::byte kRequestLiveStatus{0x06};
inline constexpr std::byte kSetLiveStatusReporting{0x09};
inline constexpr std::byte kLiveStatusReport{0x01};
inline constexpr usize kLiveButtonOffset = 4;
inline constexpr usize kLiveStatusEnableOffset = 8;
inline constexpr usize kLiveCpiPresetOffset = 12;
inline constexpr std::byte kLiveCpiPresetMask{0x07};
inline constexpr std::byte kLiveCpiPressFlag{0x08};
inline constexpr double kLiveStatusWarmupSeconds = 0.1;
inline constexpr double kLiveStatusTimeoutSeconds = 0.5;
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
    std::byte{0x22}};

inline constexpr u16 kFlashFamilyWord = 0x0006;
inline constexpr u16 kFlashSignatureWord = 0x0100;
inline constexpr u16 kFlashProfileMarker = 0xa4a4;
inline constexpr u16 kFactoryCpiWord = 0x1966;
inline constexpr u16 kCustomCpiWord = 0x2400;
inline constexpr usize kCpiRecordWords = 0x80;
inline constexpr usize kCpiRecordSize = kCpiRecordWords * kFlashWordSize;
inline constexpr u16 kCustomCpiHeader = 0xffff;
inline constexpr usize kCpiChecksumWord = 2;
inline constexpr usize kCpiWeightedChecksumWord = 3;
inline constexpr usize kCpiPresetCountWord = 4;
inline constexpr usize kCpiInitialPresetWord = 5;
inline constexpr usize kFirstCpiPresetWord = 6;
inline constexpr usize kCpiPresetWords = 3;
inline constexpr usize kWorkShopCpiPresetCount = 5;
inline constexpr usize kMaxCpiPresets = 8;

struct CpiAxisEncoding {
  u16 code;
  u16 scale;
  u16 cpi;
};

inline constexpr std::array kKnownCustomCpiAxes{
    CpiAxisEncoding{0x0016, 0x0040, 1000},
    CpiAxisEncoding{0x001a, 0x0040, 1200},
    CpiAxisEncoding{0x0023, 0x0040, 1600},
    CpiAxisEncoding{0x002c, 0x0040, 2000},
    CpiAxisEncoding{0x002e, 0x0020, 1000},
    CpiAxisEncoding{0x002e, 0x0030, 1500},
    CpiAxisEncoding{0x002e, 0x0040, 2000},
    CpiAxisEncoding{0x0048, 0x0040, 3200},
};

}  // namespace ob
