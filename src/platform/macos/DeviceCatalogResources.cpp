#include "Error/DeviceError.hpp"
#include "core/device/DeviceCatalog.hpp"
#include <mach-o/dyld.h>

namespace ob {
namespace {

fs::path catalogDirectory() {
  std::vector<char> path(1024);
  auto size = static_cast<u32>(path.size());
  if (_NSGetExecutablePath(path.data(), &size) != 0) {
    path.resize(size);
    if (_NSGetExecutablePath(path.data(), &size) != 0) {
      throw DeviceError("Could not locate the executable and its device catalog.");
    }
  }
  return fs::canonical(path.data()).parent_path() / "resources";
}

}  // namespace

const DeviceCatalog& bundledDeviceCatalog() {
  static const auto catalog = [] {
    const auto resources = catalogDirectory();
    return DeviceCatalog::load(resources / "devices.json", resources / "firmware.json");
  }();
  return catalog;
}

}  // namespace ob
