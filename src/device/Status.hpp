#pragma once

#include <types/types.h>
#include <optional>
#include <string>
#include <vector>

namespace ob {

enum class ConnectionState {
  detected,
  ready,
  bootloader,
};

struct DeviceIdentity {
  std::string modelName;
  u16 configurationPage;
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

  void printStatus() const;
};

std::vector<DeviceStatus> scanDevices();

}  // namespace ob
