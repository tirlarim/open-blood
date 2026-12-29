module;

#include <nlohmann/json.hpp>

module ob;

namespace ob {
namespace {

using Json = nlohmann::json;

std::string readCatalogFile(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw DeviceError("Could not open catalog {}.", path.string());
  }
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

Json parseCatalog(const std::string_view text, const std::string_view name) {
  try {
    auto document = Json::parse(text);
    if (document.at("schemaVersion") != 1 || !document.at("schemaVersion").is_number_integer()) {
      throw DeviceError("Unsupported catalog schema version in {}.", name);
    }
    return document;
  } catch (const Json::exception& error) {
    throw DeviceError("Could not read catalog {}: {}", name, error.what());
  }
}

const Json::array_t& arrayField(const Json& object, const char* field) {
  return object.at(field).get_ref<const Json::array_t&>();
}

std::string stringField(const Json& object, const char* field) {
  auto text = object.at(field).get<std::string>();
  if (text.empty()) {
    throw DeviceError("Catalog field {} must be a nonempty string.", field);
  }
  return text;
}

template <typename T>
T parseHex(const std::string_view text) {
  T value{};
  const auto end = text.data() + text.size();
  const auto [last, error] = std::from_chars(text.data(), end, value, 16);
  if (text.size() != sizeof(T) * 2 || error != std::errc{} || last != end) {
    throw DeviceError("Invalid {}-digit hexadecimal catalog value: {}.", sizeof(T) * 2, text);
  }
  return value;
}

template <typename Byte, usize Size>
std::array<Byte, Size> parseHexBytes(const std::string_view text) {
  if (text.size() != 2 * Size) {
    throw DeviceError("Expected {} hex digits in catalog, found {}.", 2 * Size, text);
  }
  std::array<Byte, Size> bytes{};
  for (usize index = 0; index < Size; ++index) {
    bytes[index] = static_cast<Byte>(parseHex<u8>(text.substr(index * 2, 2)));
  }
  return bytes;
}

FlashFormat readMode(const std::string_view mode) {
  const auto format = std::ranges::find(kProgrammingModes, mode);
  if (format == kProgrammingModes.end()) {
    throw DeviceError("Unknown catalog programming mode {}.", mode);
  }
  return static_cast<FlashFormat>(format - kProgrammingModes.begin());
}

ProfileAddresses readAddresses(const Json& entry) {
  return {.factory = parseHex<u16>(stringField(entry, "factory")), .custom = parseHex<u16>(stringField(entry, "custom"))};
}

void requireRecord(const FlashLayout& layout, const u16 address, const usize words, const std::string_view record) {
  if (address + words > layout.wordCount) {
    throw DeviceError("The {} record at word 0x{:04x} ends past the catalog flash size.", record, address);
  }
}

FlashLayout readLayout(const Json& entry) {
  const auto& words = entry.at("wordCount");
  if (!words.is_number_unsigned() || words == 0 || words > std::numeric_limits<u16>::max()) {
    throw DeviceError("Catalog flash word count is out of range.");
  }
  FlashLayout layout{
      .format = readMode(stringField(entry, "mode")),
      .configurationUsage = parseHex<u16>(stringField(entry, "usage")),
      .firmwareVersion = parseHex<u8>(stringField(entry, "version")),
      .wordCount = words.get<u16>(),
      .settings = parseHex<u16>(stringField(entry, "settings")),
      .cpi = readAddresses(entry.at("cpi")),
      .buttons = readAddresses(entry.at("buttons")),
      .recoveryImage = std::nullopt,
      .defaultButtonProfile = std::nullopt,
  };
  if (const auto& buttons = entry.at("buttons"); buttons.contains("defaults")) {
    layout.defaultButtonProfile = stringField(buttons, "defaults");
  }
  requireRecord(layout, layout.settings, kSettingsBrightnessWord + 1, "settings");
  requireRecord(layout, layout.cpi.factory, kCpiRecordWords, "factory CPI");
  requireRecord(layout, layout.cpi.custom, kCpiRecordWords, "custom CPI");
  requireRecord(layout, layout.buttons.factory, kFactoryButtonProfileReadWords, "factory button");
  if (buttonProfileCapacityWords(layout) < kMinButtonProfileCapacityWords) {
    throw DeviceError("The custom button record at word 0x{:04x} has no room before the settings block.", layout.buttons.custom);
  }
  // A button profile write erases whole blocks starting at the custom record.
  if (layout.buttons.custom % kButtonProfileEraseBlockWords != 0) {
    throw DeviceError("The custom button record at word 0x{:04x} is not at an erase block boundary.", layout.buttons.custom);
  }
  return layout;
}

BootloaderProfile readBootloader(const Json& entry) {
  if (const auto format = stringField(entry, "format"); format != "sn8encode5") {
    throw DeviceError("Unknown catalog bootloader format {}.", format);
  }
  return {
      .productId = parseHex<u16>(stringField(entry, "productId")),
      .hardware = parseHexBytes<std::byte, 2>(stringField(entry, "hardware")),
  };
}

DeviceProfile readProfile(const Json& entry) {
  if (const auto protocol = stringField(entry, "protocol"); protocol != "bloody-hid") {
    throw DeviceError("Unknown catalog protocol {}.", protocol);
  }
  DeviceProfile profile{
      .id = stringField(entry, "id"),
      .modelName = stringField(entry, "name"),
      .vendorId = parseHex<u16>(stringField(entry, "vendorId")),
      .firmwareFamily = parseHex<u16>(stringField(entry, "firmwareFamily")),
      .configurationUsages = {},
      .flashLayouts = {},
      .bootloader = std::nullopt,
      .cpiSensor = {},
      .maxReportRateHz = 0,
  };
  const auto& sensor = entry.at("sensor");
  profile.cpiSensor = {.workshopId = sensor.at("workshop").get<u16>(), .maxCpi = sensor.at("maxCpi").get<u16>()};
  profile.maxReportRateHz = entry.at("maxReportRate").get<u16>();
  if (profile.cpiSensor.maxCpi < kCpiStep || profile.cpiSensor.maxCpi > kMaxSupportedCpi || profile.maxReportRateHz == 0) {
    throw DeviceError("Model {} has an invalid sensor or report rate limit.", profile.id);
  }
  for (const auto& usage : arrayField(entry, "configurationUsages")) {
    profile.configurationUsages.push_back(parseHex<u16>(usage.get_ref<const std::string&>()));
  }
  if (profile.configurationUsages.empty()) {
    throw DeviceError("Model {} needs at least one configuration usage.", profile.id);
  }
  if (entry.contains("bootloader")) {
    profile.bootloader = readBootloader(entry.at("bootloader"));
  }
  if (entry.contains("flashLayouts")) {
    for (const auto& value : arrayField(entry, "flashLayouts")) {
      auto layout = readLayout(value);
      if (std::ranges::find(profile.configurationUsages, layout.configurationUsage) == profile.configurationUsages.end()) {
        throw DeviceError("Invalid flash layout for model {}.", profile.id);
      }
      if (std::ranges::any_of(profile.flashLayouts, [&](const FlashLayout& existing) {
            return existing.configurationUsage == layout.configurationUsage && existing.firmwareVersion == layout.firmwareVersion;
          })) {
        throw DeviceError("Duplicate flash layout for model {}.", profile.id);
      }
      profile.flashLayouts.push_back(std::move(layout));
    }
  }
  return profile;
}

void loadFirmware(const Json& manifest, std::span<DeviceProfile> profiles) {
  for (const auto& [id, modes] : manifest.at("models").get_ref<const Json::object_t&>()) {
    const auto profile = std::ranges::find(profiles, id, &DeviceProfile::id);
    if (profile == profiles.end() || !profile->bootloader) {
      throw DeviceError("Firmware manifest model {} needs a device profile with a bootloader.", id);
    }
    for (const auto& [mode, image] : modes.get_ref<const Json::object_t&>()) {
      const auto format = readMode(mode);
      const auto usage = parseHex<u16>(stringField(image, "usage"));
      const auto version = parseHex<u8>(stringField(image, "version"));
      const auto match = std::ranges::find_if(profile->flashLayouts, [&](const FlashLayout& layout) {
        return layout.format == format && layout.configurationUsage == usage && layout.firmwareVersion == version;
      });
      if (match == profile->flashLayouts.end()) {
        throw DeviceError("No flash layout for {} mode {} usage 0x{:04x} version 0x{:02x}.", id, mode, usage, version);
      }
      match->recoveryImage = FirmwareImageSpec{
          .file = stringField(image, "file"),
          .sha256 = parseHexBytes<u8, 32>(stringField(image, "sha256")),
          .reportsSha256 = parseHexBytes<u8, 32>(stringField(image, "reportsSha256")),
      };
    }
  }
}

}  // namespace

DeviceCatalog DeviceCatalog::load(const fs::path& devices, const fs::path& firmware) {
  return parse(readCatalogFile(devices), firmware.empty() ? std::string{} : readCatalogFile(firmware), devices.string(), firmware.string());
}

DeviceCatalog DeviceCatalog::parse(
    const std::string_view devices,
    const std::string_view firmware,
    const std::string_view devicesName,
    const std::string_view firmwareName) {
  const auto deviceFile = parseCatalog(devices, devicesName);
  try {
    std::vector<DeviceProfile> profiles;
    for (const auto& entry : arrayField(deviceFile, "models")) {
      auto profile = readProfile(entry);
      if (std::ranges::find(profiles, profile.id, &DeviceProfile::id) != profiles.end()) {
        throw DeviceError("Duplicate catalog model ID {}.", profile.id);
      }
      profiles.push_back(std::move(profile));
    }
    if (!firmware.empty()) {
      loadFirmware(parseCatalog(firmware, firmwareName), profiles);
    }
    return DeviceCatalog(std::move(profiles));
  } catch (const Json::exception& error) {
    throw DeviceError("Invalid devices or firmware catalog: {}", error.what());
  }
}

bool DeviceCatalog::hasVendor(const u16 vendor) const {
  return std::ranges::contains(profiles_, vendor, &DeviceProfile::vendorId);
}

bool DeviceCatalog::hasBootloaderUsb(const u16 vendor, const u16 product) const {
  return std::ranges::any_of(profiles_, [&](const DeviceProfile& profile) { return profile.matchesBootloaderUsb(vendor, product); });
}

bool DeviceCatalog::hasUniqueBootloader(const DeviceProfile& target) const {
  if (!target.bootloader) {
    return false;
  }
  const DeviceProfile* match = nullptr;
  for (const auto& profile : profiles_) {
    if (profile.vendorId == target.vendorId && profile.bootloader == target.bootloader) {
      if (match) {
        return false;
      }
      match = &profile;
    }
  }
  return match && match->id == target.id;
}

bool DeviceCatalog::supportsUsage(const u16 vendor, const u16 page, const u16 usage) const {
  return std::ranges::any_of(
      profiles_, [&](const DeviceProfile& profile) { return profile.vendorId == vendor && profile.acceptsConfiguration(page, usage); });
}

const DeviceProfile* DeviceCatalog::resolve(const u16 vendor, const u16 page, const HidIdentity& identity) const {
  const DeviceProfile* match = nullptr;
  for (const auto& profile : profiles_) {
    if (profile.vendorId != vendor || !profile.acceptsConfiguration(page, identity.configurationUsage) ||
        profile.firmwareFamily != identity.firmwareFamily) {
      continue;
    }
    if (match) {
      throw DeviceError(
          "HID identity {:04x}:{:04x} matches both {} and {}.",
          page,
          identity.configurationUsage,
          match->modelName,
          profile.modelName);
    }
    match = &profile;
  }
  return match;
}

}  // namespace ob
