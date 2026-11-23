#include "pch.h"

#include "App.hpp"
#include "device/Status.hpp"

#include <CLI/CLI.hpp>

namespace ob {

i32 App::run(const i32 argc, const char* const* argv) const {
  CLI::App cli{"Inspect supported Bloody mice on macOS", "bloody-a70"};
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
    fmt::println("No supported Bloody mouse is visible to macOS.");
  }
  for (const auto& device : devices) {
    device.printStatus();
  }
  return 0;
}

}  // namespace ob
