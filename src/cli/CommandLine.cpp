#include "pch.h"
#include "CommandLine.hpp"
#include "device/Config.hpp"
#include "device/Lighting.hpp"
#include <CLI/CLI.hpp>
#include <algorithm>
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
  i32 keyResponseMilliseconds{};
  u16 xCpi{};
  u16 yCpi{};
  u16 reportRateHertz{};
  i32 sensorCalibrationLevel{};
  i32 brightnessLevel{};
  std::string effectName;
  bool saveSensorCalibration{};
  CLI::App cli{"Inspect supported Bloody mice on macOS", "bloody"};
  cli.require_subcommand(0, 1);
  cli.add_subcommand("status", "Show USB presence and read the device identity");
  const auto* buttonSlots = cli.add_subcommand("button-slots", "Read raw button slot data");
  const auto* keyResponse = cli.add_subcommand("key-response", "Read the Key Response delay saved in the mouse");
  auto* brightnessSet = cli.add_subcommand("brightness-set", "Save and apply the lighting brightness");
  brightnessSet->add_option("LEVEL", brightnessLevel, "Lighting brightness (0 turns off all lighting)")
      ->required()
      ->check(CLI::Range(0, static_cast<i32>(kMaxBrightness)));
  const auto* lighting = cli.add_subcommand("lighting", "Show lighting brightness and the saved effect");
  auto* effectSet = cli.add_subcommand("lighting-effect-set", "Save and apply a lighting effect");
  constexpr auto effectArguments = [] {
    std::array<std::string_view, kLightingEffects.size()> names{};
    std::ranges::transform(kLightingEffects, names.begin(), &LightingEffectOption::argument);
    return names;
  }();
  effectSet->add_option("EFFECT", effectName, "Lighting effect preset")->required()->check(CLI::IsMember(effectArguments));
  const auto* reportingRate = cli.add_subcommand("report-rate", "Show the active and saved reporting rates");
  auto* reportingRateSet = cli.add_subcommand("report-rate-set", "Save and apply the reporting rate");
  reportingRateSet->add_option("HZ", reportRateHertz, "Reporting rate in hertz")->required()->check(CLI::IsMember(kReportingRates));
  const auto* sensorCalibration = cli.add_subcommand("calibration", "Show the active and saved sensor calibration levels");
  auto* sensorCalibrationSet = cli.add_subcommand("calibration-set", "Save and apply a manual sensor calibration level");
  sensorCalibrationSet->add_option("LEVEL", sensorCalibrationLevel, "Manual calibration level")
      ->required()
      ->check(CLI::Range(static_cast<i32>(kMinSensorCalibrationLevel), static_cast<i32>(kMaxSensorCalibrationLevel)));
  auto* sensorCalibrationAuto = cli.add_subcommand("calibration-auto", "Measure a sensor calibration level interactively");
  sensorCalibrationAuto->add_flag("--save", saveSensorCalibration, "Apply and save the measured level");
  auto* keyResponseSet = cli.add_subcommand("key-response-set", "Save and apply the Key Response delay");
  keyResponseSet->add_option("MS", keyResponseMilliseconds, "Key Response delay in milliseconds")
      ->required()
      ->check(CLI::Range(0, static_cast<i32>(kMaxKeyResponseMilliseconds)));
  const auto* cpiProfile = cli.add_subcommand("cpi-profile", "Show the active CPI preset and settings saved in flash");
  auto* cpiSelect = cli.add_subcommand("cpi-select", "Select an enabled CPI preset until the mouse restarts");
  auto* cpiStartup = cli.add_subcommand("cpi-startup", "Save an enabled custom CPI preset for power-on");
  auto* cpiSet = cli.add_subcommand("cpi-set", "Save X and Y values for a custom CPI preset");
  auto* cpiEnable = cli.add_subcommand("cpi-enable", "Enable the next disabled custom CPI preset");
  auto* cpiDisable = cli.add_subcommand("cpi-disable", "Disable the last enabled custom CPI preset");
  for (auto* command : {cpiSelect, cpiStartup, cpiSet, cpiEnable, cpiDisable}) {
    command->add_option("PRESET", presetNumber, "Preset number shown by cpi-profile")
        ->required()
        ->check(CLI::Range(1, static_cast<i32>(kMaxCpiPresets)));
  }
  cpiSet->add_option("X", xCpi, "X-axis CPI in steps of 100")->required()->check(CLI::Range(kCpiStep, kMaxCpi));
  cpiSet->add_option("Y", yCpi, "Y-axis CPI in steps of 100 (defaults to X)")->check(CLI::Range(kCpiStep, kMaxCpi));
  auto* cpiCustom = cli.add_subcommand("cpi-custom", "Choose the saved CPI profile source");
  cpiCustom->require_subcommand(1, 1);
  const auto* enableCustom = cpiCustom->add_subcommand("enable", "Use the custom CPI profile after reconnecting");
  cpiCustom->add_subcommand("disable", "Use the factory CPI profile after reconnecting");
  auto* raw = cli.add_subcommand("raw", "Show raw device data for debugging");
  raw->require_subcommand(1, 1);
  const auto* rawCpiProfile = raw->add_subcommand("cpi-profile", "Show the raw words of the saved CPI presets");
  auto* backup = cli.add_subcommand("backup", "Save two matching reads of the device flash to a new file");
  const auto* reset = cli.add_subcommand("reset", "Switch to factory CPI and button profiles and restart the mouse");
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
  if (reset->parsed()) {
    return ResetCommand{};
  }
  if (buttonSlots->parsed()) {
    return ButtonSlotsCommand{};
  }
  if (keyResponse->parsed()) {
    return KeyResponseCommand{};
  }
  if (keyResponseSet->parsed()) {
    return KeyResponseSetCommand{.milliseconds = static_cast<u8>(keyResponseMilliseconds)};
  }
  if (brightnessSet->parsed()) {
    return BrightnessSetCommand{.level = static_cast<u8>(brightnessLevel)};
  }
  if (lighting->parsed()) {
    return LightingCommand{};
  }
  if (effectSet->parsed()) {
    return LightingEffectSetCommand{.effect = std::ranges::find(kLightingEffects, effectName, &LightingEffectOption::argument)->effect};
  }
  if (reportingRate->parsed()) {
    return ReportingRateCommand{};
  }
  if (reportingRateSet->parsed()) {
    return ReportingRateSetCommand{.hertz = reportRateHertz};
  }
  if (sensorCalibration->parsed()) {
    return SensorCalibrationCommand{};
  }
  if (sensorCalibrationSet->parsed()) {
    return SensorCalibrationSetCommand{.level = static_cast<u8>(sensorCalibrationLevel)};
  }
  if (sensorCalibrationAuto->parsed()) {
    return SensorCalibrationAutoCommand{.save = saveSensorCalibration};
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
  if (cpiSet->parsed()) {
    return CpiSetCommand{.presetIndex = static_cast<usize>(presetNumber - 1), .xCpi = xCpi, .yCpi = yCpi == 0 ? xCpi : yCpi};
  }
  if (cpiEnable->parsed() || cpiDisable->parsed()) {
    return CpiPresetAvailabilityCommand{.presetIndex = static_cast<usize>(presetNumber - 1), .enabled = cpiEnable->parsed()};
  }
  if (cpiCustom->parsed()) {
    return CpiCustomCommand{.enabled = enableCustom->parsed()};
  }
  if (rawCpiProfile->parsed()) {
    return CpiProfileCommand{.showRaw = true};
  }
  return StatusCommand{};
}

}  // namespace ob
