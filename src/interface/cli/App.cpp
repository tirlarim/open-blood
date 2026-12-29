module;

#include <cstdio>
#include <fmt/format.h>
#include <fmt/ranges.h>

module ob.cli;

import ob;

namespace ob {
namespace {

bool isFlashInterrupted() {
  return isConsoleInterrupted();
}

template <typename Action>
  requires std::invocable<const Action&>
auto withFlashInterrupts(const Action& action) {
  const InterruptHandlers handlers;
  return std::invoke(action);
}

void checkBackupInterruption() {
  if (isFlashInterrupted()) {
    throw BackupError("Flash backup interrupted.");
  }
}

i32 runCommand(const BackupCommand& command) {
  const auto& path = command.path;
  std::error_code error;
  // symlink_status also reports a dangling link at the destination.
  if (const auto existing = fs::symlink_status(path, error); fs::exists(existing)) {
    throw BackupError("Backup destination already exists: {}.", path);
  }
  if (error && error != std::errc::no_such_file_or_directory) {
    throw BackupError("Could not check backup destination {}: {}.", path, error.message());
  }

  withFlashInterrupts([&] {
    const auto image = readFlashBackup(isFlashInterrupted);
    checkBackupInterruption();
    writeBackupFile(path, image, checkBackupInterruption);
    fmt::println("Saved {} bytes after two matching reads to {}", image.size(), path);
  });
  return 0;
}

i32 runCommand(const StatusCommand& /*unused*/) {
  const auto devices = scanDevices();
  if (devices.empty()) {
    fmt::println("No supported Bloody mouse is visible to {}.", kOperatingSystem);
  }
  for (const auto& device : devices) {
    device.printStatus();
  }
  return 0;
}

i32 runCommand(const ResetCommand& /*unused*/) {
  withFlashInterrupts([] { resetSettings(isFlashInterrupted); });
  fmt::println("The CPI and button settings are back to their defaults. The mouse restarted in normal mode.");
  return 0;
}

i32 runCommand(const RestartCommand& /*unused*/) {
  restartDevice(RestartAction::restart).printStatus();
  return 0;
}

i32 runCommand(const EnterBootloaderCommand& /*unused*/) {
  withFlashInterrupts([] { return restartDevice(RestartAction::enterBootloader, isFlashInterrupted); }).printStatus();
  return 0;
}

// Uses the only model with bundled firmware for the mode, so previews work without a mouse.
// With several candidates, the connected mouse selects the model.
template <typename Identify>
  requires std::invocable<const Identify&>
std::string bundledFirmwareModel(const FlashFormat mode, const Identify& identify) {
  std::vector<std::string_view> models;
  for (const auto& profile : bundledDeviceCatalog().profiles()) {
    if (std::ranges::any_of(
            profile.flashLayouts, [&](const FlashLayout& layout) { return layout.format == mode && layout.recoveryImage; })) {
      models.push_back(profile.id);
    }
  }
  if (models.size() == 1) {
    return std::string{models.front()};
  }
  if (auto model = identify()) {
    return std::move(*model);
  }
  throw DeviceError("Could not select the bundled firmware. Connect one supported mouse or pass a verified FIRMWARE image.");
}

RecoveryImage withPatch(RecoveryImage image, const FirmwarePatch* patch) {
  return patch ? image.patched(*patch) : image;
}

std::string patchNote(const RecoveryImage& image) {
  return image.patch() ? fmt::format(" with the {} patch ({})", image.patch()->argument, image.patch()->label) : std::string{};
}

RecoveryImage recoveryImage(const RecoverCommand& command) {
  if (!command.path.empty()) {
    return withPatch(RecoveryImage::load(bundledDeviceCatalog(), command.path, command.mode), command.patch);
  }
  return withPatch(bundledRecoveryImage(bundledFirmwareModel(command.mode, identifyRecoveryModel), command.mode), command.patch);
}

RecoveryImage recoveryImage(const SwitchModeCommand& command) {
  if (!command.path.empty()) {
    return withPatch(RecoveryImage::load(bundledDeviceCatalog(), command.path, command.mode), command.patch);
  }
  const auto connectedModel = []() -> std::optional<std::string> {
    const auto statuses = scanDevices();
    if (statuses.size() != 1 || !statuses.front().identity) {
      return std::nullopt;
    }
    return statuses.front().identity->modelId;
  };
  return withPatch(bundledRecoveryImage(bundledFirmwareModel(command.mode, connectedModel), command.mode), command.patch);
}

i32 runCommand(const RecoverCommand& command) {
  const auto image = recoveryImage(command);
  const auto& model = image.device().modelName;
  if (!command.apply) {
    fmt::println(
        "Verified {} {} firmware 0x{:02x}. {} flash blocks match the WorkShop capture{}. Use --apply to recover.",
        model,
        image.modeName(),
        image.layout().firmwareVersion,
        image.reports().size() - 2,
        image.patch() ? fmt::format(" before the {} patch", image.patch()->argument) : std::string{});
    return 0;
  }
  fmt::println(stderr, "Keep the {} connected until recovery completes.", model);
  withFlashInterrupts([&] { recoverFirmware(image, isFlashInterrupted); });
  fmt::println(
      "The {} restarted in normal mode with {} firmware 0x{:02x}{}.",
      model,
      image.modeName(),
      image.layout().firmwareVersion,
      patchNote(image));
  return 0;
}

i32 runCommand(const SwitchModeCommand& command) {
  const auto image = recoveryImage(command);
  const auto& model = image.device().modelName;
  if (!command.apply) {
    fmt::println(
        "Verified {} {} firmware{}. Use --apply to switch modes and load factory settings.", model, image.modeName(), patchNote(image));
    return 0;
  }
  fmt::println(stderr, "Keep the {} connected while it switches programming modes.", model);
  const auto switched = withFlashInterrupts([&] { return switchProgrammingMode(image, isFlashInterrupted); });
  if (switched) {
    fmt::println("The {} restarted in {}{} with factory settings.", model, image.modeName(), patchNote(image));
  } else {
    fmt::println("The {} is already running {} firmware.", model, image.modeName());
  }
  return 0;
}

i32 runCommand(const ButtonSlotsCommand& /*unused*/) {
  const auto result = readButtonSlots();
  fmt::println("Firmware family code: 0x{:04x}", result.firmwareFamily);
  fmt::println("Slot  Raw value");
  for (const auto& slot : result.slots) {
    fmt::println("0x{:02x}  0x{:02x}", slot.id, std::to_integer<u8>(slot.value));
  }
  return 0;
}

i32 runCommand(const ClickProgrammingCommand& /*unused*/) {
  const auto programming = withFlashInterrupts([] { return readClickProgramming(isFlashInterrupted); });
  const auto printAssignments = [](const ClickAssignments& assignments, const ClickKeyLocks& keyLocks) {
    for (usize index = 0; index < assignments.size(); ++index) {
      fmt::println(
          "  {}: {}{}",
          kProgrammableClickModes[index],
          clickPresetName(assignments[index]),
          keyLocks[index] ? " (WorkShop sequence: stops keyboard assignments until restart; save a button, Key Response, or a lighting effect to replace it)" : "");
    }
  };
  fmt::println("1: Default click mode (fixed)");
  fmt::println("Factory click assignments{}", programming.custom && programming.custom->enabled ? "" : " (in use)");
  printAssignments(programming.factory, {});
  if (programming.custom) {
    fmt::println("Custom click assignments ({})", programming.custom->enabled ? "in use" : "disabled");
    printAssignments(programming.custom->assignments, programming.custom->keyLocks);
    fmt::println("  Left/right button swap: {}", programming.custom->swappedButtons ? "enabled" : "disabled");
  }
  return 0;
}

i32 runCommand(const ClickProgrammingSetCommand& command) {
  withFlashInterrupts([&] { saveClickProgramming(command.change, isFlashInterrupted); });
  if (const auto* assignment = std::get_if<ClickPresetChange>(&command.change)) {
    fmt::println("Saved and applied {} for {}.", clickPresetName(assignment->preset), kProgrammableClickModes[assignment->modeIndex]);
  } else {
    fmt::println(
        "Left/right button swap: {} (saved and applied)", std::get<ClickSwapChange>(command.change).enabled ? "enabled" : "disabled");
  }
  return 0;
}

i32 runCommand(const ButtonsCommand& command) {
  const auto assignments = withFlashInterrupts([&] { return readButtonAssignments(command.profile, isFlashInterrupted); });
  fmt::println("Button profile {} ({})", assignments.tableIndex + 1, assignments.customProfile ? "custom" : "factory");
  for (usize index = 0; index < assignments.inputs.size(); ++index) {
    fmt::println("  {:<11} {}", kButtonInputNames[index], assignments.inputs[index].action);
  }
  return 0;
}

i32 runCommand(const ButtonSetCommand& command) {
  withFlashInterrupts([&] { saveButtonAssignment(command.input, command.action, isFlashInterrupted); });
  fmt::println("Saved and applied assignment for {}", kButtonInputNames[std::to_underlying(command.input)]);
  return 0;
}

i32 runCommand(const ButtonProfileSelectCommand& command) {
  withFlashInterrupts([&] { selectButtonProfile(command.profile, isFlashInterrupted); });
  fmt::println("Active button profile: {}", command.profile + 1);
  return 0;
}

i32 runCommand(const ButtonProfilesCommand& /*unused*/) {
  const auto profiles = withFlashInterrupts([] { return readButtonProfileStatus(isFlashInterrupted); });
  for (usize index = 0; index < kButtonProfileLimit; ++index) {
    auto state = "enabled";
    if (index >= profiles.storedCount) {
      state = "not stored";
    } else if (index >= profiles.enabledCount) {
      state = "disabled";
    }
    fmt::println("Profile {}: {}{}", index + 1, state, index == profiles.activeIndex ? " (active)" : "");
  }
  return 0;
}

i32 runCommand(const ButtonProfileCountSetCommand& command) {
  const auto index = withFlashInterrupts([&] { return saveButtonProfileCount(command.enabledCount, isFlashInterrupted); });
  fmt::println("Enabled button profiles: {}", command.enabledCount);
  fmt::println("Active button profile: {}", index + 1);
  return 0;
}

i32 runCommand(const ButtonProfileTriggerCommand& /*unused*/) {
  const auto trigger = withFlashInterrupts([] { return readButtonProfileTrigger(isFlashInterrupted); });
  fmt::println("Mouse profile trigger: {}", trigger ? kButtonInputNames[std::to_underlying(*trigger)] : "none");
  return 0;
}

i32 runCommand(const ButtonProfileTriggerSetCommand& command) {
  withFlashInterrupts([&] { saveButtonProfileTrigger(command.input, isFlashInterrupted); });
  fmt::println("Mouse profile trigger: {} (saved and applied)", kButtonInputNames[std::to_underlying(command.input)]);
  return 0;
}

i32 runCommand(const KeyResponseCommand& /*unused*/) {
  const auto response = withFlashInterrupts([] { return readSavedKeyResponse(isFlashInterrupted); });
  fmt::println("Saved Key Response: {} ms ({} button profile)", response.milliseconds, response.customProfile ? "custom" : "factory");
  return 0;
}

i32 runCommand(const KeyResponseSetCommand& command) {
  withFlashInterrupts([&] { saveKeyResponse(command.milliseconds, isFlashInterrupted); });
  fmt::println("Saved and applied Key Response: {} ms", command.milliseconds);
  return 0;
}

i32 runCommand(const BrightnessSetCommand& command) {
  withFlashInterrupts([&] { saveBrightness(command.level, isFlashInterrupted); });
  fmt::println("Brightness: {}/{} (saved)", command.level, kMaxBrightness);
  return 0;
}

i32 runCommand(const LightingCommand& /*unused*/) {
  const auto status = withFlashInterrupts([] { return readLighting(isFlashInterrupted); });
  fmt::println("Brightness: {}/{}", status.activeBrightness, kMaxBrightness);
  if (!status.savedBrightness) {
    fmt::println("Saved brightness: unavailable");
  } else if (status.savedBrightness != status.activeBrightness) {
    fmt::println("Saved brightness: {}/{}", *status.savedBrightness, kMaxBrightness);
  }
  fmt::println("Saved effect: {}", status.savedEffect ? lightingEffectName(*status.savedEffect) : "unknown");
  if (status.wheelColorPatch) {
    fmt::println("Firmware patch: {} (includes {})", kWheelColorPatch, kSmoothPalettePatch);
  } else if (status.smoothPalettePatch) {
    fmt::println("Firmware patch: {}", kSmoothPalettePatch);
  }
  if (status.savedChannels) {
    fmt::println("Saved channels (smooth-palette patch):");
    for (usize channel = 0; channel < status.savedChannels->size(); ++channel) {
      const auto& settings = (*status.savedChannels)[channel];
      fmt::println(
          "  {:<5} {:<8} speed {:>3}  phase {:>3}  range {:>3}-{:<3}",
          kLightingChannelNames[channel],
          lightingCurveName(settings.curve),
          settings.speed,
          settings.phase,
          settings.low,
          settings.high);
    }
  } else if (status.savedPalette) {
    std::vector<std::string> colors;
    std::ranges::transform(*status.savedPalette, std::back_inserter(colors), [](const LightingColor& color) {
      return fmt::format("{:02x}{:02x}{:02x}", color.red, color.green, color.blue);
    });
    fmt::println("Saved colors: {}", fmt::join(colors, " "));
  }
  if (status.savedWave && *status.savedWave != LightingWave::fade) {
    fmt::println("Saved Breathing wave: {} (smooth-palette patch)", lightingWaveName(*status.savedWave));
  }
  if (status.savedSpeed && *status.savedSpeed != 0) {
    fmt::println("Saved Breathing speed: {} (smooth-palette patch)", *status.savedSpeed);
  }
  return 0;
}

i32 runCommand(const LightingEffectSetCommand& command) {
  withFlashInterrupts([&] { saveLightingEffect(command.effect, isFlashInterrupted); });
  fmt::println("Saved and applied effect: {}", lightingEffectName(command.effect));
  return 0;
}

i32 runCommand(const LightingColorSetCommand& command) {
  withFlashInterrupts([&] { applyLightingColor(command.color, isFlashInterrupted); });
  fmt::println(
      "Lighting color: {:02x}{:02x}{:02x} (until the mouse reconnects or lighting-color-reset)",
      command.color.red,
      command.color.green,
      command.color.blue);
  return 0;
}

i32 runCommand(const LightingPaletteSetCommand& command) {
  withFlashInterrupts([&] { saveLightingPalette(command.palette, isFlashInterrupted); });
  fmt::println(
      "Saved the lighting colors. With a palette firmware patch, Neon Glare cycles through them; with smooth-palette, "
      "Breathing fades through them.");
  return 0;
}

i32 runCommand(const LightingSpeedSetCommand& command) {
  withFlashInterrupts([&] { saveLightingSpeed(command.speed, isFlashInterrupted); });
  if (command.speed == 0) {
    fmt::println("Saved the stock Breathing speed.");
  } else {
    fmt::println("Saved Breathing speed {} of {}.", command.speed, kMaxLightingSpeed);
  }
  return 0;
}

i32 runCommand(const LightingWaveSetCommand& command) {
  withFlashInterrupts([&] { saveLightingWave(command.wave, isFlashInterrupted); });
  fmt::println("Saved and applied Breathing with the {} wave.", lightingWaveName(command.wave));
  return 0;
}

i32 runCommand(const LightingChannelSetCommand& command) {
  withFlashInterrupts([&] { saveLightingChannel(command.channel, command.change, isFlashInterrupted); });
  fmt::println("Saved and applied Breathing with separate channels; changed {}.", kLightingChannelNames[command.channel]);
  return 0;
}

i32 runCommand(const LightingColorResetCommand& /*unused*/) {
  withFlashInterrupts([] { resetLightingColor(isFlashInterrupted); });
  fmt::println("Restored the saved lighting effect and colors.");
  return 0;
}

i32 runCommand(const WheelColorCommand& /*unused*/) {
  const auto status = withFlashInterrupts([] { return readWheelColors(isFlashInterrupted); });
  if (status.patch) {
    fmt::println("Firmware patch: {}", kWheelColorPatch);
  } else {
    fmt::println("Firmware patch: none. The wheel shows the stock colors; install the patch with");
    fmt::println("  bloody switch-mode MODE --patch {} --apply", kWheelColorPatch);
  }
  const auto& colors = status.saved.value_or(kStockWheelColors);
  for (usize slot = 0; slot < colors.size(); ++slot) {
    fmt::println("Slot {}: {:02x}{:02x}00{}", slot + 1, colors[slot].red, colors[slot].green, status.saved ? "" : " (stock)");
  }
  return 0;
}

i32 runCommand(const WheelColorSetCommand& command) {
  withFlashInterrupts([&] { saveWheelColor(command.slot, command.color, isFlashInterrupted); });
  fmt::println("Saved and applied wheel slot {}: {:02x}{:02x}00", command.slot + 1, command.color.red, command.color.green);
  return 0;
}

i32 runCommand(const WheelColorResetCommand& /*unused*/) {
  withFlashInterrupts([] { resetWheelColors(isFlashInterrupted); });
  fmt::println("Restored the stock scroll wheel colors.");
  return 0;
}

i32 runCommand(const ReportingRateCommand& /*unused*/) {
  const auto rates = withFlashInterrupts([] { return readReportingRateStatus(isFlashInterrupted); });
  const auto printRate = [](const std::string_view label, const std::optional<u16> code) {
    if (!code) {
      fmt::println("{} reporting rate: unavailable", label);
    } else if (const auto rate = decodeReportingRate(*code)) {
      fmt::println("{} reporting rate: {} Hz", label, *rate);
    } else {
      fmt::println("{} reporting rate: unknown (code 0x{:02x})", label, *code);
    }
  };
  printRate("Active", rates.liveCode);
  printRate("Saved", rates.savedCode);
  return 0;
}

i32 runCommand(const ReportingRateSetCommand& command) {
  withFlashInterrupts([&] { saveReportingRate(command.hertz, isFlashInterrupted); });
  fmt::println("Saved and applied reporting rate: {} Hz", command.hertz);
  return 0;
}

i32 runCommand(const SensorCalibrationCommand& /*unused*/) {
  const auto status = withFlashInterrupts([] { return readSensorCalibrationStatus(isFlashInterrupted); });
  const auto printLevel = [](const std::string_view label, const SensorCalibration calibration) {
    if (calibration.manual) {
      fmt::println("{} sensor calibration: level {} (manual)", label, calibration.level);
    } else {
      fmt::println("{} sensor calibration: default (manual level {} kept)", label, calibration.level);
    }
  };
  printLevel("Active", status.active);
  if (status.saved) {
    printLevel("Saved", *status.saved);
  } else {
    fmt::println("Saved sensor calibration: unavailable");
  }
  return 0;
}

i32 runCommand(const SensorCalibrationSetCommand& command) {
  withFlashInterrupts([&] { saveSensorCalibration(command.level, isFlashInterrupted); });
  fmt::println("Saved and applied sensor calibration level {}", command.level);
  return 0;
}

i32 runCommand(const SensorCalibrationDefaultCommand&) {
  withFlashInterrupts([&] { saveDefaultSensorCalibration(isFlashInterrupted); });
  fmt::println("Saved and applied the default sensor calibration");
  return 0;
}

i32 runCommand(const SensorCalibrationAutoCommand& command) {
  const auto level = withFlashInterrupts([&] {
    fmt::println(stderr, "Put the mouse on the surface you want to calibrate. Press Enter to start, or Ctrl+C to cancel.");
    waitForCalibrationEnter();
    return measureSensorCalibration(
        [] {
          fmt::println(stderr, "Move the mouse in a Z on the tracking surface, then press Enter.");
          waitForCalibrationEnter();
        },
        command.save,
        isFlashInterrupted);
  });
  if (command.save) {
    fmt::println("Measured, saved, and applied sensor calibration level {}", level);
  } else {
    fmt::println("Measured sensor calibration level {}", level);
  }
  return 0;
}

i32 runCommand(const CpiProfileCommand& command) {
  withFlashInterrupts([&] {
    if (command.showRaw) {
      fmt::print("{}", formatRawCpiProfile(readSavedCpiProfile(isFlashInterrupted)));
    } else {
      fmt::print("{}", formatCpiProfileStatus(readCpiProfileStatus(isFlashInterrupted)));
    }
  });
  return 0;
}

i32 runCommand(const CpiSelectCommand& command) {
  withFlashInterrupts([&] { selectCpiPreset(command.presetIndex, isFlashInterrupted); });
  fmt::println("Active CPI preset: {}", command.presetIndex + 1);
  return 0;
}

i32 runCommand(const CpiStartupCommand& command) {
  withFlashInterrupts([&] { saveStartupCpiPreset(command.presetIndex, isFlashInterrupted); });
  fmt::println("Saved startup CPI preset: {}", command.presetIndex + 1);
  return 0;
}

i32 runCommand(const CpiSetCommand& command) {
  withFlashInterrupts([&] { saveCpiPreset(command.presetIndex, CpiAxes{.x = command.xCpi, .y = command.yCpi}, isFlashInterrupted); });
  fmt::println("Saved CPI preset {}: {} x {} CPI", command.presetIndex + 1, command.xCpi, command.yCpi);
  return 0;
}

i32 runCommand(const CpiPresetAvailabilityCommand& command) {
  withFlashInterrupts([&] { setCpiPresetEnabled(command.presetIndex, command.enabled, isFlashInterrupted); });
  fmt::println("Saved CPI preset {} as {}", command.presetIndex + 1, command.enabled ? "enabled" : "disabled");
  return 0;
}

i32 runCommand(const CpiCustomCommand& command) {
  withFlashInterrupts([&] { setCustomCpiEnabled(command.enabled, isFlashInterrupted); });
  fmt::println("Saved CPI profile source: {}", command.enabled ? "custom" : "factory");
  return 0;
}

i32 runCommand(const TraceShowCommand& command) {
  fmt::print("{}", formatHidTrace(readHidTraceFile(command.path)));
  return 0;
}

i32 runCommand(const CommandLineExit& exit) {
  return exit.code;
}

}  // namespace

i32 App::run(const i32 argc, const char* const* argv) const {
  const auto commandLine = parseCommandLine(argc, argv);
  return std::visit([](const auto& command) { return runCommand(command); }, commandLine);
}

}  // namespace ob
