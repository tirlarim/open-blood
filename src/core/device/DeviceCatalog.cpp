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
  requireRecord(layout, layout.buttons.custom, kMaxButtonProfileWords, "custom button");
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
      .signature = parseHexBytes<std::byte, 4>(stringField(entry, "signature")),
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
      .normalProductId = std::nullopt,
      .configurationPage = std::nullopt,
      .firmwareFamily = parseHex<u16>(stringField(entry, "firmwareFamily")),
      .configurationUsages = {},
      .flashLayouts = {},
      .bootloader = std::nullopt,
      .products = {},
      .cpiSensor = {},
      .maxReportRateHz = 0,
  };
  const auto& sensor = entry.at("sensor");
  profile.cpiSensor = {.workshopId = sensor.at("workshop").get<u16>(), .maxCpi = sensor.at("maxCpi").get<u16>()};
  profile.maxReportRateHz = entry.at("maxReportRate").get<u16>();
  if (profile.cpiSensor.maxCpi < kCpiStep || profile.cpiSensor.maxCpi > kMaxSupportedCpi || profile.maxReportRateHz == 0) {
    throw DeviceError("Model {} has an invalid sensor or report rate limit.", profile.id);
  }
  // A retail model names its product and collection. A family entry names neither.
  if (entry.contains("productId") != entry.contains("configurationPage")) {
    throw DeviceError("Model {} needs both productId and configurationPage, or neither.", profile.id);
  }
  if (entry.contains("productId")) {
    profile.normalProductId = parseHex<u16>(stringField(entry, "productId"));
    profile.configurationPage = parseHex<u16>(stringField(entry, "configurationPage"));
  } else if (entry.contains("bootloader")) {
    throw DeviceError("Model {} needs a product ID for its bootloader.", profile.id);
  }
  if (entry.contains("products")) {
    for (const auto& product : arrayField(entry, "products")) {
      profile.products.push_back({.productId = parseHex<u16>(stringField(product, "productId")), .name = stringField(product, "name")});
    }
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
      const auto version = parseHex<u8>(stringField(image, "version"));
      FlashLayout* match = nullptr;
      for (auto& layout : profile->flashLayouts) {
        if (layout.format == format && layout.firmwareVersion == version) {
          if (match) {
            throw DeviceError("The firmware for {} mode {} version 0x{:02x} matches multiple layouts.", id, mode, version);
          }
          match = &layout;
        }
      }
      if (!match) {
        throw DeviceError("No flash layout for {} mode {} version 0x{:02x}.", id, mode, version);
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
    DeviceCatalog catalog(std::move(profiles));
    for (const auto& profile : catalog.profiles()) {
      if (profile.normalProductId && catalog.hasBootloaderUsb(profile.vendorId, *profile.normalProductId)) {
        throw DeviceError("Normal-mode USB identifiers overlap a bootloader for model {}.", profile.id);
      }
    }
    return catalog;
  } catch (const Json::exception& error) {
    throw DeviceError("Invalid devices or firmware catalog: {}", error.what());
  }
}

bool DeviceCatalog::hasNormalUsb(const u16 vendor, const u16 product) const {
  return std::ranges::any_of(profiles_, [&](const DeviceProfile& profile) { return profile.matchesNormalUsb(vendor, product); });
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

bool DeviceCatalog::supportsUsage(const u16 vendor, const u16 product, const u16 page, const u16 usage) const {
  return std::ranges::any_of(profiles_, [&](const DeviceProfile& profile) {
    return profile.matchesNormalUsb(vendor, product) && profile.acceptsConfiguration(page, usage);
  });
}

const DeviceProfile* DeviceCatalog::resolve(const u16 vendor, const u16 product, const u16 page, const HidIdentity& identity) const {
  // A retail model with this product ID comes before the family entry that also accepts it.
  for (const bool exactProduct : {true, false}) {
    const DeviceProfile* match = nullptr;
    for (const auto& profile : profiles_) {
      if (profile.normalProductId.has_value() != exactProduct || !profile.matchesNormalUsb(vendor, product) ||
          !profile.acceptsConfiguration(page, identity.configurationUsage) || profile.firmwareFamily != identity.firmwareFamily) {
        continue;
      }
      if (match) {
        throw DeviceError("HID identity for {:04x}:{:04x} matches both {} and {}.", vendor, product, match->modelName, profile.modelName);
      }
      match = &profile;
    }
    if (match) {
      return match;
    }
  }
  return nullptr;
}

bool DeviceCatalog::hasProduct(const u16 vendor, const u16 product) const {
  return std::ranges::any_of(profiles_, [&](const DeviceProfile& profile) { return profile.matchesProduct(vendor, product); });
}

}  // namespace ob
