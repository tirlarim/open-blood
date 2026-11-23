#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace bloody_a70 {

enum class ConnectionState {
  detected,
  ready,
  bootloader,
};

struct DeviceIdentity {
  std::uint16_t configuration_usage;
  std::uint16_t firmware_family;
  std::uint8_t firmware_version;
};

struct DeviceStatus {
  std::uint16_t vendor_id;
  std::uint16_t product_id;
  std::optional<std::uint32_t> location_id;
  std::string usb_product;
  ConnectionState state;
  std::optional<DeviceIdentity> identity;
  std::string detail;
};

[[nodiscard]] std::expected<std::vector<DeviceStatus>, std::string> scan_devices();

}  // namespace bloody_a70
