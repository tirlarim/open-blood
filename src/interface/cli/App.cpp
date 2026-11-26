#include "App.hpp"
#include "CommandLine.hpp"
#include "CpiProfileOutput.hpp"
#include "core/application/FlashBackup.hpp"
#include "core/application/Status.hpp"
#include "core/device/ButtonAssignments.hpp"
#include "core/device/ButtonSlots.hpp"
#include "core/device/ClickProgramming.hpp"
#include "core/device/CpiProfile.hpp"
#include "core/device/DeviceCatalog.hpp"
#include "core/device/FirmwareRecovery.hpp"
#include "core/device/KeyResponse.hpp"
#include "core/device/Lighting.hpp"
#include "core/device/ReportingRate.hpp"
#include "core/device/SensorCalibration.hpp"
#include "error/BackupError.hpp"
#include "error/DeviceError.hpp"
#include "platform/macos/DeviceCatalogResources.hpp"
#include "platform/posix/FileDescriptor.hpp"
#include <absl/cleanup/cleanup.h>
#include <cerrno>
#include <concepts>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>
#include <poll.h>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace ob {
namespace {

volatile std::sig_atomic_t flashInterrupted = 0;

void interruptFlashOperation(i32) {
  flashInterrupted = 1;
}

bool isFlashInterrupted() {
  return flashInterrupted != 0;
}

struct sigaction installFlashInterruptHandler(i32 signal) {
  struct sigaction action{};
  action.sa_handler = interruptFlashOperation;
  sigemptyset(&action.sa_mask);
  struct sigaction previous{};
  if (sigaction(signal, &action, &previous) != 0) {
    throw DeviceError("Could not install a flash interrupt handler: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return previous;
}

template <typename Action>
  requires std::invocable<const Action&>
auto withFlashInterrupts(const Action& action) {
  flashInterrupted = 0;
  const auto previousInterrupt = installFlashInterruptHandler(SIGINT);
  const auto restoreInterrupt = absl::Cleanup([&] { sigaction(SIGINT, &previousInterrupt, nullptr); });
  const auto previousTermination = installFlashInterruptHandler(SIGTERM);
  const auto restoreTermination = absl::Cleanup([&] { sigaction(SIGTERM, &previousTermination, nullptr); });
  return std::invoke(action);
}

void checkBackupInterruption() {
  if (isFlashInterrupted()) {
    throw BackupError("Flash backup interrupted.");
  }
}

void writeBackup(const std::string& path, const std::span<const std::byte> image) {
  std::string temporary = path + ".partial.XXXXXX";
  FileDescriptor file(mkstemp(temporary.data()));
  if (file.get() < 0) {
    throw BackupError(
        "Could not create a temporary backup next to {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }
  auto removePartial = absl::Cleanup([&] { unlink(temporary.c_str()); });

  usize written = 0;
  while (written < image.size()) {
    checkBackupInterruption();
    const auto size = write(file.get(), image.data() + written, image.size() - written);
    if (size < 0 && errno == EINTR) {
      continue;
    }
    if (size <= 0) {
      const auto error = size == 0 ? EIO : errno;
      throw BackupError("Could not write backup {}: {}.", path, std::error_code(error, std::generic_category()).message());
    }
    written += static_cast<usize>(size);
  }
  if (fsync(file.get()) != 0) {
    throw BackupError("Could not sync backup {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }
  if (file.close() != 0) {
    throw BackupError("Could not close backup {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }

  checkBackupInterruption();
  if (renamex_np(temporary.c_str(), path.c_str(), RENAME_EXCL) != 0) {
    throw BackupError("Could not publish backup {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }
  std::move(removePartial).Cancel();
}

i32 runCommand(const BackupCommand& command) {
  const auto& path = command.path;
  struct stat existing{};
  if (lstat(path.c_str(), &existing) == 0) {
    throw BackupError("Backup destination already exists: {}.", path);
  }
  if (errno != ENOENT) {
    throw BackupError("Could not check backup destination {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }

  withFlashInterrupts([&] {
    const auto image = readFlashBackup(isFlashInterrupted);
    checkBackupInterruption();
    writeBackup(path, image);
    fmt::println("Saved {} bytes after two matching reads to {}", image.size(), path);
  });
  return 0;
}

i32 runCommand(const StatusCommand& /*unused*/) {
  const auto devices = scanDevices();
  if (devices.empty()) {
    fmt::println("No supported Bloody mouse is visible to macOS.");
  }
  for (const auto& device : devices) {
    device.printStatus();
  }
  return 0;
}

i32 runCommand(const ResetCommand& /*unused*/) {
  withFlashInterrupts([] { resetSettings(isFlashInterrupted); });
  fmt::println("Factory CPI and button profiles loaded. The mouse restarted in normal mode.");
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

RecoveryImage recoveryImage(const RecoverCommand& command) {
  if (!command.path.empty()) {
    return RecoveryImage::load(bundledDeviceCatalog(), command.path, command.mode);
  }
  return bundledRecoveryImage(bundledFirmwareModel(command.mode, identifyRecoveryModel), command.mode);
}

RecoveryImage recoveryImage(const SwitchModeCommand& command) {
  if (!command.path.empty()) {
    return RecoveryImage::load(bundledDeviceCatalog(), command.path, command.mode);
  }
  const auto connectedModel = []() -> std::optional<std::string> {
    const auto statuses = scanDevices();
    if (statuses.size() != 1 || !statuses.front().identity) {
      return std::nullopt;
    }
    return statuses.front().identity->modelId;
  };
  return bundledRecoveryImage(bundledFirmwareModel(command.mode, connectedModel), command.mode);
}

i32 runCommand(const RecoverCommand& command) {
  const auto image = recoveryImage(command);
  const auto& model = image.device().modelName;
  if (!command.apply) {
    fmt::println(
        "Verified {} {} firmware 0x{:02x}. {} flash blocks match the WorkShop capture. Use --apply to recover.",
        model,
        image.modeName(),
        image.layout().firmwareVersion,
        image.reports().size() - 2);
    return 0;
  }
  fmt::println(stderr, "Keep the {} connected until recovery completes.", model);
  withFlashInterrupts([&] { recoverFirmware(image, isFlashInterrupted); });
  fmt::println("The {} restarted in normal mode with {} firmware 0x{:02x}.", model, image.modeName(), image.layout().firmwareVersion);
  return 0;
}

i32 runCommand(const SwitchModeCommand& command) {
  const auto image = recoveryImage(command);
  const auto& model = image.device().modelName;
  if (!command.apply) {
    fmt::println("Verified {} {} firmware. Use --apply to switch modes and load factory settings.", model, image.modeName());
    return 0;
  }
  fmt::println(stderr, "Keep the {} connected while it switches programming modes.", model);
  const auto switched = withFlashInterrupts([&] { return switchProgrammingMode(image, isFlashInterrupted); });
  if (switched) {
    fmt::println("The {} restarted in {} with factory settings.", model, image.modeName());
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
  const auto printAssignments = [](const ClickAssignments& assignments) {
    for (usize index = 0; index < assignments.size(); ++index) {
      fmt::println("  {}: {}", kProgrammableClickModes[index], clickPresetName(assignments[index]));
    }
  };
  fmt::println("1: Default click mode (fixed)");
  fmt::println("Factory click assignments{}", programming.custom && programming.custom->enabled ? "" : " (in use)");
  printAssignments(programming.factory);
  if (programming.custom) {
    fmt::println("Custom click assignments ({})", programming.custom->enabled ? "in use" : "disabled");
    printAssignments(programming.custom->assignments);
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
  return 0;
}

i32 runCommand(const LightingEffectSetCommand& command) {
  withFlashInterrupts([&] { saveLightingEffect(command.effect, isFlashInterrupted); });
  fmt::println("Saved and applied effect: {}", lightingEffectName(command.effect));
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
    fmt::println("{} sensor calibration: level {} ({})", label, calibration.level, calibration.manual ? "manual" : "preset");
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

void waitForCalibrationEnter() {
  pollfd input{.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
  while (!isFlashInterrupted()) {
    // Use a bounded wait so a signal between checking the flag and polling still cancels.
    const auto ready = poll(&input, 1, 100);
    if (ready == 0 || (ready < 0 && errno == EINTR)) {
      continue;
    }
    if (ready < 0) {
      throw DeviceError("Could not wait for calibration input: {}.", std::error_code(errno, std::generic_category()).message());
    }
    if (isFlashInterrupted()) {
      break;
    }

    char character{};
    const auto count = read(STDIN_FILENO, &character, sizeof(character));
    if (count == 0) {
      throw DeviceError("Sensor calibration cancelled because input closed.");
    }
    if (count < 0 && errno != EINTR) {
      throw DeviceError("Could not read calibration input: {}.", std::error_code(errno, std::generic_category()).message());
    }
    if (count == 1 && character == '\n') {
      return;
    }
  }
  throw DeviceError("Sensor calibration interrupted.");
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

i32 runCommand(const CommandLineExit& exit) {
  return exit.code;
}

}  // namespace

i32 App::run(const i32 argc, const char* const* argv) const {
  const auto commandLine = parseCommandLine(argc, argv);
  return std::visit([](const auto& command) { return runCommand(command); }, commandLine);
}

}  // namespace ob
