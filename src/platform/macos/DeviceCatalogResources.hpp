#pragma once

#include "core/device/DeviceProfile.hpp"
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace ob {

class RecoveryImage;

// Returns a file from resources/ that CMake compiled into the engine, or an empty span.
[[nodiscard]] std::span<const std::byte> bundledResource(std::string_view path);

// Decodes the verified image that the bundled catalog records for this layout.
[[nodiscard]] RecoveryImage bundledRecoveryImage(const DeviceProfile& profile, const FlashLayout& layout);

// Selects a bundled image for the model and mode. Without a version, the newest image is used.
[[nodiscard]] RecoveryImage bundledRecoveryImage(std::string_view modelId, FlashFormat mode, std::optional<u8> firmwareVersion = {});

}  // namespace ob
