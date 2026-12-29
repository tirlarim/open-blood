export module ob:core.device.ClickProgramming;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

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

// Marks the presets that WorkShop saved with a movement word in each gap. After one of them runs,
// the firmware skips key presses until the mouse restarts. Every save of the record replaces them.
using ClickKeyLocks = std::array<bool, kProgrammableClickModes.size()>;

struct SavedClickAssignments {
  ClickAssignments assignments;
  bool enabled;
  bool swappedButtons;
  ClickKeyLocks keyLocks;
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
// WorkShop's click presets and Triple Fire contain movement words, after which the firmware skips key
// presses until the mouse restarts. Returns OpenBlood's form of such a sequence, and any other sequence
// as it is.
[[nodiscard]] std::vector<u16> withoutKeyLock(std::vector<u16> sequence);
// On mice with an external flash chip, WorkShop keeps these sequences in the chip. Stores OpenBlood's
// form inside the edited record, if the checksums of the saved record tell that the chip holds
// WorkShop's defaults. Otherwise the references could lead to macros of the user, so they stay.
[[nodiscard]] std::vector<std::byte> withoutExternalKeyLocks(std::span<const std::byte> edited, std::span<const std::byte> saved);
[[nodiscard]] std::vector<std::byte> makeClickProgrammingRecord(std::span<const std::byte> record, const ClickProgrammingChange& change);
// Reloads a saved Left Click Programming record. WorkShop selects table 1 with the saved Key Response.
[[nodiscard]] HidReport makeClickTableApplyReport(std::span<const std::byte> record);
[[nodiscard]] std::string_view clickPresetName(ClickPreset preset);
[[nodiscard]] ClickProgramming readClickProgramming(const std::function<bool()>& cancelled);
void saveClickProgramming(const ClickProgrammingChange& change, const std::function<bool()>& cancelled);

}  // namespace ob
