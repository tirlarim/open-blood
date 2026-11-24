#pragma once

#include "Config.hpp"
#include <functional>
#include <optional>

namespace ob {

enum class ClickPreset {
  noSequence,
  doubleHit,
  tripleHit,
  fourCombos,
  rightClick,
  unknown,
};

using ClickAssignments = std::array<ClickPreset, kProgrammableClickModes.size()>;

struct SavedClickAssignments {
  ClickAssignments assignments;
  bool enabled;
  bool swappedButtons;
};

struct ClickProgramming {
  ClickAssignments factory;
  std::optional<SavedClickAssignments> custom;
};

[[nodiscard]] ClickProgramming decodeClickProgramming(std::span<const std::byte> factory, std::span<const std::byte> custom);
[[nodiscard]] std::string_view clickPresetName(ClickPreset preset);
[[nodiscard]] ClickProgramming readClickProgramming(const std::function<bool()>& cancelled);

}  // namespace ob
