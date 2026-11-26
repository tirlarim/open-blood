# Linux adapters

Linux USB discovery reads `/sys/bus/usb/devices`. `UsbSysfs` encodes a
device's bus and port chain as a location that stays the same across
reconnects and finds the USB device behind a hidraw node. HID report
transport is shared in [`platform/hidapi`](../hidapi/), and the device
lock in [`platform/posix`](../posix/).

Install [`70-open-blood.rules`](../../../resources/packaging/linux/70-open-blood.rules)
in `/etc/udev/rules.d/` and replug the mouse to open it without root.

The [D-Bus service](dbus/README.md) carries the service protocol for GUI
clients on the session bus.
