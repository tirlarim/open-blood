#include "pch.h"

#include "App.hpp"
#include "device/Status.hpp"

#include <CLI/CLI.hpp>

namespace bloody_a70 {
namespace {

void printStatus(const DeviceStatus& device) {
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

  const std::string_view reportedName = device.usbProduct;
  const std::string_view name = reportedName.empty() ? "Bloody USB device" : reportedName;
  fmt::println("{} [{:04x}:{:04x}]: {}", name, device.vendorId, device.productId, state);
  if (device.identity) {
    const auto& identity = *device.identity;
    fmt::println(
        "  Protocol family: A70 (0x{:04x})\n"
        "  Configuration usage: ff32:{:04x}\n"
        "  Firmware version: 0x{:02x}",
        identity.firmwareFamily,
        identity.configurationUsage,
        identity.firmwareVersion);
  }
  if (device.locationId) {
    fmt::println("  USB location: 0x{:08x}", *device.locationId);
  }
  if (!device.detail.empty()) {
    fmt::println("  {}", device.detail);
  }
}

}  // namespace

i32 App::run(const i32 argc, const char* const* argv) const {
  CLI::App cli{"Inspect an A4Tech Bloody A70 on macOS", "bloody-a70"};
  cli.require_subcommand(0, 1);
  cli.add_subcommand("status", "Show USB presence and read the device identity");
  cli.footer(
      "Runs status when no subcommand is supplied.\n"
      "Exit codes: 0 = scan complete, 1 = scan failure, 2 = invalid arguments.");
  try {
    cli.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return cli.exit(error) == 0 ? 0 : 2;
  }

  const auto devices = scanDevices();
  if (devices.empty()) {
    fmt::println("Bloody A70 is not visible to macOS.");
  }
  for (const auto& device : devices) {
    printStatus(device);
  }
  return 0;
}

}  // namespace bloody_a70
