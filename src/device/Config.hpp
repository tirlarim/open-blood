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

}  // namespace ob
