#pragma once

#include "Config.hpp"
#include "DeviceProfile.hpp"
#include <filesystem>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace ob {

class DeviceCatalog;

class RecoveryImage {
public:
  [[nodiscard]] static RecoveryImage load(const DeviceCatalog& catalog, const std::filesystem::path& path, FlashFormat mode);
  // Decodes a WorkShop .sn8encode5 container. The name identifies the image in error messages.
  [[nodiscard]] static RecoveryImage
  decode(const DeviceCatalog& catalog, std::span<const std::byte> contents, FlashFormat mode, std::string_view name);

  [[nodiscard]] std::span<const HidReport> reports() const { return reports_; }

  [[nodiscard]] const DeviceProfile& device() const { return device_; }

  [[nodiscard]] const FlashLayout& layout() const { return layout_; }

  [[nodiscard]] std::string_view modeName() const {
    return layout_.format == FlashFormat::keyProgramming ? "Key Programming" : "Click Programming";
  }

private:
  RecoveryImage(std::vector<HidReport> reports, const DeviceProfile& device, const FlashLayout& layout)
      : reports_(std::move(reports)), device_(device), layout_(layout) {}

  std::vector<HidReport> reports_;
  DeviceProfile device_;
  FlashLayout layout_;
};

}  // namespace ob
