export module ob:platform.DeviceCatalogResources;

import std;
import foundation;
import :core.device.DeviceProfile;
import :core.device.FirmwareRecovery;

export namespace ob {

// Returns a file from resources/ that CMake compiled into the engine, or an empty span.
[[nodiscard]] std::span<const std::byte> bundledResource(std::string_view path);

// Returns the verified default custom button record of the layout, or an empty span.
[[nodiscard]] std::span<const std::byte> bundledDefaultButtonProfile(const FlashLayout& layout);

// Decodes the verified image that the bundled catalog records for this layout.
[[nodiscard]] RecoveryImage bundledRecoveryImage(const DeviceProfile& profile, const FlashLayout& layout);

// Selects a bundled image for the model and mode. Without a version, the newest image is used.
[[nodiscard]] RecoveryImage bundledRecoveryImage(std::string_view modelId, FlashFormat mode, std::optional<u8> firmwareVersion = {});

}  // namespace ob
