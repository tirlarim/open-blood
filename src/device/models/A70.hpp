#pragma once

#include "device/DeviceProfile.hpp"
#include <array>

namespace ob {

inline constexpr u16 kA70FlashWordCount = 0x4000;
inline constexpr FlashLayout kA70KeyProgrammingFlash{
    .format = FlashFormat::keyProgramming,
    .configurationUsage = 0x04ec,
    .firmwareVersion = 0x13,
    .wordCount = kA70FlashWordCount,
};
inline constexpr FlashLayout kA70ClickProgrammingFlash{
    .format = FlashFormat::clickProgramming,
    .configurationUsage = 0x04ef,
    .firmwareVersion = 0x13,
    .wordCount = kA70FlashWordCount,
};
inline constexpr std::array kA70FlashLayouts{kA70KeyProgrammingFlash, kA70ClickProgrammingFlash};
inline constexpr std::array<u16, 3> kA70ConfigurationUsages{
    kA70KeyProgrammingFlash.configurationUsage,
    0x04ed,
    kA70ClickProgrammingFlash.configurationUsage};
inline constexpr DeviceProfile kA70Profile{
    .modelName = "A70",
    .vendorId = 0x09da,
    .normalProductId = 0x5575,
    .bootloaderProductId = 0xd022,
    .configurationPage = 0xff32,
    .firmwareFamily = 0x04ec,
    .configurationUsages = kA70ConfigurationUsages,
    .flashLayouts = kA70FlashLayouts,
};

}  // namespace ob
