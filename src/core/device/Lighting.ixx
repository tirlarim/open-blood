export module ob:core.device.Lighting;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

enum class LightingEffect : u8 { lightsOff, neonGlare, constant, breathing };

struct LightingEffectOption {
  LightingEffect effect;
  std::string_view argument;
  std::string_view label;
};

inline constexpr std::array kLightingEffects{
    LightingEffectOption{LightingEffect::lightsOff, "lights-off", "Lights Off"},
    LightingEffectOption{LightingEffect::neonGlare, "neon-glare", "Neon Glare System"},
    LightingEffectOption{LightingEffect::constant, "constant", "Constant Light"},
    LightingEffectOption{LightingEffect::breathing, "breathing", "Breathing"},
};

struct LightingColor {
  u8 red;
  u8 green;
  u8 blue;

  bool operator==(const LightingColor&) const = default;
};

// The lighting section holds 7 entries of two words: effect << 8 | red, then green << 8 | blue.
inline constexpr usize kLightingPaletteSize = kLightingOffWords.size() / 2;
using LightingPalette = std::array<LightingColor, kLightingPaletteSize>;
// The smooth-palette speed levels. 0 keeps the stock Breathing speed.
inline constexpr u8 kMaxLightingSpeed = 7;

// The smooth-palette Breathing variants: a colour fade, one colour per breath shaped by a brightness wave, or
// separate red, green, and blue curves.
enum class LightingWave : u8 { fade, sine, log, steps, sawtooth, channels };

struct LightingWaveOption {
  LightingWave wave;
  std::string_view argument;
};

inline constexpr std::array kLightingWaves{
    LightingWaveOption{LightingWave::fade, "fade"},
    LightingWaveOption{LightingWave::sine, "sine"},
    LightingWaveOption{LightingWave::log, "log"},
    LightingWaveOption{LightingWave::steps, "steps"},
    LightingWaveOption{LightingWave::sawtooth, "sawtooth"},
    LightingWaveOption{LightingWave::channels, "channels"},
};

// The shape of one channel in channel mode. The firmware shows any higher value as constant.
enum class LightingCurve : u8 { triangle, sine, log, steps, sawtooth, constant };

struct LightingCurveOption {
  LightingCurve curve;
  std::string_view argument;
};

inline constexpr std::array kLightingCurves{
    LightingCurveOption{LightingCurve::triangle, "triangle"},
    LightingCurveOption{LightingCurve::sine, "sine"},
    LightingCurveOption{LightingCurve::log, "log"},
    LightingCurveOption{LightingCurve::steps, "steps"},
    LightingCurveOption{LightingCurve::sawtooth, "sawtooth"},
    LightingCurveOption{LightingCurve::constant, "constant"},
};

// One channel in channel mode. Every Breathing level step adds speed to a 16-bit phase, so one cycle takes
// 128 / speed breaths of the selected Breathing speed. The channel shows low + (high - low) * curve(phase).
struct LightingChannel {
  u8 speed;
  LightingCurve curve;
  u8 phase;
  u8 low;
  u8 high;

  bool operator==(const LightingChannel&) const = default;
};

// Red, green, and blue. Profile entries 0-4 store speed, curve, phase, low, and high as one color each.
using LightingChannels = std::array<LightingChannel, 3>;
inline constexpr std::array<std::string_view, 3> kLightingChannelNames{"red", "green", "blue"};

// The fields to change in one channel. Unset fields keep their saved values.
struct LightingChannelChange {
  std::optional<u8> speed;
  std::optional<LightingCurve> curve;
  std::optional<u8> phase;
  std::optional<u8> low;
  std::optional<u8> high;
};
inline constexpr std::string_view kSmoothPalettePatch = "smooth-palette";

struct LightingStatus {
  u8 activeBrightness;
  std::optional<u8> savedBrightness;
  std::optional<LightingEffect> savedEffect;
  std::optional<LightingPalette> savedPalette;
  std::optional<u8> savedSpeed;
  std::optional<LightingWave> savedWave;
  std::optional<LightingChannels> savedChannels;
};

[[nodiscard]] u8 decodeBrightness(std::byte value);
[[nodiscard]] HidReport makeBrightnessWriteReport(u8 level);
[[nodiscard]] std::optional<LightingEffect> decodeSavedLightingEffect(std::span<const std::byte> record);
[[nodiscard]] std::vector<std::byte> makeLightingEffectRecord(std::span<const std::byte> record, LightingEffect effect);
[[nodiscard]] std::optional<LightingPalette> decodeSavedLightingPalette(std::span<const std::byte> record);
[[nodiscard]] std::vector<std::byte> makeLightingPaletteRecord(std::span<const std::byte> record, const LightingPalette& palette);
[[nodiscard]] std::optional<u8> decodeSavedLightingSpeed(std::span<const std::byte> record);
[[nodiscard]] std::vector<std::byte> makeLightingSpeedRecord(std::span<const std::byte> record, u8 speed);
[[nodiscard]] std::optional<LightingWave> decodeSavedLightingWave(std::span<const std::byte> record);
// Selects Breathing with the wave.
[[nodiscard]] std::vector<std::byte> makeLightingWaveRecord(std::span<const std::byte> record, LightingWave wave);
[[nodiscard]] std::string_view lightingWaveName(LightingWave wave);
[[nodiscard]] std::string_view lightingCurveName(LightingCurve curve);
[[nodiscard]] LightingChannels decodeLightingChannels(const LightingPalette& palette);
[[nodiscard]] LightingPalette encodeLightingChannels(const LightingPalette& palette, const LightingChannels& channels);
// Selects Breathing in channel mode and changes one channel. Entering channel mode turns the other channels off.
[[nodiscard]] std::vector<std::byte>
makeLightingChannelRecord(std::span<const std::byte> record, usize channel, const LightingChannelChange& change);
[[nodiscard]] std::string_view lightingEffectName(LightingEffect effect);
// Accepts RRGGBB with an optional leading #.
[[nodiscard]] std::optional<LightingColor> parseLightingColor(std::string_view text);
[[nodiscard]] HidReport makeLightingColorSourceReport(bool hostColor);
[[nodiscard]] HidReport makeLiveLightingReport(LightingEffect effect, LightingColor color);
[[nodiscard]] LightingStatus readLighting(const std::function<bool()>& cancelled = {});
void saveBrightness(u8 level, const std::function<bool()>& cancelled = {});
void saveLightingEffect(LightingEffect effect, const std::function<bool()>& cancelled = {});
// Neon Glare shows these colors only with the profile-palette firmware patch.
void saveLightingPalette(const LightingPalette& palette, const std::function<bool()>& cancelled = {});
// Requires the smooth-palette firmware patch: stock Neon Glare stops stepping when the high nibble is set.
void saveLightingSpeed(u8 speed, const std::function<bool()>& cancelled = {});
// Requires the smooth-palette firmware patch and selects Breathing.
void saveLightingWave(LightingWave wave, const std::function<bool()>& cancelled = {});
// Requires the smooth-palette firmware patch and selects Breathing in channel mode.
void saveLightingChannel(usize channel, const LightingChannelChange& change, const std::function<bool()>& cancelled = {});
// Shows a constant host color until the mouse reconnects. Nothing is written to flash.
void applyLightingColor(LightingColor color, const std::function<bool()>& cancelled = {});
// Returns to the saved effect and colors.
void resetLightingColor(const std::function<bool()>& cancelled = {});

}  // namespace ob
