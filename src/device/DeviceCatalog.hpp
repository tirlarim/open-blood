#pragma once

#include "DeviceProfile.hpp"
#include <filesystem>
#include <span>
#include <utility>

namespace ob {

class DeviceCatalog {
public:
  [[nodiscard]] static DeviceCatalog load(const std::filesystem::path& devices, const std::filesystem::path& firmware = {});

  [[nodiscard]] std::span<const DeviceProfile> profiles() const { return profiles_; }

  [[nodiscard]] bool hasNormalUsb(u16 vendor, u16 product) const;
  [[nodiscard]] bool hasBootloaderUsb(u16 vendor, u16 product) const;
  [[nodiscard]] bool hasUniqueBootloader(const DeviceProfile& target) const;
  [[nodiscard]] bool supportsUsage(u16 vendor, u16 product, u16 page, u16 usage) const;
  [[nodiscard]] const DeviceProfile* resolve(u16 vendor, u16 product, u16 page, const HidIdentity& identity) const;

private:
  explicit DeviceCatalog(std::vector<DeviceProfile> profiles) : profiles_(std::move(profiles)) {}

  std::vector<DeviceProfile> profiles_;
};

[[nodiscard]] const DeviceCatalog& bundledDeviceCatalog();

}  // namespace ob
