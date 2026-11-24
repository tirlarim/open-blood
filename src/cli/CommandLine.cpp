#include "pch.h"
#include "CommandLine.hpp"
#include "device/Config.hpp"
#include <CLI/CLI.hpp>
#include <filesystem>
#include <utility>

namespace ob {
namespace {

std::string validateBackupParent(const std::string& value) {
  const fs::path path{value};
  if (!path.has_filename()) {
    return "Expected a file name.";
  }
  const auto parent = path.parent_path();
  return CLI::ExistingDirectory(parent.empty() ? "." : parent.string());
}

}  // namespace

ParsedCommandLine parseCommandLine(const i32 argc, const char* const* argv) {
  std::string backupPath;
  i32 presetNumber{};
  CLI::App cli{"Inspect supported Bloody mice on macOS", "bloody"};
  cli.require_subcommand(0, 1);
  cli.add_subcommand("status", "Show USB presence and read the device identity");
  const auto* buttonSlots = cli.add_subcommand("button-slots", "Read raw button slot data");
  const auto* cpiProfile = cli.add_subcommand("cpi-profile", "Show the active CPI preset and settings saved in flash");
  auto* cpiSelect = cli.add_subcommand("cpi-select", "Select an enabled CPI preset until the mouse restarts");
  auto* cpiStartup = cli.add_subcommand("cpi-startup", "Save an enabled custom CPI preset for power-on");
  for (auto* command : {cpiSelect, cpiStartup}) {
    command->add_option("PRESET", presetNumber, "Preset number shown by cpi-profile")
        ->required()
        ->check(CLI::Range(1, static_cast<i32>(kMaxCpiPresets)));
  }
  auto* raw = cli.add_subcommand("raw", "Show raw device data for debugging");
  raw->require_subcommand(1, 1);
  const auto* rawCpiProfile = raw->add_subcommand("cpi-profile", "Show the raw words of the saved CPI presets");
  auto* backup = cli.add_subcommand("backup", "Save two matching reads of the device flash to a new file");
  backup->add_option("PATH", backupPath, "New file in an existing directory")
      ->required()
      ->check(validateBackupParent)
      ->check(CLI::NonexistentPath);
  cli.footer(
      "Runs status when no subcommand is supplied.\n"
      "Exit codes: 0 = success, 1 = operation failed, 2 = invalid arguments.");
  try {
    cli.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return CommandLineExit{cli.exit(error) == 0 ? 0 : 2};
  }

  if (backup->parsed()) {
    return BackupCommand{std::move(backupPath)};
  }
  if (buttonSlots->parsed()) {
    return ButtonSlotsCommand{};
  }
  if (cpiProfile->parsed()) {
    return CpiProfileCommand{};
  }
  if (cpiSelect->parsed()) {
    return CpiSelectCommand{.presetIndex = static_cast<usize>(presetNumber - 1)};
  }
  if (cpiStartup->parsed()) {
    return CpiStartupCommand{.presetIndex = static_cast<usize>(presetNumber - 1)};
  }
  if (rawCpiProfile->parsed()) {
    return CpiProfileCommand{.showRaw = true};
  }
  return StatusCommand{};
}

}  // namespace ob
