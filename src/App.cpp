#include "pch.h"
#include "App.hpp"
#include "commons/FileDescriptor.hpp"
#include "device/FlashBackup.hpp"
#include "device/Status.hpp"
#include <CLI/CLI.hpp>
#include <absl/cleanup/cleanup.h>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <system_error>
#include <utility>

namespace ob {
namespace {

class BackupError final : public TracedBaseError {
public:
  template <typename... Args>
  explicit BackupError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

volatile std::sig_atomic_t backupInterrupted = 0;

void interruptBackup(i32) {
  backupInterrupted = 1;
}

struct sigaction installBackupHandler(i32 signal) {
  struct sigaction action{};
  action.sa_handler = interruptBackup;
  sigemptyset(&action.sa_mask);
  struct sigaction previous{};
  if (sigaction(signal, &action, &previous) != 0) {
    throw BackupError("Could not install the backup interrupt handler: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return previous;
}

void checkBackupInterruption() {
  if (backupInterrupted != 0) {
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

void backUpFlash(const std::string& path) {
  if (path.empty()) {
    throw BackupError("The backup path is empty.");
  }
  struct stat existing{};
  if (lstat(path.c_str(), &existing) == 0) {
    throw BackupError("Backup destination already exists: {}.", path);
  }
  if (errno != ENOENT) {
    throw BackupError("Could not check backup destination {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }

  backupInterrupted = 0;
  const auto previousInterrupt = installBackupHandler(SIGINT);
  const auto restoreInterrupt = absl::Cleanup([&] { sigaction(SIGINT, &previousInterrupt, nullptr); });
  const auto previousTermination = installBackupHandler(SIGTERM);
  const auto restoreTermination = absl::Cleanup([&] { sigaction(SIGTERM, &previousTermination, nullptr); });

  const auto image = readFlashBackup([] { return backupInterrupted != 0; });
  checkBackupInterruption();
  writeBackup(path, image);
  fmt::println("Saved {} bytes after two matching reads to {}", image.size(), path);
}

}  // namespace

i32 App::run(const i32 argc, const char* const* argv) const {
  CLI::App cli{"Inspect supported Bloody mice on macOS", "bloody-a70"};
  cli.require_subcommand(0, 1);
  cli.add_subcommand("status", "Show USB presence and read the device identity");
  std::string backupPath;
  auto* backup = cli.add_subcommand("backup", "Save two matching reads of the device flash to a new file");
  backup->add_option("PATH", backupPath, "Destination for the raw flash image")->required();
  cli.footer(
      "Runs status when no subcommand is supplied.\n"
      "Exit codes: 0 = success, 1 = operation failed, 2 = invalid arguments.");
  try {
    cli.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return cli.exit(error) == 0 ? 0 : 2;
  }

  if (backup->parsed()) {
    backUpFlash(backupPath);
    return 0;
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
