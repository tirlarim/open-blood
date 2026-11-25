#include "Status.hpp"
#include "ButtonAssignments.hpp"
#include "ButtonSlots.hpp"
#include "ClickProgramming.hpp"
#include "Config.hpp"
#include "CpiProfile.hpp"
#include "DeviceCatalog.hpp"
#include "Error/DeviceError.hpp"
#include "FirmwareRecovery.hpp"
#include "FlashBackup.hpp"
#include "HidDevice.hpp"
#include "KeyResponse.hpp"
#include "Lighting.hpp"
#include "ReportingRate.hpp"
#include "SensorCalibration.hpp"
#include "commons/CFPtr.hpp"
#include "commons/FileDescriptor.hpp"
#include "commons/RegistryObject.hpp"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <concepts>
#include <fcntl.h>
#include <functional>
#include <hidapi/hidapi.h>
#include <limits.h>
#include <limits>
#include <mach/mach_error.h>
#include <string>
#include <sys/file.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <utility>

namespace ob {
namespace {

[[nodiscard]] std::optional<u32> unsignedProperty(CFTypeRef value) {
  if (value == nullptr || CFGetTypeID(value) != CFNumberGetTypeID()) {
    return std::nullopt;
  }
  i64 number = 0;
  if (!CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &number) || number < 0 ||
      std::cmp_greater(number, std::numeric_limits<u32>::max())) {
    return std::nullopt;
  }
  return static_cast<u32>(number);
}

[[nodiscard]] CFPtr<CFTypeRef> registryProperty(io_registry_entry_t service, CFStringRef key) {
  return CFPtr<CFTypeRef>{IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, kNilOptions)};
}

[[nodiscard]] std::optional<u64> registryEntryId(const io_registry_entry_t service) {
  u64 id{};
  if (IORegistryEntryGetRegistryEntryID(service, &id) != KERN_SUCCESS) {
    return std::nullopt;
  }
  return id;
}

[[nodiscard]] std::string usbProductName(io_registry_entry_t service) {
  const auto name = registryProperty(service, CFSTR("USB Product Name"));
  if (!name || CFGetTypeID(name.get()) != CFStringGetTypeID()) {
    return {};
  }

  // USB string descriptors contain at most 126 UTF-16 code units.
  std::array<char, 512> utf8{};
  if (!CFStringGetCString(static_cast<CFStringRef>(name.get()), utf8.data(), utf8.size(), kCFStringEncodingUTF8)) {
    return {};
  }
  return utf8.data();
}

std::vector<DeviceStatus> enumerateUsbDevices(const DeviceCatalog catalog = kDeviceCatalog) {
  const auto* matching = IOServiceMatching("IOUSBHostDevice");
  if (matching == nullptr) {
    throw DeviceError("Could not create a USB device filter.");
  }

  io_iterator_t iterator = IO_OBJECT_NULL;
  const auto result = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iterator);
  if (result != KERN_SUCCESS) {
    throw DeviceError("Enumerating USB devices: {} (0x{:08x})", mach_error_string(result), static_cast<u32>(result));
  }
  const RegistryObject devices(iterator);

  std::vector<DeviceStatus> statuses;
  while (const auto entry = IOIteratorNext(devices.get())) {
    const RegistryObject service(entry);
    const auto vendor = unsignedProperty(registryProperty(entry, CFSTR("idVendor")).get());
    const auto product = unsignedProperty(registryProperty(entry, CFSTR("idProduct")).get());
    if (!vendor || !product || !std::in_range<u16>(*vendor) || !std::in_range<u16>(*product)) {
      continue;
    }

    const auto vendorId = static_cast<u16>(*vendor);
    const auto productId = static_cast<u16>(*product);
    const bool inBootloader = isKnownBootloader(catalog, vendorId, productId);
    if (!inBootloader && !findDeviceProfile(catalog, vendorId, productId)) {
      continue;
    }
    statuses.push_back(
        DeviceStatus{
            .vendorId = vendorId,
            .productId = productId,
            .locationId = unsignedProperty(registryProperty(entry, CFSTR("locationID")).get()),
            .registryEntryId = registryEntryId(entry),
            .usbProduct = usbProductName(entry),
            .state = inBootloader ? ConnectionState::bootloader : ConnectionState::detected,
            .identity = std::nullopt,
            .detail = inBootloader ? "Bootloader USB ID detected." : "HID configuration interface unavailable.",
        });
  }
  return statuses;
}

class DeviceLock : private NonCopyable {
public:
  DeviceLock() : lock_(openLockFile()) {
    if (flock(lock_.get(), LOCK_EX | LOCK_NB) != 0) {
      const auto error = errno;
      if (error == EWOULDBLOCK) {
        throw DeviceError("Another Bloody device command is already running.");
      }
      throw DeviceError("Could not lock the HID exchange: {}.", std::error_code(error, std::generic_category()).message());
    }
  }

private:
  static i32 openLockFile() {
    std::array<char, PATH_MAX> directory{};
    const auto length = confstr(_CS_DARWIN_USER_TEMP_DIR, directory.data(), directory.size());
    if (length == 0 || length > directory.size()) {
      throw DeviceError("Could not find the user temporary directory for the device lock.");
    }
    // Share the lock with the C prototype so their feature exchanges cannot overlap.
    const auto path = fs::path{directory.data()} / "bloody-a70.lock";
    const auto fd = open(path.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
      throw DeviceError("Could not open the device lock: {}.", std::error_code(errno, std::generic_category()).message());
    }
    return fd;
  }

  FileDescriptor lock_;
};

struct ConfigurationInterface {
  HidConnection connection;
  u16 usage;
};

class HidDevices : private NonCopyable {
public:
  explicit HidDevices(const u16 vendorId) {
    initializeHidApi();
    devices_.reset(hid_enumerate(vendorId, 0));
  }

  [[nodiscard]] std::optional<ConfigurationInterface> find(const DeviceStatus& status, const DeviceProfile& profile) const {
    if (status.state == ConnectionState::bootloader) {
      return std::nullopt;
    }
    return findMatching(status, [&](const hid_device_info& entry) { return profile.acceptsConfiguration(entry.usage_page, entry.usage); });
  }

  [[nodiscard]] std::optional<ConfigurationInterface> findBootloader(const DeviceStatus& status) const {
    return findMatching(status, [](const hid_device_info&) { return true; });
  }

private:
  template <typename Predicate>
    requires std::predicate<const Predicate&, const hid_device_info&>
  [[nodiscard]] std::optional<ConfigurationInterface> findMatching(const DeviceStatus& status, const Predicate& matchesUsage) const {
    if (!status.locationId) {
      return std::nullopt;
    }
    std::optional<ConfigurationInterface> match;
    std::string_view matchedPath;
    for (auto* entry = devices_.get(); entry; entry = entry->next) {
      if (entry->product_id != status.productId || !entry->path || entry->path == matchedPath || !matchesUsage(*entry)) {
        continue;
      }
      auto connection = [&]() -> std::optional<HidConnection> {
        try {
          return HidConnection(entry->path);
        } catch (const HidError& error) {
          Logger::debug("{}", getExceptionChain(error));
          return std::nullopt;
        }
      }();
      if (!connection || connection->locationId() != status.locationId) {
        continue;
      }
      if (match) {
        throw DeviceError("Several HID interfaces match this device.");
      }
      matchedPath = entry->path;
      match = ConfigurationInterface{std::move(*connection), entry->usage};
    }
    return match;
  }

  std::unique_ptr<hid_device_info, decltype(&hid_free_enumeration)> devices_{nullptr, hid_free_enumeration};
};

void identifyDevice(DeviceStatus& status, const HidDevices& hidDevices, const DeviceProfile& profile) {
  try {
    auto match = hidDevices.find(status, profile);
    if (!match) {
      return;
    }
    const HidDevice device(std::move(match->connection), match->usage);
    status.identity = device.readIdentity(profile);
    status.state = ConnectionState::ready;
    status.detail.clear();
  } catch (const DeviceError& error) {
    // A device can disconnect or reject identification after USB enumeration.
    status.detail = error.message();
    Logger::debug("{}", getExceptionChain(error));
  }
}

struct SelectedDevice {
  DeviceStatus status;
  const DeviceProfile& profile;
};

SelectedDevice singleNormalDevice(const std::string_view description, const DeviceCatalog catalog = kDeviceCatalog) {
  auto statuses = enumerateUsbDevices(catalog);
  std::erase_if(statuses, [](const DeviceStatus& status) { return status.state == ConnectionState::bootloader; });
  if (statuses.size() != 1) {
    throw DeviceError("{} requires exactly one supported mouse in normal mode. Found {}.", description, statuses.size());
  }
  auto& status = statuses.front();
  const auto& profile = *findDeviceProfile(catalog, status.vendorId, status.productId);
  return {std::move(status), profile};
}

std::optional<DeviceStatus> reconnectedDevice(const DeviceProfile& profile, const DeviceStatus& previous) {
  auto statuses = enumerateUsbDevices(std::array{&profile});
  const auto fresh = std::ranges::find(statuses, previous.locationId, &DeviceStatus::locationId);
  if (fresh == statuses.end() || !fresh->registryEntryId || fresh->registryEntryId == previous.registryEntryId) {
    return std::nullopt;
  }
  if (fresh->state == ConnectionState::detected) {
    const HidDevices hidDevices(profile.vendorId);
    identifyDevice(*fresh, hidDevices, profile);
    if (fresh->state != ConnectionState::ready) {
      return std::nullopt;
    }
  }
  return std::move(*fresh);
}

std::optional<DeviceStatus> waitForBootloader(const DeviceProfile& profile, const DeviceStatus& previous, const bool requireNewEntry) {
  const auto deadline = std::chrono::steady_clock::now() + kBootloaderReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    auto statuses = enumerateUsbDevices(std::array{&profile});
    const auto fresh = std::ranges::find(statuses, previous.locationId, &DeviceStatus::locationId);
    if (fresh != statuses.end() && fresh->state == ConnectionState::bootloader && fresh->registryEntryId &&
        (!requireNewEntry || fresh->registryEntryId != previous.registryEntryId)) {
      const HidDevices hidDevices(profile.vendorId);
      if (hidDevices.findBootloader(*fresh)) {
        return std::move(*fresh);
      }
    }
    std::this_thread::sleep_for(kResetReconnectInterval);
  }
  return std::nullopt;
}

template <typename Operation>
  requires std::invocable<const Operation&, const HidDevice&, const DeviceProfile&>
auto withMatchingDevice(const DeviceProfile& profile, const DeviceStatus& status, const Operation& operation) {
  const HidDevices hidDevices(profile.vendorId);
  auto match = hidDevices.find(status, profile);
  if (!match) {
    throw DeviceError("The mouse's HID configuration interface is unavailable to macOS.");
  }
  const HidDevice device(std::move(match->connection), match->usage);
  return std::invoke(operation, device, profile);
}

template <typename Operation>
  requires std::invocable<const Operation&, const HidDevice&, const DeviceProfile&>
auto withSingleDevice(const std::string_view description, const Operation& operation) {
  const auto [status, profile] = singleNormalDevice(description);
  const DeviceLock lock;
  return withMatchingDevice(profile, status, operation);
}

}  // namespace

void DeviceStatus::printStatus() const {
  std::string_view stateName;
  switch (state) {
    case ConnectionState::ready:
      stateName = "ready";
      break;
    case ConnectionState::detected:
      stateName = "detected";
      break;
    case ConnectionState::bootloader:
      stateName = "bootloader";
      break;
  }

  const std::string_view name = usbProduct.empty() ? "Bloody USB device" : std::string_view{usbProduct};
  fmt::println("{} [{:04x}:{:04x}]: {}", name, vendorId, productId, stateName);
  if (identity) {
    fmt::println(
        "  Protocol family: {} (0x{:04x})\n"
        "  Configuration usage: {:04x}:{:04x}\n"
        "  Firmware version: 0x{:02x}",
        identity->modelName,
        identity->firmwareFamily,
        identity->configurationPage,
        identity->configurationUsage,
        identity->firmwareVersion);
  }
  if (locationId) {
    fmt::println("  USB location: 0x{:08x}", *locationId);
  }
  if (!detail.empty()) {
    fmt::println("  {}", detail);
  }
}

std::vector<DeviceStatus> scanDevices() {
  auto statuses = enumerateUsbDevices();
  if (std::ranges::none_of(statuses, [](const DeviceStatus& status) { return status.state == ConnectionState::detected; })) {
    return statuses;
  }

  const DeviceLock lock;
  for (auto& status : statuses) {
    if (status.state == ConnectionState::detected) {
      const auto& profile = *findDeviceProfile(kDeviceCatalog, status.vendorId, status.productId);
      const HidDevices hidDevices(status.vendorId);
      identifyDevice(status, hidDevices, profile);
    }
  }
  return statuses;
}

std::vector<std::byte> readFlashBackup(const std::function<bool()>& cancelled) {
  return withSingleDevice(
      "Flash backup", [&](const HidDevice& device, const DeviceProfile& profile) { return device.readFlashBackup(profile, cancelled); });
}

void resetSettings(const std::function<bool()>& cancelled) {
  const DeviceLock lock;
  const auto [before, profile] = singleNormalDevice("Resetting settings");
  if (!before.locationId || !before.registryEntryId) {
    throw DeviceError("Could not identify the mouse's USB connection before reset.");
  }
  withMatchingDevice(profile, before, [&](const HidDevice& device, const DeviceProfile& deviceProfile) {
    device.resetSettings(deviceProfile, cancelled);
  });

  bool sawBootloader = false;
  const auto deadline = std::chrono::steady_clock::now() + kResetReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (const auto after = reconnectedDevice(profile, before)) {
      if (after->state == ConnectionState::ready) {
        return;
      }
      sawBootloader = true;
    }
    std::this_thread::sleep_for(kResetReconnectInterval);
  }
  if (sawBootloader) {
    throw DeviceError("Settings were reset, but the mouse returned in bootloader mode. Run bloody status.");
  }
  throw DeviceError("Settings were reset, but the mouse did not reconnect in normal mode. Run bloody status.");
}

namespace {

DeviceStatus restartSelectedDevice(
    const DeviceProfile& profile,
    DeviceStatus before,
    const RestartAction action,
    const std::function<bool()>& cancelled) {
  const bool enterBootloader = action == RestartAction::enterBootloader;
  if (!before.locationId || !before.registryEntryId) {
    throw DeviceError("Could not identify the mouse's USB connection before restart.");
  }
  if (cancelled && cancelled()) {
    throw DeviceError("Restart cancelled.");
  }

  std::optional<std::string> interruptedRestart;
  if (before.state == ConnectionState::bootloader) {
    if (enterBootloader) {
      throw DeviceError("The mouse is already in bootloader mode. Run bloody status.");
    }
    for (usize attempt = 0;; ++attempt) {
      try {
        const HidDevices hidDevices(profile.vendorId);
        auto match = hidDevices.findBootloader(before);
        if (!match) {
          throw DeviceError("The A70 bootloader HID interface is unavailable to macOS. Check USB passthrough in UTM.");
        }
        const HidDevice device(std::move(match->connection), 0);
        device.verifyA70Bootloader();
        device.restart();
        break;
      } catch (const HidError&) {
        if (attempt >= kRecoveryRetries) {
          throw;
        }
        auto fresh = waitForBootloader(profile, before, true);
        if (!fresh) {
          throw;
        }
        before = std::move(*fresh);
      }
    }
  } else {
    withMatchingDevice(profile, before, [&](const HidDevice& device, const DeviceProfile& deviceProfile) {
      const auto identity = device.readIdentity(deviceProfile);
      if (enterBootloader) {
        const auto verified = std::ranges::any_of(kA70RecoveryProfiles, [&](const A70RecoveryProfile& recovery) {
          return identity.configurationUsage == recovery.configurationUsage && identity.firmwareVersion == recovery.firmwareVersion;
        });
        if (!verified) {
          throw DeviceError(
              "Bootloader entry is unverified for HID usage 0x{:04x} and firmware 0x{:02x}.",
              identity.configurationUsage,
              identity.firmwareVersion);
        }
        if (cancelled && cancelled()) {
          throw DeviceError("Bootloader entry cancelled.");
        }
        device.requestA70Bootloader();
      }
      try {
        device.restart();
      } catch (const HidError& error) {
        interruptedRestart = error.message();
      }
    });
  }

  const auto deadline = std::chrono::steady_clock::now() + kResetReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    auto after = reconnectedDevice(profile, before);
    if (after) {
      if (enterBootloader && after->state != ConnectionState::bootloader) {
        throw DeviceError("The mouse restarted in normal mode. Run bloody status.");
      }
      return std::move(*after);
    }
    std::this_thread::sleep_for(kResetReconnectInterval);
  }
  if (interruptedRestart) {
    throw HidError("Restarting the mouse: {}", *interruptedRestart);
  }
  throw DeviceError("The mouse did not reconnect on the same USB port after restart. Run bloody status.");
}

void recoverSelectedA70(
    const DeviceProfile& profile,
    DeviceStatus current,
    const A70RecoveryImage& image,
    const std::function<bool()>& cancelled) {
  if (!current.locationId || !current.registryEntryId) {
    throw DeviceError("Could not identify the bootloader USB connection.");
  }

  usize firstReport = 0;
  bool writeInterrupted = false;
  for (usize attempt = 0;; ++attempt) {
    const auto interruption = [&]() -> std::optional<RecoveryWriteInterruption> {
      const HidDevices hidDevices(profile.vendorId);
      auto target = hidDevices.findBootloader(current);
      if (!target) {
        throw DeviceError("The A70 bootloader HID interface is unavailable to macOS. Check USB passthrough in UTM.");
      }
      try {
        const HidDevice bootloader(std::move(target->connection), 0);
        const auto progress = bootloader.writeRecoveryFirmware(image, firstReport, writeInterrupted ? std::function<bool()>{} : cancelled);
        writeInterrupted = writeInterrupted || progress.has_value();
        return progress;
      } catch (const HidError& error) {
        return RecoveryWriteInterruption{firstReport, error.message()};
      }
    }();
    if (!interruption) {
      break;
    }
    const auto reportIndex = interruption->reportIndex;
    auto fresh = attempt < kRecoveryRetries ? waitForBootloader(profile, current, true) : std::nullopt;
    if (!fresh) {
      throw HidError("Recovery stopped at write report {} of {}: {}", reportIndex + 1, image.reports().size() - 1, interruption->detail);
    }
    // Replay the interrupted sector from its erase report. The final marker can be sent again on its own.
    firstReport = reportIndex - reportIndex % kA70RecoveryBlocksPerSector;
    current = std::move(*fresh);
    Logger::info("Bootloader reconnected at report {}. Starting again from report {}.", reportIndex + 1, firstReport + 1);
  }

  const auto deadline = std::chrono::steady_clock::now() + kRecoveryReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (const auto after = reconnectedDevice(profile, current); after && after->identity) {
      if (after->identity->configurationUsage != image.profile().configurationUsage ||
          after->identity->firmwareVersion != image.profile().firmwareVersion) {
        throw DeviceError("The mouse restarted, but the recovered firmware or configuration usage was unexpected. Run bloody status.");
      }
      return;
    }
    std::this_thread::sleep_for(kResetReconnectInterval);
  }
  throw DeviceError("The recovery reports were sent, but the mouse did not reconnect in normal mode. Run bloody status.");
}

}  // namespace

DeviceStatus restartDevice(const RestartAction action, const std::function<bool()>& cancelled) {
  const auto& profile = kA70Profile;
  const DeviceLock lock;
  auto statuses = enumerateUsbDevices(std::array{&profile});
  if (statuses.size() != 1) {
    throw DeviceError("Restart requires exactly one supported mouse. Found {}.", statuses.size());
  }
  return restartSelectedDevice(profile, std::move(statuses.front()), action, cancelled);
}

void recoverA70(const A70RecoveryImage& image, const std::function<bool()>& cancelled) {
  const auto& profile = kA70Profile;
  const DeviceLock lock;
  auto statuses = enumerateUsbDevices(std::array{&profile});
  std::erase_if(statuses, [](const DeviceStatus& status) { return status.state != ConnectionState::bootloader; });
  if (statuses.size() != 1) {
    throw DeviceError("Recovery requires exactly one mouse in bootloader mode (09da:d022). Found {}.", statuses.size());
  }
  recoverSelectedA70(profile, std::move(statuses.front()), image, cancelled);
}

bool switchA70Mode(const A70RecoveryImage& image, const std::function<bool()>& cancelled) {
  const DeviceLock lock;
  auto [before, profile] = singleNormalDevice("Switching programming mode", std::array{&kA70Profile});
  const auto current = withMatchingDevice(profile, before, &HidDevice::readIdentity);
  if (current.configurationUsage == image.profile().configurationUsage && current.firmwareVersion == image.profile().firmwareVersion) {
    return false;
  }
  const auto loader = restartSelectedDevice(profile, std::move(before), RestartAction::enterBootloader, cancelled);
  auto ready = waitForBootloader(profile, loader, false);
  if (!ready) {
    throw DeviceError("The bootloader HID interface did not become available. Run bloody status, then bloody recover.");
  }
  // Finish the transition once the mouse is in the loader so cancellation cannot strand it there.
  recoverSelectedA70(profile, std::move(*ready), image, {});
  return true;
}

ButtonSlots readButtonSlots() {
  return withSingleDevice("Reading button slots", &HidDevice::readButtonSlots);
}

ClickProgramming readClickProgramming(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading Click Programming", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readClickProgramming(profile, cancelled);
  });
}

void saveClickProgramming(const ClickProgrammingChange& change, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving Click Programming", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveClickProgramming(profile, change, cancelled);
  });
}

ButtonAssignments readButtonAssignments(const std::optional<u8> tableIndex, const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading button assignments", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readButtonAssignments(profile, tableIndex, cancelled);
  });
}

ButtonProfileStatus readButtonProfileStatus(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading button profile availability", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readButtonProfileStatus(profile, cancelled);
  });
}

u8 saveButtonProfileCount(const u8 enabledCount, const std::function<bool()>& cancelled) {
  return withSingleDevice("Setting the enabled button profile count", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.saveButtonProfileCount(profile, enabledCount, cancelled);
  });
}

std::optional<ButtonInput> readButtonProfileTrigger(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading the button profile trigger", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readButtonProfileTrigger(profile, cancelled);
  });
}

void saveButtonProfileTrigger(const ButtonInput input, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the button profile trigger", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveButtonProfileTrigger(profile, input, cancelled);
  });
}

void selectButtonProfile(const u8 tableIndex, const std::function<bool()>& cancelled) {
  withSingleDevice("Selecting a button profile", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.selectButtonProfile(profile, tableIndex, cancelled);
  });
}

void saveButtonAssignment(const ButtonInput input, const ButtonAction action, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving a button assignment", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveButtonAssignment(profile, input, action, cancelled);
  });
}

KeyResponse readSavedKeyResponse(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading saved Key Response", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readSavedKeyResponse(profile, cancelled);
  });
}

void saveKeyResponse(const u8 milliseconds, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving Key Response", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveKeyResponse(profile, milliseconds, cancelled);
  });
}

LightingStatus readLighting(const std::function<bool()>& cancelled) {
  return withSingleDevice(
      "Reading lighting", [&](const HidDevice& device, const DeviceProfile& profile) { return device.readLighting(profile, cancelled); });
}

void saveBrightness(const u8 level, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving brightness", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveBrightness(profile, level, cancelled);
  });
}

void saveLightingEffect(const LightingEffect effect, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving lighting effect", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingEffect(profile, effect, cancelled);
  });
}

SavedCpiProfile readSavedCpiProfile(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading the saved CPI profile", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readSavedCpiProfile(profile, cancelled);
  });
}

CpiProfileStatus readCpiProfileStatus(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading the CPI profile", [&](const HidDevice& device, const DeviceProfile& profile) {
    auto saved = device.readSavedCpiProfile(profile, cancelled);
    std::optional<u8> active;
    bool cpiOverride = false;
    try {
      if (const auto live = device.readLiveCpiStatus()) {
        active = live->presetIndex;
        cpiOverride = live->cpiOverride;
      }
    } catch (const DeviceError& error) {
      Logger::warning("{}", getExceptionChain(error));
    }
    if (cancelled && cancelled()) {
      throw DeviceError("CPI profile read interrupted.");
    }
    return CpiProfileStatus{.saved = std::move(saved), .activePresetIndex = active, .cpiOverride = cpiOverride};
  });
}

ReportingRateStatus readReportingRateStatus(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading the reporting rate", [&](const HidDevice& device, const DeviceProfile& profile) {
    const auto saved = device.readSavedCpiProfile(profile, cancelled);
    ReportingRateStatus status;
    if (saved.source == CpiProfileSource::custom && saved.custom) {
      status.savedCode = saved.custom->reportRateCode;
    } else if (saved.source == CpiProfileSource::factory) {
      status.savedCode = saved.factory.reportRateCode;
    }
    if (const auto live = device.readLiveCpiStatus()) {
      status.liveCode = live->reportRateCode;
    }
    if (cancelled && cancelled()) {
      throw DeviceError("Reporting rate read interrupted.");
    }
    return status;
  });
}

void saveReportingRate(const u16 hertz, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the reporting rate", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveReportingRate(profile, hertz, cancelled);
  });
}

SensorCalibrationStatus readSensorCalibrationStatus(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readSensorCalibrationStatus(profile, cancelled);
  });
}

void saveSensorCalibration(const u8 level, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveSensorCalibration(profile, level, cancelled);
  });
}

u8 measureSensorCalibration(const std::function<void()>& waitForMovement, const bool save, const std::function<bool()>& cancelled) {
  return withSingleDevice("Measuring sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    const auto level = device.measureSensorCalibration(profile, waitForMovement, cancelled);
    if (save) {
      device.saveSensorCalibration(profile, level, cancelled);
    }
    return level;
  });
}

void selectCpiPreset(const usize presetIndex, const std::function<bool()>& cancelled) {
  withSingleDevice("Selecting a CPI preset", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.selectCpiPreset(profile, presetIndex, cancelled);
  });
}

void saveStartupCpiPreset(const usize presetIndex, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving a startup CPI preset", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveStartupCpiPreset(profile, presetIndex, cancelled);
  });
}

void saveCpiPreset(const usize presetIndex, const CpiAxes cpi, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving a CPI preset", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveCpiPreset(profile, presetIndex, cpi, cancelled);
  });
}

void setCpiPresetEnabled(const usize presetIndex, const bool enabled, const std::function<bool()>& cancelled) {
  withSingleDevice("Changing CPI preset availability", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.setCpiPresetEnabled(profile, presetIndex, enabled, cancelled);
  });
}

void setCustomCpiEnabled(const bool enabled, const std::function<bool()>& cancelled) {
  withSingleDevice("Changing the CPI profile source", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.setCustomCpiEnabled(profile, enabled, cancelled);
  });
}

}  // namespace ob
