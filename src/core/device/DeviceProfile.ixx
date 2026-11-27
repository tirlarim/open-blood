export module ob:core.device.DeviceProfile;

import std;
import foundation;

export namespace ob {

enum class FlashFormat {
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
  ProfileAddresses cpi;
  ProfileAddresses buttons;
  std::optional<FirmwareImageSpec> recoveryImage;
  // The custom button record that WorkShop writes for its default settings. OpenBlood saves it on
  // the first button edit when the mouse uses its factory record.
  std::optional<std::string> defaultButtonProfile;
};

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

struct DeviceProfile {
  std::string id;
  std::string modelName;
  u16 vendorId;
  u16 normalProductId;
  u16 configurationPage;
  u16 firmwareFamily;
  std::vector<u16> configurationUsages;
  std::vector<FlashLayout> flashLayouts;
  std::optional<BootloaderProfile> bootloader;

  [[nodiscard]] bool matchesNormalUsb(u16 vendor, u16 product) const { return vendor == vendorId && product == normalProductId; }

  [[nodiscard]] bool matchesBootloaderUsb(u16 vendor, u16 product) const {
    return vendor == vendorId && bootloader && product == bootloader->productId;
  }

  [[nodiscard]] bool acceptsConfiguration(const u16 page, const u16 usage) const {
    return page == configurationPage && std::ranges::find(configurationUsages, usage) != configurationUsages.end();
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
