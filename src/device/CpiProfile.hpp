#pragma once

#include "Config.hpp"
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <types/types.h>
#include <vector>

namespace ob {

struct CpiPreset {
  u16 xWord;
  u16 yWord;
  u16 code;
  std::optional<u16> measuredCpi;
};

struct CpiTable {
  usize initialPresetIndex;
  std::vector<CpiPreset> presets;
};

enum class CpiProfileSource {
  unknown,
  factory,
  custom,
};

struct SavedCpiProfile {
  CpiTable factory;
  std::optional<CpiTable> custom;
  CpiProfileSource source;
};

[[nodiscard]] SavedCpiProfile decodeSavedCpiProfile(
    std::span<const std::byte, kCpiRecordSize> factory,
    std::span<const std::byte, kCpiRecordSize> custom);
[[nodiscard]] SavedCpiProfile readSavedCpiProfile(const std::function<bool()>& cancelled = {});

}  // namespace ob
