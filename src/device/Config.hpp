#pragma once

#include <types/types.h>
#include <array>
#include <span>
#include <string_view>

namespace ob {

struct DeviceProfile {
  std::string_view modelName;
  u16 vendorId;
  u16 normalProductId;
  u16 bootloaderProductId;
  u16 configurationPage;
  u16 firmwareFamily;
  std::span<const u16> configurationUsages;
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
};

inline constexpr usize kReportSize = 64;
inline constexpr u8 kReportId = 0x07;
inline constexpr u8 kReadDeviceInfo = 0x1f;
inline constexpr u8 kReadFamilyInfo = 0x02;
inline constexpr usize kConfigurationUsageOffset = 10;
inline constexpr usize kFirmwareVersionOffset = 12;
inline constexpr usize kFirmwareFamilyOffset = 20;

}  // namespace ob
