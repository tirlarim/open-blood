#include "pch.h"
#include "App.hpp"
#include "Error/BackupError.hpp"
#include "Error/DeviceError.hpp"
#include "cli/CommandLine.hpp"
#include "commons/FileDescriptor.hpp"
#include "device/ButtonSlots.hpp"
#include "device/CpiProfile.hpp"
#include "device/FlashBackup.hpp"
#include "device/Status.hpp"
#include <absl/cleanup/cleanup.h>
#include <cerrno>
#include <concepts>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <sys/stat.h>
#include <system_error>
#include <utility>

namespace ob {
namespace {

volatile std::sig_atomic_t flashReadInterrupted = 0;

void interruptFlashRead(i32) {
  flashReadInterrupted = 1;
}

bool isFlashReadInterrupted() {
  return flashReadInterrupted != 0;
}

struct sigaction installFlashReadHandler(i32 signal) {
  struct sigaction action{};
  action.sa_handler = interruptFlashRead;
  sigemptyset(&action.sa_mask);
  struct sigaction previous{};
  if (sigaction(signal, &action, &previous) != 0) {
    throw DeviceError("Could not install a flash read interrupt handler: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return previous;
}

template <typename Action>
  requires std::invocable<const Action&>
auto withFlashReadInterrupts(const Action& action) {
  flashReadInterrupted = 0;
  const auto previousInterrupt = installFlashReadHandler(SIGINT);
  const auto restoreInterrupt = absl::Cleanup([&] { sigaction(SIGINT, &previousInterrupt, nullptr); });
  const auto previousTermination = installFlashReadHandler(SIGTERM);
  const auto restoreTermination = absl::Cleanup([&] { sigaction(SIGTERM, &previousTermination, nullptr); });
  return std::invoke(action);
}

void checkBackupInterruption() {
  if (isFlashReadInterrupted()) {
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

  withFlashReadInterrupts([&] {
    const auto image = readFlashBackup(isFlashReadInterrupted);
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

i32 runCommand(const ButtonSlotsCommand& /*unused*/) {
  const auto result = readButtonSlots();
  fmt::println("Firmware family code: 0x{:04x}", result.firmwareFamily);
  fmt::println("Slot  Raw value");
  for (const auto& slot : result.slots) {
    fmt::println("0x{:02x}  0x{:02x}", slot.id, std::to_integer<u8>(slot.value));
  }
  return 0;
}

void printCpiTable(std::string_view label, const CpiTable& table) {
  fmt::println("{} ({} presets, initial preset {})", label, table.presets.size(), table.initialPresetIndex + 1);
  for (usize index = 0; index < table.presets.size(); ++index) {
    const auto& preset = table.presets[index];
    fmt::print("  {}: raw {:04x} {:04x} {:04x}", index + 1, preset.xWord, preset.yWord, preset.code);
    if (preset.measuredCpi) {
      fmt::print(" ({} x {} CPI)", *preset.measuredCpi, *preset.measuredCpi);
    }
    fmt::print("\n");
  }
}

i32 runCommand(const CpiProfileCommand& /*unused*/) {
  const auto profile = withFlashReadInterrupts([] { return readSavedCpiProfile(isFlashReadInterrupted); });
  switch (profile.source) {
    case CpiProfileSource::factory:
      fmt::println("Saved profile source: factory");
      break;
    case CpiProfileSource::custom:
      fmt::println("Saved profile source: custom");
      break;
    case CpiProfileSource::unknown:
      fmt::println("Saved profile source: unknown");
      break;
  }
  printCpiTable("Factory CPI profile", profile.factory);
  if (profile.custom) {
    const auto label = profile.source == CpiProfileSource::custom ? "Custom CPI profile (enabled)" : "Custom CPI profile (disabled)";
    printCpiTable(label, *profile.custom);
  } else {
    fmt::println("Custom CPI profile: no recognized record");
  }
  fmt::println("Individual preset enable states: unknown");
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
