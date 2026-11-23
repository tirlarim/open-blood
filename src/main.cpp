#include "bloody_a70/status.hpp"

#include <fmt/format.h>

#include <cstdio>
#include <string_view>

namespace {

using bloody_a70::ConnectionState;
using bloody_a70::DeviceStatus;

void print_status(const DeviceStatus& device) {
  std::string_view state;
  switch (device.state) {
    case ConnectionState::ready:
      state = "ready";
      break;
    case ConnectionState::detected:
      state = "detected";
      break;
    case ConnectionState::bootloader:
      state = "bootloader";
      break;
  }

  const std::string_view reported_name = device.usb_product;
  const std::string_view name = reported_name.empty() ? "Bloody USB device" : reported_name;
  fmt::print("{} [{:04x}:{:04x}]: {}\n", name, device.vendor_id, device.product_id, state);
  if (device.identity) {
    const auto& identity = *device.identity;
    fmt::print("  Protocol family: A70 (0x{:04x})\n"
               "  Configuration usage: ff32:{:04x}\n"
               "  Firmware version: 0x{:02x}\n",
               identity.firmware_family, identity.configuration_usage, identity.firmware_version);
  }
  if (device.location_id) {
    fmt::print("  USB location: 0x{:08x}\n", *device.location_id);
  }
  if (!device.detail.empty()) {
    fmt::print("  {}\n", device.detail);
  }
}

}  // namespace

int main(int argc, char** argv) {
  constexpr std::string_view usage = "Usage: bloody-a70 [status]\n";
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    fmt::print("{}", usage);
    return 0;
  }
  if (argc > 2 || (argc == 2 && std::string_view{argv[1]} != "status")) {
    fmt::print(stderr, "{}", usage);
    return 2;
  }

  const auto devices = bloody_a70::scan_devices();
  if (!devices) {
    fmt::print(stderr, "{}\n", devices.error());
    return 1;
  }
  if (devices->empty()) {
    fmt::print("Bloody A70 is not visible to macOS.\n");
    return 0;
  }
  for (const auto& device : *devices) {
    print_status(device);
  }
  return 0;
}
