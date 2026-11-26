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

struct LightingStatus {
  u8 activeBrightness;
  std::optional<u8> savedBrightness;
  std::optional<LightingEffect> savedEffect;
};

[[nodiscard]] u8 decodeBrightness(std::byte value);
[[nodiscard]] HidReport makeBrightnessWriteReport(u8 level);
[[nodiscard]] std::optional<LightingEffect> decodeSavedLightingEffect(std::span<const std::byte> record);
[[nodiscard]] std::vector<std::byte> makeLightingEffectRecord(std::span<const std::byte> record, LightingEffect effect);
[[nodiscard]] std::string_view lightingEffectName(LightingEffect effect);
[[nodiscard]] LightingStatus readLighting(const std::function<bool()>& cancelled = {});
void saveBrightness(u8 level, const std::function<bool()>& cancelled = {});
void saveLightingEffect(LightingEffect effect, const std::function<bool()>& cancelled = {});

}  // namespace ob
