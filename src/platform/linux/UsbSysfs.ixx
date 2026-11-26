// USB topology from Linux sysfs.
export module ob:platform.linux.UsbSysfs;

import std;
import foundation;

export namespace ob {

inline const fs::path kSysfsUsbDevices = "/sys/bus/usb/devices";

// Encodes a sysfs USB device name such as `1-2.4` like a macOS locationID: the bus
// in the high byte and one nibble per port, starting with the root port. Root hubs,
// interfaces, ports above 15, and chains deeper than six ports have no location.
[[nodiscard]] std::optional<u32> usbLocationId(std::string_view deviceName);

// Returns the location of the USB device that provides a hidraw node such as `/dev/hidraw3`.
[[nodiscard]] std::optional<u32> hidrawLocationId(std::string_view devicePath);

}  // namespace ob
