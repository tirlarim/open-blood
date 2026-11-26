#include "DeviceLock.hpp"
#include "error/DeviceError.hpp"
#include <array>
#include <cerrno>
#include <fcntl.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace ob {
namespace {

thread_local usize lockDepth = 0;

i32 openUserLock() {
  std::array<char, PATH_MAX> directory{};
  const auto length = confstr(_CS_DARWIN_USER_TEMP_DIR, directory.data(), directory.size());
  if (length == 0 || length > directory.size()) {
    throw DeviceError("Could not find the user temporary directory for the device lock.");
  }
  // Keep older OpenBlood builds and the C prototype on the same lock.
  const auto path = fs::path{directory.data()} / "bloody-a70.lock";
  const auto fd = open(path.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
  if (fd < 0) {
    throw DeviceError("Could not open the device lock: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return fd;
}

i32 openMachineLock() {
  const auto fd = open("/private/tmp/com.tirlarim.openblood.device.lock", O_CREAT | O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, 0644);
  if (fd < 0) {
    throw DeviceError("Could not open the shared device lock: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return fd;
}

void lockFile(const FileDescriptor& fd) {
  struct stat info{};
  if (fstat(fd.get(), &info) != 0 || !S_ISREG(info.st_mode)) {
    throw DeviceError("The HID lock must be a regular file.");
  }
  if (flock(fd.get(), LOCK_EX | LOCK_NB) != 0) {
    const auto error = errno;
    if (error == EWOULDBLOCK) {
      throw DeviceBusyError("Another OpenBlood device command is already running.");
    }
    throw DeviceError("Could not lock the HID exchange: {}.", std::error_code(error, std::generic_category()).message());
  }
}

}  // namespace

DeviceLock::DeviceLock() : userLock_(lockDepth == 0 ? openUserLock() : -1), machineLock_(lockDepth == 0 ? openMachineLock() : -1) {
  // A request can call several engine operations while keeping the outer lock.
  if (lockDepth == 0) {
    lockFile(userLock_);
    lockFile(machineLock_);
  }
  ++lockDepth;
}

DeviceLock::~DeviceLock() { --lockDepth; }

}  // namespace ob
