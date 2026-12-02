export module ob:core.device.WheelColor;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

// The scroll wheel LED has a red and a green die on plain GPIO pins. The wheel-color firmware patch mixes them
// in a timer interrupt, so a slot takes any red and green level. The LED has no blue.
struct WheelColor {
  u8 red;
  u8 green;

  bool operator==(const WheelColor&) const = default;
};

// The stock wheel code shows one of three colors: for the click modes 1, N, and 3 in Click Programming. Key
// Programming keeps the first one in every button profile. The blink patterns use the same slots.
inline constexpr usize kWheelColorSlots = 3;
using WheelColors = std::array<WheelColor, kWheelColorSlots>;
inline constexpr WheelColors kStockWheelColors{{{.red = 0xff, .green = 0x00}, {.red = 0x00, .green = 0xff}, {.red = 0xff, .green = 0xff}}};
inline constexpr std::string_view kWheelColorPatch = "wheel-color";
// Custom CPI record word 120 holds the marker and words 121-123 the slots, red in the low byte. Records that
// WorkShop writes leave words 53-127 at zero, so a WorkShop CPI edit returns the wheel to the stock colors.
inline constexpr usize kCpiWheelMarkerWord = 120;
inline constexpr u16 kWheelColorMarker = 0x5743;

struct WheelColorStatus {
  // Whether the mouse runs every word of the wheel-color patch.
  bool patch{};
  // The saved colors; without them the patch shows the stock colors.
  std::optional<WheelColors> saved;
};

[[nodiscard]] std::optional<WheelColors> decodeWheelColors(std::span<const std::byte, kCpiRecordSize> record);
// Stores the colors, or removes them with nullopt, and updates the record checksums.
[[nodiscard]] CpiRecord makeWheelColorRecord(CpiRecord record, const std::optional<WheelColors>& colors);
// Carries the saved wheel colors into a CPI record that an edit rebuilt without them.
[[nodiscard]] CpiRecord keepWheelColors(std::span<const std::byte, kCpiRecordSize> saved, CpiRecord updated);
// Accepts RRGGBB with blue 00 and an optional leading #.
[[nodiscard]] std::optional<WheelColor> parseWheelColor(std::string_view text);
[[nodiscard]] WheelColorStatus readWheelColors(const std::function<bool()>& cancelled = {});
// Requires the wheel-color firmware patch. The mouse shows the color at once.
void saveWheelColor(usize slot, WheelColor color, const std::function<bool()>& cancelled = {});
// Saves all slots in one write. Requires the wheel-color firmware patch.
void saveWheelColors(const WheelColors& colors, const std::function<bool()>& cancelled = {});
// Returns the wheel to the stock colors.
void resetWheelColors(const std::function<bool()>& cancelled = {});

}  // namespace ob
