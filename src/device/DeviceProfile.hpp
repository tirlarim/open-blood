#pragma once

#include <algorithm>
#include <optional>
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
  std::optional<u16> bootloaderProductId;
  u16 configurationPage;
  u16 firmwareFamily;
  std::span<const u16> configurationUsages;
  FlashLayout flash;

  [[nodiscard]] constexpr bool acceptsConfiguration(const u16 page, const u16 usage) const {
    return page == configurationPage && std::ranges::contains(configurationUsages, usage);
  }
};

}  // namespace ob
