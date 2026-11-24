#include "pch.h"
#include "CpiProfile.hpp"
#include "Error/DeviceError.hpp"
#include "commons/LittleEndian.hpp"
#include <limits>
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

std::array<u16, 2> customCpiChecksums(const CpiWords& words) {
  u32 sum = 0;
  u32 weighted = 0;
  for (usize index = kCpiPresetCountWord; index < words.size(); ++index) {
    sum += words[index];
    weighted += static_cast<u32>(index) * words[index];
  }
  return {static_cast<u16>(sum), static_cast<u16>(weighted)};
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
      .reportRateCode = words[kCpiReportRateWord],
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

std::optional<CpiTable> decodeCustomCpiTable(const CpiWords& words) {
  const auto marker = words[0];
  const auto [sum, weighted] = customCpiChecksums(words);
  if ((marker != 0 && marker != kFlashProfileMarker) || words[1] != kCustomCpiHeader || sum != words[kCpiChecksumWord] ||
      weighted != words[kCpiWeightedChecksumWord]) {
    return std::nullopt;
  }
  return decodeCpiTable(words, true);
}

}  // namespace

CpiRecord makeStartupCpiRecord(CpiRecord record, const usize presetIndex) {
  auto words = unpackCpiWords(record);
  const auto table = decodeCustomCpiTable(words);
  if (words[0] != kFlashProfileMarker || !table) {
    throw DeviceError("Saving a startup preset requires a valid, enabled custom CPI profile.");
  }
  const auto enabledCount = *table->enabledPresetCount;
  if (presetIndex >= enabledCount) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, enabledCount);
  }

  words[kCpiInitialPresetWord] = static_cast<u16>(presetIndex);
  const auto [sum, weighted] = customCpiChecksums(words);
  storeLittleEndianWord(record, kCpiInitialPresetWord * kFlashWordSize, words[kCpiInitialPresetWord]);
  storeLittleEndianWord(record, kCpiChecksumWord * kFlashWordSize, sum);
  storeLittleEndianWord(record, kCpiWeightedChecksumWord * kFlashWordSize, weighted);
  return record;
}

std::array<HidReport, kCpiWriteChunkCount> makeCpiWriteChunks(const CpiRecord& record) {
  static_assert(kCpiRecordSize % kProfileWriteChunkSize == 0);
  std::array<HidReport, kCpiWriteChunkCount> chunks{};
  for (usize index = 0; index < chunks.size(); ++index) {
    const auto address = kCustomCpiWord + index * kProfileWriteChunkWords;
    auto& chunk = chunks[index];
    chunk = {
        kReportId,
        kProfileTransfer,
        kProfileWriteChunk,
        static_cast<std::byte>(address >> 8u),
        static_cast<std::byte>(address & 0xffu),
        kProfileWriteFlag};
    std::ranges::copy(std::span{record}.subspan(index * kProfileWriteChunkSize, kProfileWriteChunkSize), chunk.begin() + kFlashHeaderSize);
  }
  // The validity marker is published by the separate finish report.
  storeLittleEndianWord(chunks.front(), kFlashHeaderSize, kCustomCpiHeader);
  return chunks;
}

HidReport makeCpiSelectionReport(const SavedCpiProfile& profile, const usize presetIndex) {
  const auto* table = &profile.factory;
  if (profile.source == CpiProfileSource::custom && profile.custom) {
    table = &*profile.custom;
  } else if (profile.source != CpiProfileSource::factory) {
    throw DeviceError("Could not identify the CPI profile in use.");
  }

  const auto enabledCount = table->enabledPresetCount.value_or(table->presets.size());
  if (presetIndex >= table->presets.size() || presetIndex >= enabledCount) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, enabledCount);
  }

  const auto& preset = table->presets[presetIndex];
  constexpr auto maxReportValue = std::numeric_limits<u8>::max();
  if (preset.xWord > maxReportValue || preset.yWord > maxReportValue || preset.code > maxReportValue ||
      table->reportRateCode > maxReportValue) {
    throw DeviceError("CPI preset {} contains values outside the supported HID report format.", presetIndex + 1);
  }

  HidReport report{kReportId, kSetLiveCpiPreset};
  const std::array payload{
      static_cast<std::byte>(enabledCount - 1),
      static_cast<std::byte>(presetIndex),
      static_cast<std::byte>(preset.xWord),
      static_cast<std::byte>(preset.yWord),
      static_cast<std::byte>(preset.code),
      static_cast<std::byte>(table->reportRateCode)};
  std::ranges::copy(payload, report.begin() + kCpiSelectionOffset);
  return report;
}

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
  auto customTable = decodeCustomCpiTable(customWords);

  // The firmware selects its factory table when the low byte of the custom marker differs.
  auto source = CpiProfileSource::factory;
  if (static_cast<u8>(marker) == static_cast<u8>(kFlashProfileMarker)) {
    source = customTable ? CpiProfileSource::custom : CpiProfileSource::unknown;
  }
  return {.factory = std::move(*factoryTable), .custom = std::move(customTable), .source = source};
}

}  // namespace ob
