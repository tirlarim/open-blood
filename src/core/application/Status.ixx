export module ob:core.application.Status;

import std;
import foundation;
import :core.device.FirmwareRecovery;

export namespace ob {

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
  // Changes when the device re-enumerates; see UsbDevice::connectionId.
  std::optional<u64> connectionId;
  std::string usbProduct;
  ConnectionState state;
  std::optional<DeviceIdentity> identity;
  std::string detail;

  void printStatus() const;
};

std::vector<DeviceStatus> scanDevices();
[[nodiscard]] std::optional<std::string> identifyRecoveryModel();
void resetSettings(const std::function<bool()>& cancelled = {});
// Replaces WorkShop's sequences that stop key presses in the saved button record and restarts the mouse.
// Returns false and changes nothing if there are none to replace.
[[nodiscard]] bool repairButtonProfile(const std::function<bool()>& cancelled = {});
[[nodiscard]] DeviceStatus restartDevice(RestartAction action, const std::function<bool()>& cancelled = {});
void recoverFirmware(const RecoveryImage& image, const std::function<bool()>& cancelled = {});
[[nodiscard]] bool switchProgrammingMode(const RecoveryImage& image, const std::function<bool()>& cancelled = {});

}  // namespace ob
