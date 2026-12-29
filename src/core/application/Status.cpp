module;

#include <fmt/format.h>
#include <hidapi/hidapi.h>
// MSVC does not let importers of tlr reach the ExceptionChain formatter from its
// global module fragment, so units that log exception chains include it.
#include <backtrace/errors/formatter.hpp>

module ob;

namespace ob {
namespace {

// The catalog accepts any product of the vendor. Only a product with a vendor-defined collection
// whose usage the catalog knows counts as a mouse, which leaves out the vendor's keyboards and
// other devices without sending them anything.
bool hasConfigurationCollection(const DeviceCatalog& catalog, const u16 vendor, const u16 product) {
  initializeHidApi();
  const std::unique_ptr<hid_device_info, decltype(&hid_free_enumeration)> devices(hid_enumerate(vendor, product), hid_free_enumeration);
  for (auto* entry = devices.get(); entry; entry = entry->next) {
    if (catalog.supportsUsage(vendor, entry->usage_page, entry->usage)) {
      return true;
    }
  }
  return false;
}

std::vector<DeviceStatus> catalogUsbDevices() {
  const auto& catalog = bundledDeviceCatalog();
  std::vector<DeviceStatus> statuses;
  for (auto& usb : enumerateUsbDevices()) {
    const bool inBootloader = catalog.hasBootloaderUsb(usb.vendorId, usb.productId);
    // A loader without recovery firmware is listed, but nothing is sent to it.
    const bool unknownLoader = !inBootloader && catalog.hasVendor(usb.vendorId) &&
                               std::ranges::contains(kSn8Chips, usb.productId, &Sn8Chip::loaderProductId) &&
                               !hasConfigurationCollection(catalog, usb.vendorId, usb.productId);
    if (!inBootloader && !unknownLoader &&
        (!catalog.hasVendor(usb.vendorId) || !hasConfigurationCollection(catalog, usb.vendorId, usb.productId))) {
      continue;
    }
    statuses.push_back(
        DeviceStatus{
            .vendorId = usb.vendorId,
            .productId = usb.productId,
            .locationId = usb.locationId,
            .connectionId = usb.connectionId,
            .usbProduct = std::move(usb.product),
            .state = inBootloader || unknownLoader ? ConnectionState::bootloader : ConnectionState::detected,
            .identity = std::nullopt,
            .detail = inBootloader    ? "Bootloader USB ID detected."
                      : unknownLoader ? "The mouse is in its bootloader. OpenBlood has no recovery firmware for it, but Bloody WorkShop can restore it."
                                      : "HID configuration interface unavailable.",
        });
  }
  return statuses;
}

struct ConfigurationInterface {
  HidConnection connection;
  std::string_view path;
  u16 page;
  u16 usage;
};

class HidDevices : private NonCopyable {
public:
  explicit HidDevices(const u16 vendorId) {
    initializeHidApi();
    devices_.reset(hid_enumerate(vendorId, 0));
  }

  [[nodiscard]] std::vector<ConfigurationInterface> configurations(const DeviceStatus& status, const DeviceCatalog& catalog) const {
    return findMatching(status, [&](const hid_device_info& entry) {
      return catalog.supportsUsage(status.vendorId, entry.usage_page, entry.usage);
    });
  }

  [[nodiscard]] std::optional<ConfigurationInterface> findBootloader(const DeviceStatus& status, const DeviceProfile& profile) const {
    auto matches =
        findMatching(status, [&](const hid_device_info& entry) { return profile.acceptsBootloader(entry.usage_page, entry.usage); });
    if (matches.size() > 1) {
      throw DeviceError("Several HID interfaces match this bootloader.");
    }
    if (matches.empty()) {
      return std::nullopt;
    }
    return std::move(matches.front());
  }

private:
  template <typename Predicate>
    requires std::predicate<const Predicate&, const hid_device_info&>
  [[nodiscard]] std::vector<ConfigurationInterface> findMatching(const DeviceStatus& status, const Predicate& matchesUsage) const {
    std::vector<ConfigurationInterface> matches;
    if (!status.locationId) {
      return matches;
    }
    for (auto* entry = devices_.get(); entry; entry = entry->next) {
      if (entry->product_id != status.productId || !entry->path || !matchesUsage(*entry)) {
        continue;
      }
      if (std::ranges::any_of(matches, [&](const ConfigurationInterface& match) {
            return match.path == entry->path &&
                   (status.state == ConnectionState::bootloader || (match.page == entry->usage_page && match.usage == entry->usage));
          })) {
        continue;
      }
      try {
        HidConnection connection(entry->path);
        if (connection.locationId() == status.locationId) {
          matches.push_back({std::move(connection), entry->path, entry->usage_page, entry->usage});
        }
      } catch (const HidError& error) {
        Logger::debug("{}", getExceptionChain(error));
      }
    }
    return matches;
  }

  std::unique_ptr<hid_device_info, decltype(&hid_free_enumeration)> devices_{nullptr, hid_free_enumeration};
};

struct ConnectedDevice {
  std::unique_ptr<HidDevice> device;
  const DeviceProfile* profile;
  DeviceIdentity identity;
};

std::optional<ConnectedDevice> connectDevice(const DeviceStatus& status) {
  const auto& catalog = bundledDeviceCatalog();
  const HidDevices hidDevices(status.vendorId);
  auto configurations = hidDevices.configurations(status, catalog);
  std::optional<ConnectedDevice> match;
  for (auto& configuration : configurations) {
    auto device = std::make_unique<HidDevice>(std::move(configuration.connection), configuration.usage);
    const auto identity = device->readHidIdentity();
    if (identity.configurationUsage != configuration.usage) {
      continue;
    }
    const auto* profile = catalog.resolve(status.vendorId, configuration.page, identity);
    if (!profile) {
      continue;
    }
    if (match) {
      throw DeviceError("Several HID interfaces match this device.");
    }
    match.emplace(
        std::move(device),
        profile,
        DeviceIdentity{
            .modelName = profile->modelName,
            .modelId = profile->id,
            .configurationPage = configuration.page,
            .configurationUsage = identity.configurationUsage,
            .firmwareFamily = identity.firmwareFamily,
            .firmwareVersion = identity.firmwareVersion,
        });
  }
  if (!match && !configurations.empty()) {
    throw DeviceError("The reported HID identity does not match the device catalog.");
  }
  return match;
}

ConnectedDevice requireConnectedDevice(const DeviceStatus& status) {
  auto match = connectDevice(status);
  if (!match) {
    throw DeviceError("The mouse's HID configuration interface is unavailable to {}.{}", kOperatingSystem, kHidAccessHint);
  }
  return std::move(*match);
}

const DeviceProfile* identifyDevice(DeviceStatus& status) {
  try {
    auto match = connectDevice(status);
    if (match) {
      status.identity = std::move(match->identity);
      status.state = ConnectionState::ready;
      status.detail.clear();
      return match->profile;
    }
  } catch (const DeviceError& error) {
    // A device can disconnect or reject identification after USB enumeration.
    status.detail = error.message();
    Logger::debug("{}", getExceptionChain(error));
  }
  return nullptr;
}

DeviceStatus singleNormalDevice(const std::string_view description) {
  auto statuses = catalogUsbDevices();
  std::erase_if(statuses, [](const DeviceStatus& status) { return status.state == ConnectionState::bootloader; });
  if (statuses.size() != 1) {
    throw DeviceError("{} requires exactly one supported mouse in normal mode. Found {}.", description, statuses.size());
  }
  return std::move(statuses.front());
}

[[nodiscard]] bool sameFirmwareFamily(const DeviceProfile& connected, const DeviceProfile& expected) {
  return connected.vendorId == expected.vendorId && connected.firmwareFamily == expected.firmwareFamily;
}

std::optional<DeviceStatus> reconnectedDevice(const DeviceProfile& profile, const DeviceStatus& previous) {
  auto statuses = catalogUsbDevices();
  const auto fresh = std::ranges::find(statuses, previous.locationId, &DeviceStatus::locationId);
  if (fresh == statuses.end() || !fresh->connectionId || fresh->connectionId == previous.connectionId) {
    return std::nullopt;
  }
  if (fresh->state == ConnectionState::bootloader) {
    if (!profile.matchesBootloaderUsb(fresh->vendorId, fresh->productId)) {
      return std::nullopt;
    }
  } else if (const auto* resolved = identifyDevice(*fresh); !resolved || !sameFirmwareFamily(*resolved, profile)) {
    return std::nullopt;
  }
  return std::move(*fresh);
}

std::optional<DeviceStatus> waitForBootloader(const DeviceProfile& profile, const DeviceStatus& previous, const bool requireNewEntry) {
  const auto deadline = std::chrono::steady_clock::now() + kBootloaderReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    auto statuses = catalogUsbDevices();
    const auto fresh = std::ranges::find(statuses, previous.locationId, &DeviceStatus::locationId);
    if (fresh != statuses.end() && fresh->state == ConnectionState::bootloader &&
        profile.matchesBootloaderUsb(fresh->vendorId, fresh->productId) && fresh->connectionId &&
        (!requireNewEntry || fresh->connectionId != previous.connectionId)) {
      const HidDevices hidDevices(profile.vendorId);
      if (hidDevices.findBootloader(*fresh, profile)) {
        return std::move(*fresh);
      }
    }
    std::this_thread::sleep_for(kResetReconnectInterval);
  }
  return std::nullopt;
}

template <typename Operation>
  requires std::invocable<const Operation&, const HidDevice&, const DeviceProfile&>
auto withSingleDevice(const std::string_view description, const Operation& operation) {
  HidTrace::global().note(description);
  const DeviceLock lock;
  const auto status = singleNormalDevice(description);
  const auto match = requireConnectedDevice(status);
  return std::invoke(operation, *match.device, *match.profile);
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
  auto statuses = catalogUsbDevices();
  if (std::ranges::none_of(statuses, [](const DeviceStatus& status) { return status.state == ConnectionState::detected; })) {
    return statuses;
  }

  const DeviceLock lock;
  for (auto& status : statuses) {
    if (status.state == ConnectionState::detected) {
      identifyDevice(status);
    }
  }
  return statuses;
}

std::optional<std::string> identifyRecoveryModel() {
  const DeviceLock lock;
  auto statuses = catalogUsbDevices();
  std::erase_if(statuses, [](const DeviceStatus& status) { return status.state != ConnectionState::bootloader; });
  if (statuses.size() != 1) {
    return std::nullopt;
  }
  const auto& status = statuses.front();
  const auto& catalog = bundledDeviceCatalog();
  const auto profiles = catalog.profiles();
  const auto profile = std::ranges::find_if(profiles, [&](const DeviceProfile& candidate) {
    return candidate.matchesBootloaderUsb(status.vendorId, status.productId);
  });
  if (profile == profiles.end() || !catalog.hasUniqueBootloader(*profile)) {
    return std::nullopt;
  }

  const HidDevices devices(status.vendorId);
  auto match = devices.findBootloader(status, *profile);
  if (!match) {
    return std::nullopt;
  }
  try {
    const HidDevice bootloader(std::move(match->connection), 0);
    bootloader.verifyBootloader(*profile->bootloader);
    return profile->id;
  } catch (const DeviceError& error) {
    Logger::debug("{}", getExceptionChain(error));
    return std::nullopt;
  }
}

std::vector<std::byte> readFlashBackup(const std::function<bool()>& cancelled) {
  return withSingleDevice(
      "Flash backup", [&](const HidDevice& device, const DeviceProfile& profile) { return device.readFlashBackup(profile, cancelled); });
}

void resetSettings(const std::function<bool()>& cancelled) {
  const DeviceLock lock;
  const auto before = singleNormalDevice("Resetting settings");
  if (!before.locationId || !before.connectionId) {
    throw DeviceError("Could not identify the mouse's USB connection before reset.");
  }
  const auto& profile = [&]() -> const DeviceProfile& {
    const auto match = requireConnectedDevice(before);
    match.device->resetSettings(*match.profile, cancelled);
    return *match.profile;
  }();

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
    DeviceStatus before,
    const RestartAction action,
    const std::function<bool()>& cancelled,
    const DeviceProfile* profile = nullptr) {
  const bool enterBootloader = action == RestartAction::enterBootloader;
  if (!before.locationId || !before.connectionId) {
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
    if (!profile || !profile->bootloader) {
      throw DeviceError("Could not identify the connected bootloader.");
    }
    for (usize attempt = 0;; ++attempt) {
      try {
        const HidDevices hidDevices(profile->vendorId);
        auto match = hidDevices.findBootloader(before, *profile);
        if (!match) {
          throw DeviceError(
              "The {} bootloader HID interface is unavailable to {}. Check that the mouse is this model and is not passed through to a "
              "virtual machine.{}",
              profile->modelName,
              kOperatingSystem,
              kHidAccessHint);
        }
        const HidDevice device(std::move(match->connection), 0);
        device.verifyBootloader(*profile->bootloader);
        device.restart();
        break;
      } catch (const HidError&) {
        if (attempt >= kRecoveryRetries) {
          throw;
        }
        auto fresh = waitForBootloader(*profile, before, true);
        if (!fresh) {
          throw;
        }
        before = std::move(*fresh);
      }
    }
  } else {
    const auto match = requireConnectedDevice(before);
    if (profile && !sameFirmwareFamily(*match.profile, *profile)) {
      throw DeviceError("The connected device changed before restart.");
    }
    if (!profile) {
      profile = match.profile;
    }
    if (enterBootloader) {
      // A mouse in the bootloader needs an image to leave it. Updates never replace the bootloader, so
      // the firmware version does not matter.
      if (std::ranges::none_of(profile->flashLayouts, [](const FlashLayout& layout) { return layout.recoveryImage.has_value(); })) {
        throw DeviceError("OpenBlood has no recovery firmware for the {}, so it does not enter the bootloader.", profile->modelName);
      }
      if (cancelled && cancelled()) {
        throw DeviceError("Bootloader entry cancelled.");
      }
      match.device->requestBootloader();
    }
    try {
      match.device->restart();
    } catch (const HidError& error) {
      interruptedRestart = error.message();
    }
  }

  const auto deadline = std::chrono::steady_clock::now() + kResetReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    auto after = reconnectedDevice(*profile, before);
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

void recoverSelectedDevice(
    const DeviceProfile& profile,
    DeviceStatus current,
    const RecoveryImage& image,
    const std::function<bool()>& cancelled) {
  if (!current.locationId || !current.connectionId) {
    throw DeviceError("Could not identify the bootloader USB connection.");
  }

  usize firstReport = 0;
  bool writeInterrupted = false;
  RecoveryRetries retries;
  for (;;) {
    const auto interruption = [&]() -> std::optional<RecoveryWriteInterruption> {
      const HidDevices hidDevices(profile.vendorId);
      auto target = hidDevices.findBootloader(current, profile);
      if (!target) {
        throw DeviceError(
            "The {} bootloader HID interface is unavailable to {}. Check that the mouse is this model and is not passed through to a "
            "virtual machine.{}",
            profile.modelName,
            kOperatingSystem,
            kHidAccessHint);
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
    // Replay the interrupted sector from its erase report. The final marker can be sent again on its own.
    const auto resumeReport = reportIndex - reportIndex % kSn8RecoveryBlocksPerSector;
    auto fresh = retries.allowAfter(firstReport, resumeReport) ? waitForBootloader(profile, current, true) : std::nullopt;
    if (!fresh) {
      throw HidError("Recovery stopped at write report {} of {}: {}", reportIndex + 1, image.reports().size() - 1, interruption->detail);
    }
    firstReport = resumeReport;
    current = std::move(*fresh);
    Logger::info("Bootloader reconnected at report {}. Starting again from report {}.", reportIndex + 1, firstReport + 1);
  }

  const auto deadline = std::chrono::steady_clock::now() + kRecoveryReconnectTimeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (const auto after = reconnectedDevice(profile, current); after && after->identity) {
      if (after->identity->configurationUsage != image.layout().configurationUsage ||
          after->identity->firmwareVersion != image.layout().firmwareVersion) {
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
  const DeviceLock lock;
  auto statuses = catalogUsbDevices();
  if (statuses.size() != 1) {
    throw DeviceError("Restart requires exactly one supported mouse. Found {}.", statuses.size());
  }
  auto& before = statuses.front();
  if (before.state == ConnectionState::bootloader) {
    const DeviceProfile* profile = nullptr;
    for (const auto& candidate : bundledDeviceCatalog().profiles()) {
      if (candidate.matchesBootloaderUsb(before.vendorId, before.productId)) {
        if (profile) {
          throw DeviceError("Several models share this bootloader USB identity. Use bloody recover with a verified image.");
        }
        profile = &candidate;
      }
    }
    return restartSelectedDevice(std::move(before), action, cancelled, profile);
  }
  return restartSelectedDevice(std::move(before), action, cancelled);
}

bool repairButtonProfile(const std::function<bool()>& cancelled) {
  constexpr std::string_view description = "Repairing the button profile";
  HidTrace::global().note(description);
  const DeviceLock lock;
  auto before = singleNormalDevice(description);
  const auto* profile = [&]() -> const DeviceProfile* {
    const auto match = requireConnectedDevice(before);
    return match.device->replaceKeyLocks(*match.profile, cancelled) ? match.profile : nullptr;
  }();
  if (!profile) {
    return false;
  }
  Logger::info("Replaced WorkShop's sequences that stop key presses in the button profile of the {}.", profile->modelName);
  try {
    // The profile is saved, so the restart follows even if the client has left.
    static_cast<void>(restartSelectedDevice(std::move(before), RestartAction::restart, {}, profile));
  } catch (const DeviceError& error) {
    throw DeviceError("The saved button profile is repaired. Reconnect the mouse to finish. {}", error.message());
  }
  return true;
}

void recoverFirmware(const RecoveryImage& image, const std::function<bool()>& cancelled) {
  const auto& profile = image.device();
  if (!bundledDeviceCatalog().hasUniqueBootloader(profile)) {
    throw DeviceError("The catalog cannot uniquely identify the recovery bootloader for {}.", profile.modelName);
  }
  const DeviceLock lock;
  auto statuses = catalogUsbDevices();
  std::erase_if(statuses, [&](const DeviceStatus& status) {
    return status.state != ConnectionState::bootloader || !profile.matchesBootloaderUsb(status.vendorId, status.productId);
  });
  if (statuses.size() != 1) {
    throw DeviceError("Recovery requires exactly one compatible mouse in bootloader mode. Found {}.", statuses.size());
  }
  recoverSelectedDevice(profile, std::move(statuses.front()), image, cancelled);
}

bool switchProgrammingMode(const RecoveryImage& image, const std::function<bool()>& cancelled) {
  const DeviceLock lock;
  auto before = singleNormalDevice("Switching programming mode");
  const auto& profile = image.device();
  const auto current = [&] {
    const auto match = requireConnectedDevice(before);
    if (!sameFirmwareFamily(*match.profile, profile)) {
      throw DeviceError("The recovery image is for {}, but the connected mouse is {}.", profile.modelName, match.profile->modelName);
    }
    return match.identity;
  }();
  // A patched image keeps the firmware version, so it is always installed.
  if (!image.patch() && current.configurationUsage == image.layout().configurationUsage &&
      current.firmwareVersion == image.layout().firmwareVersion) {
    return false;
  }
  if (!bundledDeviceCatalog().hasUniqueBootloader(profile)) {
    throw DeviceError("The catalog cannot uniquely identify the recovery bootloader for {}.", profile.modelName);
  }
  const auto loader = restartSelectedDevice(std::move(before), RestartAction::enterBootloader, cancelled, &profile);
  auto ready = waitForBootloader(profile, loader, false);
  if (!ready) {
    throw DeviceError("The bootloader HID interface did not become available. Run bloody status, then bloody recover.");
  }
  // Finish the transition once the mouse is in the loader so cancellation cannot strand it there.
  recoverSelectedDevice(profile, std::move(*ready), image, {});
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

void saveLightingPalette(const LightingPalette& palette, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving lighting colors", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingPalette(profile, palette, cancelled);
  });
}

void saveLightingSpeed(const u8 speed, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the Breathing speed", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingSpeed(profile, speed, cancelled);
  });
}

void saveLightingWave(const LightingWave wave, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the Breathing wave", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingWave(profile, wave, cancelled);
  });
}

void saveLightingAnimation(const LightingAnimation& animation, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the lighting animation", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingAnimation(profile, animation, cancelled);
  });
}

void saveLightingChannel(const usize channel, const LightingChannelChange& change, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the lighting channel", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveLightingChannel(profile, channel, change, cancelled);
  });
}

void applyLightingColor(const LightingColor color, const std::function<bool()>& cancelled) {
  withSingleDevice("Setting the lighting color", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.applyLightingColor(profile, color, cancelled);
  });
}

void resetLightingColor(const std::function<bool()>& cancelled) {
  withSingleDevice("Restoring the saved lighting", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.resetLightingColor(profile, cancelled);
  });
}

WheelColorStatus readWheelColors(const std::function<bool()>& cancelled) {
  return withSingleDevice("Reading the scroll wheel colors", [&](const HidDevice& device, const DeviceProfile& profile) {
    return device.readWheelColors(profile, cancelled);
  });
}

void saveWheelColor(const usize slot, const WheelColor color, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the scroll wheel color", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveWheelColor(profile, slot, color, cancelled);
  });
}

void saveWheelColors(const WheelColors& colors, const std::function<bool()>& cancelled) {
  withSingleDevice("Saving the scroll wheel colors", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveWheelColors(profile, colors, cancelled);
  });
}

void resetWheelColors(const std::function<bool()>& cancelled) {
  withSingleDevice("Restoring the stock scroll wheel colors", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.resetWheelColors(profile, cancelled);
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
    ReportingRateStatus status{.savedCode = std::nullopt, .liveCode = std::nullopt, .maxHz = profile.maxReportRateHz};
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
    device.saveSensorCalibration(profile, {.level = level, .manual = true}, cancelled);
  });
}

void saveDefaultSensorCalibration(const std::function<bool()>& cancelled) {
  withSingleDevice("Saving default sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.saveSensorCalibration(profile, {.level = kMaxSensorCalibrationLevel, .manual = false}, cancelled);
  });
}

void startSensorCalibrationMeasurement(const std::function<bool()>& cancelled) {
  withSingleDevice("Starting sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    device.startSensorCalibrationMeasurement(profile, cancelled);
  });
}

u8 finishSensorCalibrationMeasurement(const std::function<bool()>& cancelled) {
  return withSingleDevice("Finishing sensor calibration", [&](const HidDevice& device, const DeviceProfile&) {
    return device.finishSensorCalibrationMeasurement(cancelled);
  });
}

void cancelSensorCalibrationMeasurement() {
  withSingleDevice("Cancelling sensor calibration", [](const HidDevice& device, const DeviceProfile&) {
    device.cancelSensorCalibrationMeasurement();
  });
}

u8 measureSensorCalibration(const std::function<void()>& waitForMovement, const bool save, const std::function<bool()>& cancelled) {
  return withSingleDevice("Measuring sensor calibration", [&](const HidDevice& device, const DeviceProfile& profile) {
    const auto level = device.measureSensorCalibration(profile, waitForMovement, cancelled);
    if (save) {
      device.saveSensorCalibration(profile, {.level = level, .manual = true}, cancelled);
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
