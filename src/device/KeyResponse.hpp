#pragma once

#include "Config.hpp"
#include <array>
#include <cstddef>
#include <functional>
#include <span>
#include <types/types.h>
#include <vector>

namespace ob {

using KeyResponseHeader = std::array<std::byte, kKeyResponseHeaderSize>;

struct KeyResponse {
  u8 milliseconds;
  bool customProfile;
};

[[nodiscard]] KeyResponse decodeKeyResponse(const KeyResponseHeader& factory, const KeyResponseHeader& custom);
[[nodiscard]] usize buttonProfileSize(std::span<const std::byte, kButtonProfileHeaderSize> header);
[[nodiscard]] std::vector<std::byte> makeKeyResponseRecord(std::span<const std::byte> record, u8 milliseconds);
[[nodiscard]] HidReport makeKeyResponseApplyReport(std::span<const std::byte, kButtonProfileHeaderSize> header);
[[nodiscard]] KeyResponse readSavedKeyResponse(const std::function<bool()>& cancelled = {});
void saveKeyResponse(u8 milliseconds, const std::function<bool()>& cancelled = {});

}  // namespace ob
