export module ob:core.device.FirmwareRecovery;

import std;
import foundation;
import :core.device.Config;
import :core.device.DeviceCatalog;
import :core.device.DeviceProfile;
import :core.device.FirmwarePatches;

export namespace ob {

// Decodes a WorkShop .sn8encode5 container of any flash size into the image's flash bytes.
[[nodiscard]] std::vector<std::byte> decodeSn8Image(std::span<const std::byte> contents, std::string_view name);

// Returns the normal-mode USB PID that WorkShop derives from the first word of the mouse ID at 0x3ff4.
[[nodiscard]] u16 usbProductIdForMouseId(u16 mouseId);

class RecoveryImage {
public:
  [[nodiscard]] static RecoveryImage load(const DeviceCatalog& catalog, const std::filesystem::path& path, FlashFormat mode);
  // Decodes a WorkShop .sn8encode5 container. The name identifies the image in error messages.
  [[nodiscard]] static RecoveryImage
  decode(const DeviceCatalog& catalog, std::span<const std::byte> contents, FlashFormat mode, std::string_view name);

  // The reports as WorkShop sent them to the captured mouse, with its PID.
  [[nodiscard]] std::span<const HidReport> reports() const { return reports_; }
  // The same reports with another normal-mode USB PID in the device descriptor.
  [[nodiscard]] std::vector<HidReport> reportsFor(u16 productId) const;
  // The placeholder PID of the factory image, which a mouse keeps until WorkShop creates its ID.
  [[nodiscard]] u16 factoryProductId() const { return factoryProductId_; }
  // Applies a firmware patch after checking each original word.
  [[nodiscard]] RecoveryImage patched(const FirmwarePatch& patch) const;
  [[nodiscard]] const FirmwarePatch* patch() const { return patch_; }

  [[nodiscard]] const DeviceProfile& device() const { return device_; }

  [[nodiscard]] const FlashLayout& layout() const { return layout_; }

  [[nodiscard]] std::string_view modeName() const {
    return layout_.format == FlashFormat::keyProgramming ? "Key Programming" : "Click Programming";
  }

private:
  RecoveryImage(std::vector<HidReport> reports, const u16 factoryProductId, const DeviceProfile& device, const FlashLayout& layout)
      : reports_(std::move(reports)), factoryProductId_(factoryProductId), device_(device), layout_(layout) {}

  std::vector<HidReport> reports_;
  u16 factoryProductId_;
  DeviceProfile device_;
  FlashLayout layout_;
  const FirmwarePatch* patch_ = nullptr;
};

}  // namespace ob
