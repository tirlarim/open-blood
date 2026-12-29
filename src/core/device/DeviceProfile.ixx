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

  bool operator==(const ProfileAddresses&) const = default;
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

// The record addresses of a layout, as the mouse reports them.
struct RecordAddresses {
  ProfileAddresses cpi;
  ProfileAddresses buttons;
  u16 settings;

  bool operator==(const RecordAddresses&) const = default;
};

[[nodiscard]] constexpr RecordAddresses recordAddresses(const FlashLayout& layout) {
  return {.cpi = layout.cpi, .buttons = layout.buttons, .settings = layout.settings};
}

// The layout of another firmware version with the same usage, with the records where the mouse
// reports them. The factory records follow the firmware's code, so an update moves them, and the
// saved records lie between them and the settings block. Returns nothing when the reported
// addresses do not fit that. The wired images of five releases from 2019 to 2026 all fit.
[[nodiscard]] std::optional<FlashLayout> layoutForVersion(const FlashLayout& known, u8 version, const RecordAddresses& reported);

// The room for the custom button record, which ends before the firmware's command table.
[[nodiscard]] constexpr usize buttonProfileCapacityWords(const FlashLayout& layout) {
  const usize start = layout.buttons.custom + kFirmwareWordsAtMemoryEnd;
  return layout.wordCount > start ? layout.wordCount - start : 0;
}

[[nodiscard]] constexpr u16 savedBrightnessWord(const FlashLayout& layout) {
  return static_cast<u16>(layout.settings + kSettingsBrightnessWord);
}

struct BootloaderProfile {
  u16 productId;
  std::array<std::byte, 2> hardware;

  bool operator==(const BootloaderProfile&) const = default;
};

struct HidIdentity {
  u16 configurationUsage;
  u16 firmwareFamily;
  u8 firmwareVersion;
};

// The mice of one wired firmware family. Their USB product IDs do not name the model: WorkShop
// derives the ID of each mouse from a random number, and a mouse that it never updated keeps a
// placeholder. Like WorkShop, a profile accepts any product of the vendor whose configuration
// collection reports one of its usages.
struct DeviceProfile {
  std::string id;
  std::string modelName;
  u16 vendorId;
  u16 firmwareFamily;
  std::vector<u16> configurationUsages;
  std::vector<FlashLayout> flashLayouts;
  std::optional<BootloaderProfile> bootloader;
  // The sensor whose CPI encoding WorkShop uses for this family, and its highest report rate.
  CpiSensor cpiSensor;
  u16 maxReportRateHz;

  [[nodiscard]] bool matchesBootloaderUsb(u16 vendor, u16 product) const {
    return vendor == vendorId && bootloader && product == bootloader->productId;
  }

  // The loader's collection carries the mouse's family and image variant in its usage. The USB ID and
  // the hardware value are the same for every family on this chip.
  [[nodiscard]] bool acceptsBootloader(const u16 page, const u16 usage) const {
    const auto* chip = this->chip();
    return chip && page == chip->loaderPage && (usage & ~kImageVariantMask) == firmwareFamily;
  }

  [[nodiscard]] bool acceptsConfiguration(const u16 page, const u16 usage) const {
    const auto* chip = this->chip();
    return chip && page == chip->configurationPage && std::ranges::find(configurationUsages, usage) != configurationUsages.end();
  }

  // The images of a family are all for one chip.
  [[nodiscard]] const Sn8Chip* chip() const {
    if (flashLayouts.empty()) {
      return nullptr;
    }
    const auto match = std::ranges::find(kSn8Chips, flashLayouts.front().wordCount, &Sn8Chip::wordCount);
    return match == kSn8Chips.end() ? nullptr : &*match;
  }

  // The configuration usage identifies the programming mode in every firmware version.
  [[nodiscard]] std::optional<FlashFormat> programmingMode(const u16 usage) const {
    const auto match = std::ranges::find(flashLayouts, usage, &FlashLayout::configurationUsage);
    return match == flashLayouts.end() ? std::nullopt : std::optional{match->format};
  }

  // The usage and version select one layout.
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
