#pragma once

#include "device/DeviceProfile.hpp"
#include <array>

namespace ob {

inline constexpr std::array<u16, 3> kA70ConfigurationUsages{0x04ec, 0x04ed, 0x04ef};
inline constexpr DeviceProfile kA70Profile{
    .modelName = "A70",
    .vendorId = 0x09da,
    .normalProductId = 0x5575,
    .bootloaderProductId = 0xd022,
    .configurationPage = 0xff32,
    .firmwareFamily = 0x04ec,
    .configurationUsages = kA70ConfigurationUsages,
    .flash = {.configurationUsage = 0x04ec, .firmwareVersion = 0x13, .wordCount = 0x4000},
};
inline constexpr FlashLayout kA70ClickProgrammingFlash{
    .configurationUsage = 0x04ef,
    .firmwareVersion = 0x13,
    .wordCount = kA70Profile.flash.wordCount,
};

}  // namespace ob
