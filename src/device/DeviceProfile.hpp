#pragma once

#include <algorithm>
#include <optional>
#include <span>
#include <string_view>
#include <types/types.h>

namespace ob {

enum class FlashFormat {
  keyProgramming,
  clickProgramming,
};

struct FlashLayout {
  FlashFormat format;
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
  std::span<const FlashLayout> flashLayouts;

  [[nodiscard]] constexpr bool acceptsConfiguration(const u16 page, const u16 usage) const {
    return page == configurationPage && std::ranges::find(configurationUsages, usage) != configurationUsages.end();
  }

  [[nodiscard]] constexpr const FlashLayout*
  findFlashLayout(const FlashFormat format, const u16 family, const u16 usage, const u8 firmwareVersion) const {
    if (family != firmwareFamily) {
      return nullptr;
    }
    const auto match = std::ranges::find_if(flashLayouts, [&](const FlashLayout& layout) {
      return layout.format == format && layout.configurationUsage == usage && layout.firmwareVersion == firmwareVersion;
    });
    return match == flashLayouts.end() ? nullptr : &*match;
  }
};

}  // namespace ob
