module;

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

module ob;

namespace ob {
namespace {

thread_local usize lockDepth = 0;

[[nodiscard]] fs::path machineLockPath() {
  std::array<wchar_t, MAX_PATH> data{};
  const auto length = GetEnvironmentVariableW(L"ProgramData", data.data(), static_cast<DWORD>(data.size()));
  if (length == 0 || length >= data.size()) {
    throw DeviceError("Could not find the ProgramData folder for the device lock.");
  }
  return fs::path{data.data()} / "OpenBlood" / "device.lock";
}

[[nodiscard]] HANDLE openMachineLock() {
  const auto path = machineLockPath();
  std::error_code error;
  fs::create_directories(path.parent_path(), error);
  // Another user may own the file. Reading is enough for LockFileEx.
  constexpr DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
  const auto file = CreateFileW(path.c_str(), GENERIC_READ, share, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    throw DeviceError(
        "Could not open the shared device lock {}: {}.",
        path.string(),
        std::error_code(static_cast<i32>(GetLastError()), std::system_category()).message());
  }
  return file;
}

void lockFile(const HANDLE file) {
  OVERLAPPED range{};
  if (!LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &range)) {
    const auto error = GetLastError();
    CloseHandle(file);
    if (error == ERROR_LOCK_VIOLATION) {
      throw DeviceBusyError("Another OpenBlood device command is already running.");
    }
    throw DeviceError("Could not lock the HID exchange: {}.", std::error_code(static_cast<i32>(error), std::system_category()).message());
  }
}

}  // namespace

DeviceLock::DeviceLock() : file_(nullptr) {
  // A request can call several engine operations while keeping the outer lock.
  if (lockDepth == 0) {
    const auto file = openMachineLock();
    lockFile(file);
    file_ = file;
  }
  ++lockDepth;
}

DeviceLock::~DeviceLock() {
  --lockDepth;
  // Closing the handle releases the lock.
  if (file_) {
    CloseHandle(file_);
  }
}

}  // namespace ob
