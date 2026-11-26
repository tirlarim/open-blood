#include "DeviceCatalogResources.hpp"
#include "core/device/DeviceCatalog.hpp"
#include "error/DeviceError.hpp"
#include <mach-o/dyld.h>

namespace ob {

fs::path bundledDeviceResourcesDirectory() {
  std::vector<char> path(1024);
  auto size = static_cast<u32>(path.size());
  if (_NSGetExecutablePath(path.data(), &size) != 0) {
    path.resize(size);
    if (_NSGetExecutablePath(path.data(), &size) != 0) {
      throw DeviceError("Could not locate the executable and its device catalog.");
    }
  }
  const auto executableDirectory = fs::canonical(path.data()).parent_path();
  const auto contents = executableDirectory.parent_path();
  if (executableDirectory.filename() == "MacOS" && contents.filename() == "Contents") {
    const auto bundleResources = contents / "Resources" / "open-blood";
    if (fs::is_regular_file(bundleResources / "devices.json")) {
      return bundleResources;
    }
  }
  return executableDirectory / "resources";
}

const DeviceCatalog& bundledDeviceCatalog() {
  static const auto catalog = [] {
    const auto resources = bundledDeviceResourcesDirectory();
    return DeviceCatalog::load(resources / "devices.json", resources / "firmware.json");
  }();
  return catalog;
}

}  // namespace ob
