module;

#include "EmbeddedAssets.generated.hpp"

module ob;

namespace ob {
namespace {

[[nodiscard]] std::string_view bundledText(const std::string_view path) {
  const auto bytes = bundledResource(path);
  if (bytes.empty()) {
    throw DeviceError("The executable does not contain the bundled resource {}.", path);
  }
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

[[nodiscard]] std::string_view modeArgument(const FlashFormat mode) {
  return kProgrammingModes[static_cast<usize>(mode)];
}

}  // namespace

std::span<const std::byte> bundledResource(const std::string_view path) {
  return embedded::tryGetAsset(path);
}

const DeviceCatalog& bundledDeviceCatalog() {
  static const auto catalog = DeviceCatalog::parse(bundledText("devices.json"), bundledText("firmware.json"));
  return catalog;
}

const ButtonCatalog& bundledButtonCatalog() {
  static const auto catalog = ButtonCatalog::parse(bundledText("buttons.json"), buttonCatalogPlatform());
  return catalog;
}

std::span<const std::byte> bundledDefaultButtonProfile(const FlashLayout& layout) {
  if (!layout.defaultButtonProfile) {
    return {};
  }
  const auto& file = *layout.defaultButtonProfile;
  const auto record = bundledResource(file);
  if (record.empty()) {
    throw DeviceError("The executable does not contain the bundled button profile {}.", file);
  }
  verifyCustomButtonProfile(record);
  return record;
}

RecoveryImage bundledRecoveryImage(const DeviceProfile& profile, const FlashLayout& layout) {
  if (!layout.recoveryImage) {
    throw DeviceError(
        "The catalog has no bundled firmware for {} {} 0x{:02x}.", profile.modelName, modeArgument(layout.format), layout.firmwareVersion);
  }
  const auto& file = layout.recoveryImage->file;
  const auto contents = bundledResource(file);
  if (contents.empty()) {
    throw DeviceError("The executable does not contain the bundled firmware {}.", file);
  }
  auto image = RecoveryImage::decode(bundledDeviceCatalog(), contents, layout.format, file);
  if (image.device().id != profile.id || image.layout().firmwareVersion != layout.firmwareVersion) {
    throw DeviceError("The bundled firmware {} does not match {} 0x{:02x}.", file, profile.modelName, layout.firmwareVersion);
  }
  return image;
}

RecoveryImage bundledRecoveryImage(const std::string_view modelId, const FlashFormat mode, const std::optional<u8> firmwareVersion) {
  const auto profiles = bundledDeviceCatalog().profiles();
  const auto profile = std::ranges::find(profiles, modelId, &DeviceProfile::id);
  if (profile == profiles.end()) {
    throw DeviceError("The bundled catalog has no model {}.", modelId);
  }
  const FlashLayout* selected = nullptr;
  for (const auto& layout : profile->flashLayouts) {
    if (layout.format != mode || !layout.recoveryImage || (firmwareVersion && layout.firmwareVersion != *firmwareVersion)) {
      continue;
    }
    if (!selected || layout.firmwareVersion > selected->firmwareVersion) {
      selected = &layout;
    }
  }
  if (!selected) {
    throw DeviceError("No bundled {} firmware for the {}.", modeArgument(mode), profile->modelName);
  }
  return bundledRecoveryImage(*profile, *selected);
}

}  // namespace ob
