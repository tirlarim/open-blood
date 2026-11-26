module;

#include <absl/cleanup/cleanup.h>
#include <csignal>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <cstdlib>
#include <poll.h>
#include <unistd.h>
#endif

module ob.cli;

import ob;

namespace ob {
namespace {

volatile std::sig_atomic_t interrupted = 0;

void interruptConsole(i32 /*unused*/) {
  interrupted = 1;
}

inline constexpr auto kInputPollInterval = std::chrono::milliseconds{100};

// Nested scopes keep the handlers of the outermost one.
usize handlerDepth = 0;

#if defined(_WIN32)

using SignalHandler = void (*)(int);
SignalHandler previousInterrupt = SIG_DFL;
SignalHandler previousBreak = SIG_DFL;
SignalHandler previousTermination = SIG_DFL;

[[nodiscard]] std::string systemMessage(const DWORD error) {
  return std::error_code(static_cast<i32>(error), std::system_category()).message();
}

// Returns true for Enter. Consumes the other console input events.
[[nodiscard]] bool readConsoleEnter(const HANDLE input) {
  std::array<INPUT_RECORD, 16> records{};
  DWORD count = 0;
  if (!ReadConsoleInputW(input, records.data(), static_cast<DWORD>(records.size()), &count)) {
    throw DeviceError("Could not read calibration input: {}.", systemMessage(GetLastError()));
  }
  return std::ranges::any_of(std::span{records}.first(count), [](const INPUT_RECORD& record) {
    return record.EventType == KEY_EVENT && record.Event.KeyEvent.bKeyDown && record.Event.KeyEvent.wVirtualKeyCode == VK_RETURN;
  });
}

// Returns true for a newline in piped or redirected input.
[[nodiscard]] bool readStreamEnter(const HANDLE input) {
  DWORD available = 0;
  if (GetFileType(input) == FILE_TYPE_PIPE && !PeekNamedPipe(input, nullptr, 0, nullptr, &available, nullptr)) {
    if (GetLastError() == ERROR_BROKEN_PIPE) {
      throw DeviceError("Sensor calibration cancelled because input closed.");
    }
    throw DeviceError("Could not wait for calibration input: {}.", systemMessage(GetLastError()));
  }
  if (GetFileType(input) == FILE_TYPE_PIPE && available == 0) {
    std::this_thread::sleep_for(kInputPollInterval);
    return false;
  }
  char character{};
  DWORD count = 0;
  if (!ReadFile(input, &character, 1, &count, nullptr) && GetLastError() != ERROR_BROKEN_PIPE) {
    throw DeviceError("Could not read calibration input: {}.", systemMessage(GetLastError()));
  }
  if (count == 0) {
    throw DeviceError("Sensor calibration cancelled because input closed.");
  }
  return character == '\n';
}

#else

struct sigaction previousInterrupt{};
struct sigaction previousTermination{};

struct sigaction installHandler(const i32 signal) {
  struct sigaction action{};
  action.sa_handler = interruptConsole;
  sigemptyset(&action.sa_mask);
  struct sigaction previous{};
  if (sigaction(signal, &action, &previous) != 0) {
    throw DeviceError("Could not install a flash interrupt handler: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return previous;
}

#endif

}  // namespace

InterruptHandlers::InterruptHandlers() {
  if (handlerDepth++ != 0) {
    return;
  }
  interrupted = 0;
#if defined(_WIN32)
  // The CRT reports Ctrl+C as SIGINT and Ctrl+Break as SIGBREAK.
  previousInterrupt = std::signal(SIGINT, interruptConsole);
  previousBreak = std::signal(SIGBREAK, interruptConsole);
  previousTermination = std::signal(SIGTERM, interruptConsole);
  if (previousInterrupt == SIG_ERR || previousBreak == SIG_ERR || previousTermination == SIG_ERR) {
    --handlerDepth;
    throw DeviceError("Could not install a flash interrupt handler.");
  }
#else
  try {
    previousInterrupt = installHandler(SIGINT);
  } catch (...) {
    --handlerDepth;
    throw;
  }
  try {
    previousTermination = installHandler(SIGTERM);
  } catch (...) {
    sigaction(SIGINT, &previousInterrupt, nullptr);
    --handlerDepth;
    throw;
  }
#endif
}

InterruptHandlers::~InterruptHandlers() {
  if (--handlerDepth != 0) {
    return;
  }
#if defined(_WIN32)
  std::signal(SIGINT, previousInterrupt);
  std::signal(SIGBREAK, previousBreak);
  std::signal(SIGTERM, previousTermination);
#else
  sigaction(SIGTERM, &previousTermination, nullptr);
  sigaction(SIGINT, &previousInterrupt, nullptr);
#endif
}

bool isConsoleInterrupted() {
  return interrupted != 0;
}

void waitForCalibrationEnter() {
#if defined(_WIN32)
  const auto input = GetStdHandle(STD_INPUT_HANDLE);
  DWORD mode = 0;
  const bool console = GetConsoleMode(input, &mode) != 0;
  while (!isConsoleInterrupted()) {
    if (console) {
      // A bounded wait lets Ctrl+C cancel between checks.
      const auto ready = WaitForSingleObject(input, static_cast<DWORD>(kInputPollInterval.count()));
      if (ready == WAIT_TIMEOUT) {
        continue;
      }
      if (ready != WAIT_OBJECT_0) {
        throw DeviceError("Could not wait for calibration input: {}.", systemMessage(GetLastError()));
      }
      if (!isConsoleInterrupted() && readConsoleEnter(input)) {
        return;
      }
    } else if (readStreamEnter(input)) {
      return;
    }
  }
#else
  pollfd input{.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
  while (!isConsoleInterrupted()) {
    // Use a bounded wait so a signal between checking the flag and polling still cancels.
    const auto ready = poll(&input, 1, static_cast<i32>(kInputPollInterval.count()));
    if (ready == 0 || (ready < 0 && errno == EINTR)) {
      continue;
    }
    if (ready < 0) {
      throw DeviceError("Could not wait for calibration input: {}.", std::error_code(errno, std::generic_category()).message());
    }
    if (isConsoleInterrupted()) {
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
#endif
  throw DeviceError("Sensor calibration interrupted.");
}

void writeBackupFile(const std::string& path, const std::span<const std::byte> image, const std::function<void()>& checkInterruption) {
#if defined(_WIN32)
  const auto temporary = fs::path{path + std::format(".partial.{}", GetCurrentProcessId())};
  const auto file =
      CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    throw BackupError("Could not create a temporary backup next to {}: {}.", path, systemMessage(GetLastError()));
  }
  auto closeFile = absl::Cleanup([&] { CloseHandle(file); });
  auto removePartial = absl::Cleanup([&] { DeleteFileW(temporary.c_str()); });

  usize written = 0;
  while (written < image.size()) {
    checkInterruption();
    const auto chunk = static_cast<DWORD>(std::min<usize>(image.size() - written, std::numeric_limits<DWORD>::max()));
    DWORD size = 0;
    if (!WriteFile(file, image.data() + written, chunk, &size, nullptr) || size == 0) {
      throw BackupError("Could not write backup {}: {}.", path, systemMessage(GetLastError()));
    }
    written += size;
  }
  if (!FlushFileBuffers(file)) {
    throw BackupError("Could not sync backup {}: {}.", path, systemMessage(GetLastError()));
  }
  std::move(closeFile).Invoke();
#else
  std::string temporary = path + ".partial.XXXXXX";
  FileDescriptor file(mkstemp(temporary.data()));
  if (file.get() < 0) {
    throw BackupError(
        "Could not create a temporary backup next to {}: {}.", path, std::error_code(errno, std::generic_category()).message());
  }
  auto removePartial = absl::Cleanup([&] { unlink(temporary.c_str()); });

  usize written = 0;
  while (written < image.size()) {
    checkInterruption();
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
#endif

  checkInterruption();
  if (const auto error = renameNoReplace(temporary, path)) {
    throw BackupError("Could not publish backup {}: {}.", path, error.message());
  }
  std::move(removePartial).Cancel();
}

}  // namespace ob
