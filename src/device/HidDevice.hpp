#pragma once

#include "Config.hpp"
#include <IOKit/hid/IOHIDLib.h>
#include <functional>
#include <traitify/copy_move/NonCopyable.hpp>
#include <vector>

namespace ob {

class DeviceError;
struct DeviceIdentity;
struct ButtonSlots;
using HidReport = std::array<std::byte, kReportSize>;

[[nodiscard]] DeviceError iokitError(std::string_view operation, IOReturn result);

class HidDevice : private NonCopyable {
public:
  HidDevice(IOHIDDeviceRef device, u16 usage);
  ~HidDevice();

  [[nodiscard]] DeviceIdentity readIdentity(const DeviceProfile& profile) const;
  [[nodiscard]] ButtonSlots readButtonSlots(const DeviceProfile& profile) const;
  [[nodiscard]] std::vector<std::byte> readFlashBackup(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;

private:
  [[nodiscard]] HidReport exchange(const HidReport& request) const;
  [[nodiscard]] HidReport readConfiguration(const DeviceProfile& profile) const;
  [[nodiscard]] HidReport readFlashWindow(u16 address) const;
  void setFlashReadAccess(bool enabled) const;
  void verifyFlashReadAccess(bool enabled) const;
  void collectFlash(std::span<std::byte> image, bool verify, const std::function<bool()>& cancelled) const;

  IOHIDDeviceRef device_;
  u16 usage_;
};

}  // namespace ob
