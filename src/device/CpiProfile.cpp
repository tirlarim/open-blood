#include "pch.h"
#include "CpiProfile.hpp"
#include "Error/DeviceError.hpp"
#include "commons/LittleEndian.hpp"
#include <utility>

namespace ob {
namespace {

using CpiWords = std::array<u16, kCpiRecordWords>;

CpiWords unpackCpiWords(const std::span<const std::byte, kCpiRecordSize> record) {
  CpiWords words{};
  for (usize index = 0; index < words.size(); ++index) {
    words[index] = littleEndianWord(record, index * kFlashWordSize);
  }
  return words;
}

bool validCustomCpiChecksums(const CpiWords& words) {
  u32 sum = 0;
  u32 weighted = 0;
  for (usize index = kCpiPresetCountWord; index < words.size(); ++index) {
    sum += words[index];
    weighted += static_cast<u32>(index) * words[index];
  }
  return static_cast<u16>(sum) == words[kCpiChecksumWord] && static_cast<u16>(weighted) == words[kCpiWeightedChecksumWord];
}

std::optional<u16> decodeLinkedCpi(const u16 code) {
  const u32 registerValue = static_cast<u32>(code) + 1;
  const u32 cpi = (registerValue * kLinkedCpiRegisterStep + kCpiStep / 2) / kCpiStep * kCpiStep;
  if (cpi >= kCpiStep && cpi <= kMaxCpiBeforeScaling && (cpi + kLinkedCpiRegisterStep / 2) / kLinkedCpiRegisterStep == registerValue) {
    return static_cast<u16>(cpi);
  }
  return std::nullopt;
}

u32 scaledCpi(const u32 baseCpi, const u16 scale) {
  constexpr u32 scaledStep = kCpiUnitScale * kCpiStep;
  return (baseCpi * scale + scaledStep / 2) / scaledStep * kCpiStep;
}

std::optional<CpiAxes> decodePresetCpi(const CpiPreset& preset, const bool custom) {
  if (custom && preset.xWord == kCpiUnitScale && preset.yWord == kCpiUnitScale) {
    if (const auto cpi = decodeLinkedCpi(preset.code)) {
      return CpiAxes{.x = *cpi, .y = *cpi};
    }
  }

  const auto code = std::ranges::find(kScaledCpiCodes, preset.code);
  const auto maxScale = std::max(preset.xWord, preset.yWord);
  if (code == kScaledCpiCodes.end() || maxScale < kCpiUnitScale || (maxScale > kCpiUnitScale && preset.code != kScaledCpiCodes.back())) {
    return std::nullopt;
  }

  const auto baseCpi = static_cast<u32>(code - kScaledCpiCodes.begin() + 1) * kCpiStep;
  const auto x = scaledCpi(baseCpi, preset.xWord);
  const auto y = scaledCpi(baseCpi, preset.yWord);
  if (x < kCpiStep || y < kCpiStep || x > kMaxCpi || y > kMaxCpi) {
    return std::nullopt;
  }
  return CpiAxes{.x = static_cast<u16>(x), .y = static_cast<u16>(y)};
}

std::optional<CpiTable> decodeCpiTable(const CpiWords& words, const bool custom) {
  static_assert(kFirstCpiPresetWord + kMaxCpiPresets * kCpiPresetWords <= kCpiRecordWords);
  static_assert(kWorkShopCpiPresetCount <= kMaxCpiPresets);
  const usize enabledCount = static_cast<usize>(words[kCpiPresetCountWord]) + 1;
  const usize initialPreset = words[kCpiInitialPresetWord];
  if (enabledCount > kMaxCpiPresets || initialPreset >= enabledCount) {
    return std::nullopt;
  }

  // WorkShop retains all five custom slots when it disables presets at the end.
  const usize count = custom ? std::max(enabledCount, kWorkShopCpiPresetCount) : enabledCount;
  CpiTable table{
      .initialPresetIndex = initialPreset,
      .enabledPresetCount = custom ? std::optional{enabledCount} : std::nullopt,
      .presets = {},
  };
  table.presets.reserve(count);
  for (usize index = 0; index < count; ++index) {
    const usize offset = kFirstCpiPresetWord + index * kCpiPresetWords;
    CpiPreset preset{.xWord = words[offset], .yWord = words[offset + 1], .code = words[offset + 2], .cpi = std::nullopt};
    preset.cpi = decodePresetCpi(preset, custom);
    table.presets.push_back(preset);
  }
  return table;
}

}  // namespace

std::optional<u8> decodeActiveCpiPreset(const std::span<const std::byte> report) {
  if (report.size() != kReportSize || report[0] != kReportId || report[1] != kLiveStatusReport || report[2] != std::byte{} ||
      report[kLiveButtonOffset] != std::byte{} || (report[kLiveCpiPresetOffset] & kLiveCpiPressFlag) != std::byte{}) {
    return std::nullopt;
  }
  return std::to_integer<u8>(report[kLiveCpiPresetOffset] & kLiveCpiPresetMask);
}

SavedCpiProfile decodeSavedCpiProfile(
    const std::span<const std::byte, kCpiRecordSize> factory,
    const std::span<const std::byte, kCpiRecordSize> custom) {
  const auto factoryWords = unpackCpiWords(factory);
  auto factoryTable = decodeCpiTable(factoryWords, false);
  if (factoryWords[0] != kFlashProfileMarker || factoryWords[1] != kFlashProfileMarker || !factoryTable) {
    throw DeviceError("Unrecognized factory CPI table.");
  }

  const auto customWords = unpackCpiWords(custom);
  const auto marker = customWords[0];
  std::optional<CpiTable> customTable;
  if ((marker == 0 || marker == kFlashProfileMarker) && customWords[1] == kCustomCpiHeader && validCustomCpiChecksums(customWords)) {
    customTable = decodeCpiTable(customWords, true);
  }

  // The firmware selects its factory table when the low byte of the custom marker differs.
  auto source = CpiProfileSource::factory;
  if (static_cast<u8>(marker) == static_cast<u8>(kFlashProfileMarker)) {
    source = customTable ? CpiProfileSource::custom : CpiProfileSource::unknown;
  }
  return {.factory = std::move(*factoryTable), .custom = std::move(customTable), .source = source};
}

}  // namespace ob
