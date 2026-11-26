#pragma once

#include "DeviceProfile.hpp"
#include <filesystem>
#include <span>
#include <string_view>
#include <utility>

namespace ob {

class DeviceCatalog {
public:
  [[nodiscard]] static DeviceCatalog load(const std::filesystem::path& devices, const std::filesystem::path& firmware = {});
  // Parses catalog documents held in memory. The names identify them in error messages.
  [[nodiscard]] static DeviceCatalog parse(
      std::string_view devices,
      std::string_view firmware = {},
      std::string_view devicesName = "devices.json",
      std::string_view firmwareName = "firmware.json");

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

// The catalog compiled into the engine from resources/devices.json and resources/firmware.json.
[[nodiscard]] const DeviceCatalog& bundledDeviceCatalog();

}  // namespace ob
