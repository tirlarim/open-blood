export module ob:core.device.DeviceProfile;

import std;
import foundation;
import :core.device.Config;
import :core.device.CpiProfile;

export namespace ob {

enum class FlashFormat : u8 {
  keyProgramming,
  clickProgramming,
};

inline constexpr std::array<std::string_view, 2> kProgrammingModes{"key", "click"};
inline constexpr std::array<std::string_view, 2> kProgrammingModeTitles{"Full Key Programming", "Left Click Programming"};

[[nodiscard]] constexpr std::string_view programmingModeTitle(const FlashFormat format) {
  return kProgrammingModeTitles[std::to_underlying(format)];
}

struct FirmwareImageSpec {
  std::string file;
  std::array<u8, 32> sha256;
  std::array<u8, 32> reportsSha256;
};

// Word addresses of a profile record: the firmware falls back to the factory record
// unless the custom record starts with the enabled marker.
struct ProfileAddresses {
  u16 factory;
  u16 custom;
};

struct FlashLayout {
  FlashFormat format;
  u16 configurationUsage;
  u8 firmwareVersion;
  u16 wordCount;
  // The settings block that 07 0a saves, which holds the brightness.
  u16 settings;
  ProfileAddresses cpi;
  ProfileAddresses buttons;
  std::optional<FirmwareImageSpec> recoveryImage;
  // The custom button record that WorkShop writes for its default settings. OpenBlood saves it on
  // the first button edit when the mouse uses its factory record.
  std::optional<std::string> defaultButtonProfile;
};

[[nodiscard]] constexpr u16 savedBrightnessWord(const FlashLayout& layout) {
  return static_cast<u16>(layout.settings + kSettingsBrightnessWord);
}

struct BootloaderProfile {
  u16 productId;
  std::array<std::byte, 2> hardware;
  std::array<std::byte, 4> signature;

  bool operator==(const BootloaderProfile&) const = default;
};

struct HidIdentity {
  u16 configurationUsage;
  u16 firmwareFamily;
  u8 firmwareVersion;
};

// A retail model that shares a firmware family entry, told apart by its product ID.
struct ProductName {
  u16 productId;
  std::string name;
};

// A verified retail model has a product ID and configuration page. A firmware family entry has
// neither: like WorkShop, it accepts any product of the vendor whose configuration collection
// reports one of its usages.
struct DeviceProfile {
  std::string id;
  std::string modelName;
  u16 vendorId;
  std::optional<u16> normalProductId;
  std::optional<u16> configurationPage;
  u16 firmwareFamily;
  std::vector<u16> configurationUsages;
  std::vector<FlashLayout> flashLayouts;
  std::optional<BootloaderProfile> bootloader;
  std::vector<ProductName> products;
  // The sensor whose CPI encoding WorkShop uses for this family, and its highest report rate.
  CpiSensor cpiSensor;
  u16 maxReportRateHz;

  [[nodiscard]] bool matchesNormalUsb(u16 vendor, u16 product) const {
    return vendor == vendorId && (!normalProductId || product == *normalProductId);
  }

  [[nodiscard]] bool matchesProduct(u16 vendor, u16 product) const {
    return vendor == vendorId && normalProductId == product;
  }

  [[nodiscard]] std::string_view modelNameFor(const u16 product) const {
    const auto match = std::ranges::find(products, product, &ProductName::productId);
    return match == products.end() ? std::string_view{modelName} : std::string_view{match->name};
  }

  [[nodiscard]] bool matchesBootloaderUsb(u16 vendor, u16 product) const {
    return vendor == vendorId && bootloader && product == bootloader->productId;
  }

  [[nodiscard]] bool acceptsConfiguration(const u16 page, const u16 usage) const {
    const bool pageMatches = configurationPage ? page == *configurationPage : page >= kVendorUsagePageMinimum;
    return pageMatches && std::ranges::find(configurationUsages, usage) != configurationUsages.end();
  }

  // The configuration usage identifies the programming mode, so usage and version select one layout.
  [[nodiscard]] const FlashLayout* findFlashLayout(const u16 family, const u16 usage, const u8 firmwareVersion) const {
    if (family != firmwareFamily) {
      return nullptr;
    }
    const auto match = std::ranges::find_if(flashLayouts, [&](const FlashLayout& layout) {
      return layout.configurationUsage == usage && layout.firmwareVersion == firmwareVersion;
    });
    return match == flashLayouts.end() ? nullptr : &*match;
  }

  [[nodiscard]] const FlashLayout* findFlashLayout(const FlashFormat format, const u16 family, const u16 usage, const u8 firmwareVersion)
      const {
    const auto* layout = findFlashLayout(family, usage, firmwareVersion);
    return layout && layout->format == format ? layout : nullptr;
  }
};

}  // namespace ob
