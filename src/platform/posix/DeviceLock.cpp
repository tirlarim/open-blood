module;

#include <cerrno>
#include <fcntl.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

module ob;

namespace ob {
namespace {

thread_local usize lockDepth = 0;

#if defined(__APPLE__)
inline constexpr std::string_view kMachineLockPath = "/private/tmp/com.tirlarim.openblood.device.lock";
#else
inline constexpr std::string_view kMachineLockPath = "/tmp/com.tirlarim.openblood.device.lock";
#endif

[[nodiscard]] fs::path userLockPath() {
#if defined(__APPLE__)
  std::array<char, PATH_MAX> directory{};
  const auto length = confstr(_CS_DARWIN_USER_TEMP_DIR, directory.data(), directory.size());
  if (length == 0 || length > directory.size()) {
    throw DeviceError("Could not find the user temporary directory for the device lock.");
  }
  // Keep older OpenBlood builds and the C prototype on the same lock.
  return fs::path{directory.data()} / "bloody-a70.lock";
#else
  // The per-user runtime directory is private to the user and cleared at logout.
  if (const auto* runtime = std::getenv("XDG_RUNTIME_DIR"); runtime && fs::path{runtime}.is_absolute()) {
    return fs::path{runtime} / "open-blood-device.lock";
  }
  return fs::path{"/tmp"} / std::format("open-blood-device-{}.lock", getuid());
#endif
}

i32 openUserLock() {
  const auto path = userLockPath();
  const auto fd = open(path.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
  if (fd < 0) {
    throw DeviceError("Could not open the device lock: {}.", std::error_code(errno, std::generic_category()).message());
  }
  return fd;
}

i32 openMachineLock() {
  // Open an existing lock without O_CREAT: Linux protected_regular refuses to create over
  // a file that another user owns in a sticky directory such as /tmp.
  const std::string path{kMachineLockPath};
  constexpr auto flags = O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK;
  auto fd = open(path.c_str(), flags);
  if (fd < 0 && errno == ENOENT) {
    fd = open(path.c_str(), flags | O_CREAT, 0644);
  }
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
