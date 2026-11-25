#pragma once

#include "models/A70.hpp"
#include <algorithm>
#include <array>
#include <span>

namespace ob {

inline constexpr std::array kDeviceCatalog{&kA70Profile};
using DeviceCatalog = std::span<const DeviceProfile* const>;

[[nodiscard]] constexpr const DeviceProfile* findDeviceProfile(const DeviceCatalog catalog, const u16 vendorId, const u16 productId) {
  const DeviceProfile* match = nullptr;
  for (const auto* profile : catalog) {
    if (profile->vendorId == vendorId && profile->normalProductId == productId) {
      if (match) {
        return nullptr;
      }
      match = profile;
    }
  }
  return match;
}

[[nodiscard]] constexpr bool isKnownBootloader(const DeviceCatalog catalog, const u16 vendorId, const u16 productId) {
  return std::ranges::any_of(
      catalog, [&](const DeviceProfile* profile) { return profile->vendorId == vendorId && profile->bootloaderProductId == productId; });
}

}  // namespace ob
