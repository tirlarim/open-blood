#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <types/types.h>
#include <vector>

namespace ob {

enum class FlashFormat {
  keyProgramming,
  clickProgramming,
};

inline constexpr std::array<std::string_view, 2> kProgrammingModes{"key", "click"};

struct FirmwareImageSpec {
  std::string file;
  std::array<u8, 32> sha256;
  std::array<u8, 32> reportsSha256;
};

struct FlashLayout {
  FlashFormat format;
  u16 configurationUsage;
  u8 firmwareVersion;
  u16 wordCount;
  std::optional<FirmwareImageSpec> recoveryImage;
};

struct BootloaderProfile {
  u16 productId;
  std::array<std::byte, 2> hardware;
  std::array<std::byte, 4> signature;

  bool operator==(const BootloaderProfile&) const = default;
};

struct HidIdentity {
  u16 configurationUsage;
  u16 firmwareFamily;
  u8 firmwareVersion;
};

struct DeviceProfile {
  std::string id;
  std::string modelName;
  u16 vendorId;
  u16 normalProductId;
  u16 configurationPage;
  u16 firmwareFamily;
  std::vector<u16> configurationUsages;
  std::vector<FlashLayout> flashLayouts;
  std::optional<BootloaderProfile> bootloader;

  [[nodiscard]] bool matchesNormalUsb(u16 vendor, u16 product) const { return vendor == vendorId && product == normalProductId; }

  [[nodiscard]] bool matchesBootloaderUsb(u16 vendor, u16 product) const {
    return vendor == vendorId && bootloader && product == bootloader->productId;
  }

  [[nodiscard]] bool acceptsConfiguration(const u16 page, const u16 usage) const {
    return page == configurationPage && std::ranges::find(configurationUsages, usage) != configurationUsages.end();
  }

  [[nodiscard]] const FlashLayout* findFlashLayout(const FlashFormat format, const u16 family, const u16 usage, const u8 firmwareVersion)
      const {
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
