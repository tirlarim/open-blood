#pragma once

#include <types/types.h>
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
  u16 configurationUsage;
  u16 firmwareFamily;
  u8 firmwareVersion;
};

struct DeviceStatus {
  u16 vendorId;
  u16 productId;
  std::optional<u32> locationId;
  std::string usbProduct;
  ConnectionState state;
  std::optional<DeviceIdentity> identity;
  std::string detail;
};

std::vector<DeviceStatus> scanDevices();

}  // namespace bloody_a70
