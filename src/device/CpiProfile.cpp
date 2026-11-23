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

std::optional<u16> knownCustomCpiAxis(const u16 axisWord, const u16 presetCode) {
  for (const auto& [code, scale, cpi] : kKnownCustomCpiAxes) {
    if (code == presetCode && scale == axisWord) {
      return cpi;
    }
  }
  return std::nullopt;
}

std::optional<CpiAxes> knownCustomCpi(const CpiPreset& preset) {
  const auto x = knownCustomCpiAxis(preset.xWord, preset.code);
  const auto y = knownCustomCpiAxis(preset.yWord, preset.code);
  if (x && y) {
    return CpiAxes{.x = *x, .y = *y};
  }
  return std::nullopt;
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
    if (custom) {
      preset.cpi = knownCustomCpi(preset);
    }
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
