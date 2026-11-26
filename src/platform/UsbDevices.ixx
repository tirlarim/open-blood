// USB device discovery. Each platform directory implements this interface.
export module ob:platform.UsbDevices;

import std;
import foundation;

export namespace ob {

#if defined(__APPLE__)
inline constexpr std::string_view kOperatingSystem = "macOS";
// Appended to errors about HID interfaces that the system does not expose.
inline constexpr std::string_view kHidAccessHint = "";
#elif defined(__linux__)
inline constexpr std::string_view kOperatingSystem = "Linux";
inline constexpr std::string_view kHidAccessHint =
    " Install resources/packaging/linux/70-open-blood.rules so that the session user can open the hidraw device.";
#elif defined(_WIN32)
inline constexpr std::string_view kOperatingSystem = "Windows";
inline constexpr std::string_view kHidAccessHint = "";
#endif

struct UsbDevice {
  u16 vendorId;
  u16 productId;
  // Identifies the physical port, so it stays the same when the device reconnects there.
  std::optional<u32> locationId;
  // Identifies this connection. The system assigns a new value when the device re-enumerates.
  std::optional<u64> connectionId;
  std::string product;
};

// Lists the connected USB devices, including hubs.
[[nodiscard]] std::vector<UsbDevice> enumerateUsbDevices();

}  // namespace ob
