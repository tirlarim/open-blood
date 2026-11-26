#pragma once

#include <functional>
#include <optional>
#include <string>
#include <types/types.h>
#include <vector>

namespace ob {

class RecoveryImage;

enum class ConnectionState {
  detected,
  ready,
  bootloader,
};

enum class RestartAction {
  restart,
  enterBootloader,
};

struct DeviceIdentity {
  std::string modelName;
  std::string modelId;
  u16 configurationPage;
  u16 configurationUsage;
  u16 firmwareFamily;
  u8 firmwareVersion;
};

struct DeviceStatus {
  u16 vendorId;
  u16 productId;
  std::optional<u32> locationId;
  std::optional<u64> registryEntryId;
  std::string usbProduct;
  ConnectionState state;
  std::optional<DeviceIdentity> identity;
  std::string detail;

  void printStatus() const;
};

std::vector<DeviceStatus> scanDevices();
[[nodiscard]] std::optional<std::string> identifyRecoveryModel();
void resetSettings(const std::function<bool()>& cancelled = {});
[[nodiscard]] DeviceStatus restartDevice(RestartAction action, const std::function<bool()>& cancelled = {});
void recoverFirmware(const RecoveryImage& image, const std::function<bool()>& cancelled = {});
[[nodiscard]] bool switchProgrammingMode(const RecoveryImage& image, const std::function<bool()>& cancelled = {});

}  // namespace ob
