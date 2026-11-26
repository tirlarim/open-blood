#pragma once

#include "Config.hpp"
#include <functional>
#include <optional>
#include <variant>
#include <vector>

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

inline constexpr std::array kClickPresetArguments{"double-hit", "triple-hit", "four-combos", "right-click"};
inline constexpr std::array kWritableClickPresets{
    ClickPreset::doubleHit,
    ClickPreset::tripleHit,
    ClickPreset::fourCombos,
    ClickPreset::rightClick};

struct SavedClickAssignments {
  ClickAssignments assignments;
  bool enabled;
  bool swappedButtons;
};

struct ClickProgramming {
  ClickAssignments factory;
  std::optional<SavedClickAssignments> custom;
};

struct ClickPresetChange {
  usize modeIndex;
  ClickPreset preset;
};

struct ClickSwapChange {
  bool enabled;
};

using ClickProgrammingChange = std::variant<ClickPresetChange, ClickSwapChange>;

[[nodiscard]] ClickProgramming decodeClickProgramming(std::span<const std::byte> factory, std::span<const std::byte> custom);
[[nodiscard]] std::vector<std::byte> makeClickProgrammingRecord(std::span<const std::byte> record, const ClickProgrammingChange& change);
[[nodiscard]] std::string_view clickPresetName(ClickPreset preset);
[[nodiscard]] ClickProgramming readClickProgramming(const std::function<bool()>& cancelled);
void saveClickProgramming(const ClickProgrammingChange& change, const std::function<bool()>& cancelled);

}  // namespace ob
