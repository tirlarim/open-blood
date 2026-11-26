#include "Lighting.hpp"
#include "Error/DeviceError.hpp"
#include "ProfileRecord.hpp"
#include "core/commons/LittleEndian.hpp"
#include <utility>

namespace ob {
namespace {

std::optional<usize> lightingSectionOffset(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    return std::nullopt;
  }
  const usize section = littleEndianWord(record, kLightingSectionPointerWord * kFlashWordSize);
  const usize firstTable = littleEndianWord(record, kFirstButtonTablePointerWord * kFlashWordSize) + kFirstButtonTableOffset;
  if (section < kButtonProfileHeaderSize / kFlashWordSize || section + kLightingOffWords.size() != firstTable ||
      firstTable >= record.size() / kFlashWordSize) {
    return std::nullopt;
  }
  return section * kFlashWordSize;
}

u16 effectBits(const LightingEffect effect) {
  const auto code = std::to_underlying(effect);
  if (code >= kLightingEffects.size()) {
    throw DeviceError("Unrecognized lighting effect code {}.", code);
  }
  return static_cast<u16>(static_cast<u16>(code) << 8u);
}

}  // namespace

u8 decodeBrightness(const std::byte value) {
  const auto level = std::to_integer<u8>(value);
  if (level > kMaxBrightness) {
    throw DeviceError("Unrecognized brightness level 0x{:02x}.", level);
  }
  return level;
}

HidReport makeBrightnessWriteReport(const u8 level) {
  if (level > kMaxBrightness) {
    throw DeviceError("Brightness must be between 0 and {}.", kMaxBrightness);
  }
  HidReport report{kReportId, kBrightness};
  report[kBrightnessWriteFlagOffset] = kBrightnessWriteFlag;
  report[kBrightnessLevelOffset] = static_cast<std::byte>(level);
  return report;
}

std::optional<LightingEffect> decodeSavedLightingEffect(const std::span<const std::byte> record) {
  const auto offset = lightingSectionOffset(record);
  if (!offset) {
    return std::nullopt;
  }
  const auto code = std::to_integer<u8>(record[*offset + 1]);
  if (code >= kLightingEffects.size()) {
    return std::nullopt;
  }
  const auto effect = static_cast<LightingEffect>(code);
  const auto bits = effectBits(effect);
  for (usize index = 0; index < kLightingOffWords.size(); ++index) {
    const auto expected = (index % 2 == 0) ? (kLightingOffWords[index] | bits) : kLightingOffWords[index];
    if (std::cmp_not_equal(littleEndianWord(record, *offset + index * kFlashWordSize), expected)) {
      return std::nullopt;
    }
  }
  return effect;
}

std::vector<std::byte> makeLightingEffectRecord(const std::span<const std::byte> record, const LightingEffect effect) {
  verifyCustomButtonProfile(record);
  const auto offset = lightingSectionOffset(record);
  if (!offset || !decodeSavedLightingEffect(record)) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  const auto bits = effectBits(effect);
  std::vector<std::byte> updated(record.begin(), record.end());
  for (usize index = 0; index < kLightingOffWords.size(); index += 2) {
    storeLittleEndianWord(updated, *offset + index * kFlashWordSize, static_cast<u16>(kLightingOffWords[index] | bits));
  }
  updateProfileChecksums(updated);
  return updated;
}

std::string_view lightingEffectName(const LightingEffect effect) {
  const auto code = std::to_underlying(effect);
  if (code >= kLightingEffects.size()) {
    throw DeviceError("Unrecognized lighting effect code {}.", code);
  }
  return kLightingEffects[code].label;
}

}  // namespace ob
