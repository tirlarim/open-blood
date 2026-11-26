// USB topology from the Windows configuration manager.
export module ob:platform.windows.UsbLocation;

import std;
import foundation;

export namespace ob {

// Encodes a USB location path such as `PCIROOT(0)#PCI(1400)#USBROOT(0)#USB(3)#USB(1)`
// like a macOS locationID: a byte derived from the host controller path, then one
// nibble per port, starting with the root port. Paths without USB ports, ports
// above 15, and chains deeper than six ports have no location.
[[nodiscard]] std::optional<u32> usbLocationId(std::wstring_view locationPath);

// Returns the location of a USB device node (a DEVINST) from its location paths.
[[nodiscard]] std::optional<u32> devNodeLocationId(u32 node);

// Returns the location of the USB device that provides a HID interface path from HIDAPI.
[[nodiscard]] std::optional<u32> hidLocationId(std::string_view interfacePath);

}  // namespace ob
