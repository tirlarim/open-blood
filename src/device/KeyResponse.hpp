#pragma once

#include "Config.hpp"
#include <array>
#include <cstddef>
#include <functional>
#include <types/types.h>

namespace ob {

using KeyResponseHeader = std::array<std::byte, kKeyResponseHeaderSize>;

struct KeyResponse {
  u8 milliseconds;
  bool customProfile;
};

[[nodiscard]] KeyResponse decodeKeyResponse(const KeyResponseHeader& factory, const KeyResponseHeader& custom);
[[nodiscard]] KeyResponse readSavedKeyResponse(const std::function<bool()>& cancelled = {});

}  // namespace ob
