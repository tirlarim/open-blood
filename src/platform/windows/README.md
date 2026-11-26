# Windows adapters

Windows USB discovery lists the configuration manager's `USB` devices.
`UsbLocation` encodes `DEVPKEY_Device_LocationPaths` as a location that
stays the same across reconnects and walks from a HIDAPI interface path to
its USB device. The last arrival time of the device node identifies a
connection. `DeviceLock` locks `%ProgramData%\OpenBlood\device.lock`
with `LockFileEx`. HID report transport is shared in
[`platform/hidapi`](../hidapi/).
