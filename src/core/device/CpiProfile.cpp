module ob;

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

u32 linkedCpiCode(const u32 cpi) {
  return (cpi + kLinkedCpiRegisterStep / 2) / kLinkedCpiRegisterStep - 1;
}

std::optional<u16> decodeLinkedCpi(const u16 code) {
  const u32 registerValue = static_cast<u32>(code) + 1;
  const u32 cpi = (registerValue * kLinkedCpiRegisterStep + kCpiStep / 2) / kCpiStep * kCpiStep;
  if (cpi >= kCpiStep && cpi <= kMaxCpiBeforeScaling && linkedCpiCode(cpi) == code) {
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
      .sensorCalibrationCode = static_cast<u8>(words[kCpiSensorCalibrationWord]),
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

std::optional<CpiTable> decodeCustomCpiTable(const CpiWords& words, const std::span<const std::byte, kCpiRecordSize> record) {
  const auto marker = words[0];
  const auto [sum, weighted] = profileChecksums(record);
  if ((marker != 0 && marker != kFlashProfileMarker) || words[1] != kCustomCpiHeader || sum != words[kProfileChecksumWord] ||
      weighted != words[kProfileWeightedChecksumWord]) {
    return std::nullopt;
  }
  return decodeCpiTable(words, true);
}

CpiTable requireEnabledCustomCpiTable(const CpiWords& words, const CpiRecord& record) {
  auto table = decodeCustomCpiTable(words, record);
  if (words[0] != kFlashProfileMarker || !table) {
    throw DeviceError("Editing CPI presets requires a valid, enabled custom CPI profile.");
  }
  return std::move(*table);
}

CpiRecord packCustomCpiRecord(const CpiWords& words) {
  CpiRecord record{};
  for (usize index = 0; index < words.size(); ++index) {
    storeLittleEndianWord(record, index * kFlashWordSize, words[index]);
  }
  updateProfileChecksums(record);
  return record;
}

std::array<u16, kCpiPresetWords> encodeCpiAxes(const CpiAxes cpi) {
  const auto valid = [](const u16 value) {
    return value >= kCpiStep && value <= kMaxCpi && value % kCpiStep == 0;
  };
  if (!valid(cpi.x) || !valid(cpi.y)) {
    throw DeviceError("CPI must be a multiple of {} from {} to {}.", kCpiStep, kCpiStep, kMaxCpi);
  }
  if (cpi.x == cpi.y && cpi.x <= kMaxCpiBeforeScaling) {
    return {kCpiUnitScale, kCpiUnitScale, static_cast<u16>(linkedCpiCode(cpi.x))};
  }
  const auto baseCpi = static_cast<u32>(std::min<usize>(std::max(cpi.x, cpi.y), kMaxCpiBeforeScaling));
  const auto scale = [baseCpi](const u16 value) {
    return static_cast<u16>((value * u32{kCpiUnitScale} + baseCpi / 2) / baseCpi);
  };
  return {scale(cpi.x), scale(cpi.y), kScaledCpiCodes[baseCpi / kCpiStep - 1]};
}

}  // namespace

CpiRecord makeCustomCpiRecordFromFactory(const std::span<const std::byte, kCpiRecordSize> factory) {
  const auto factoryWords = unpackCpiWords(factory);
  const auto table = decodeCpiTable(factoryWords, false);
  if (!table) {
    throw DeviceError("The factory CPI record is not recognized, so a custom CPI profile cannot be created.");
  }
  // The same layout WorkShop writes when it creates the record: the factory presets in the
  // custom encoding, unused slots cleared, and WorkShop's fixed table.
  CpiWords words{};
  words[0] = kFlashProfileMarker;
  words[1] = kCustomCpiHeader;
  words[kCpiPresetCountWord] = factoryWords[kCpiPresetCountWord];
  words[kCpiInitialPresetWord] = factoryWords[kCpiInitialPresetWord];
  for (usize index = 0; index < table->presets.size(); ++index) {
    const auto& cpi = table->presets[index].cpi;
    if (!cpi) {
      throw DeviceError("Factory CPI preset {} is not recognized, so a custom CPI profile cannot be created.", index + 1);
    }
    std::ranges::copy(encodeCpiAxes(*cpi), words.begin() + static_cast<isize>(kFirstCpiPresetWord + index * kCpiPresetWords));
  }
  words[kCpiReportRateWord] = factoryWords[kCpiReportRateWord];
  // The high byte is 0xff in the factory record and 0 in WorkShop's records.
  words[kCpiSensorCalibrationWord] = factoryWords[kCpiSensorCalibrationWord] & 0x00ffu;
  std::ranges::copy(kCpiWorkShopTable, words.begin() + kCpiWorkShopTableWord);
  return packCustomCpiRecord(words);
}

CpiRecord editableCustomCpiRecord(const CpiRecord& factory, const CpiRecord& custom) {
  const auto words = unpackCpiWords(custom);
  if (words[0] == kFlashProfileMarker && decodeCustomCpiTable(words, custom)) {
    return custom;
  }
  // The mouse uses its factory record, so edits start from the values it shows.
  return makeCustomCpiRecordFromFactory(factory);
}

CpiRecord makeStartupCpiRecord(const CpiRecord& record, const usize presetIndex) {
  auto words = unpackCpiWords(record);
  const auto table = requireEnabledCustomCpiTable(words, record);
  const auto enabledCount = *table.enabledPresetCount;
  if (presetIndex >= enabledCount) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, enabledCount);
  }

  words[kCpiInitialPresetWord] = static_cast<u16>(presetIndex);
  return packCustomCpiRecord(words);
}

CpiRecord makeEditedCpiRecord(const CpiRecord& record, const usize presetIndex, const CpiAxes cpi) {
  auto words = unpackCpiWords(record);
  const auto table = requireEnabledCustomCpiTable(words, record);
  if (presetIndex >= table.presets.size()) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, table.presets.size());
  }
  const auto& current = table.presets[presetIndex];
  if (current.cpi == cpi) {
    return record;
  }
  const auto encoded = encodeCpiAxes(cpi);
  std::ranges::copy(encoded, words.begin() + static_cast<isize>(kFirstCpiPresetWord + presetIndex * kCpiPresetWords));
  return packCustomCpiRecord(words);
}

CpiRecord makeCpiPresetAvailabilityRecord(const CpiRecord& record, const usize presetIndex, const bool enabled) {
  auto words = unpackCpiWords(record);
  const auto table = requireEnabledCustomCpiTable(words, record);
  if (presetIndex >= table.presets.size()) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, table.presets.size());
  }
  const auto enabledCount = *table.enabledPresetCount;
  if ((presetIndex < enabledCount) == enabled) {
    return record;
  }
  if (enabled && presetIndex != enabledCount) {
    throw DeviceError("Enable preset {} before preset {}. Enabled presets must be consecutive.", enabledCount + 1, presetIndex + 1);
  }
  if (!enabled) {
    if (presetIndex + 1 != enabledCount) {
      throw DeviceError("Disable preset {} first. Enabled presets must be consecutive.", enabledCount);
    }
    if (presetIndex == table.initialPresetIndex) {
      throw DeviceError("Choose another startup CPI preset before disabling preset {}.", presetIndex + 1);
    }
  }
  words[kCpiPresetCountWord] = static_cast<u16>(enabled ? enabledCount : enabledCount - 2);
  return packCustomCpiRecord(words);
}

CpiRecord makeCustomCpiStateRecord(CpiRecord record, const bool enabled) {
  if (!decodeCustomCpiTable(unpackCpiWords(record), record)) {
    throw DeviceError("Changing the profile source requires a valid saved custom CPI profile.");
  }
  storeLittleEndianWord(record, 0, enabled ? kFlashProfileMarker : u16{0});
  return record;
}

CpiRecord makeCustomCpiSourceRecord(const CpiRecord& factory, const CpiRecord& custom, const bool enabled) {
  // Enabling keeps a saved custom record, even a disabled one. Without one it creates it from the
  // factory record.
  if (enabled && !decodeCustomCpiTable(unpackCpiWords(custom), custom)) {
    return makeCustomCpiRecordFromFactory(factory);
  }
  return makeCustomCpiStateRecord(custom, enabled);
}

CpiRecord makeReportingRateRecord(CpiRecord record, const u16 hertz) {
  if (littleEndianWord(record, 0) != kFlashProfileMarker || !decodeCustomCpiTable(unpackCpiWords(record), record)) {
    throw DeviceError("Saving the reporting rate requires a valid, enabled custom CPI profile.");
  }
  storeLittleEndianWord(record, kCpiReportRateWord * kFlashWordSize, encodeReportingRate(hertz));
  updateProfileChecksums(record);
  return record;
}

CpiRecord makeSensorCalibrationRecord(CpiRecord record, const SensorCalibration calibration) {
  if (littleEndianWord(record, 0) != kFlashProfileMarker || !decodeCustomCpiTable(unpackCpiWords(record), record)) {
    throw DeviceError("Saving sensor calibration requires a valid, enabled custom CPI profile.");
  }
  auto& code = record[kCpiSensorCalibrationWord * kFlashWordSize];
  code = static_cast<std::byte>(encodeSensorCalibration(calibration, std::to_integer<u8>(code)));
  updateProfileChecksums(record);
  return record;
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

LiveStatusRejection classifyLiveStatusReport(const std::span<const std::byte> report) {
  if (report.size() != kReportSize || report[0] != kReportId || report[1] != kLiveStatusReport) {
    return LiveStatusRejection::otherReport;
  }
  if ((report[2] & kLiveStatusFlagsMask) != std::byte{}) {
    return LiveStatusRejection::statusFlags;
  }
  if (report[kLiveButtonOffset] != std::byte{}) {
    return LiveStatusRejection::buttonHeld;
  }
  if ((report[kLiveCpiPresetOffset] & kLiveCpiPressFlag) != std::byte{}) {
    return LiveStatusRejection::cpiButtonHeld;
  }
  return LiveStatusRejection::none;
}

std::optional<LiveCpiStatus> decodeLiveCpiStatus(const std::span<const std::byte> report) {
  if (classifyLiveStatusReport(report) != LiveStatusRejection::none) {
    return std::nullopt;
  }
  return LiveCpiStatus{
      .presetIndex = std::to_integer<u8>(report[kLiveCpiPresetOffset] & kLiveCpiPresetMask),
      .reportRateCode = std::to_integer<u8>(report[kLiveReportRateOffset]),
      .cpiOverride = (report[kLiveCpiOverrideOffset] & kLiveCpiOverrideFlag) != std::byte{},
      .buttonTableIndex = std::to_integer<u8>(report[kLiveButtonTableOffset] & kLiveButtonTableMask)};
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
  auto customTable = decodeCustomCpiTable(customWords, custom);

  // The firmware selects its factory table when the low byte of the custom marker differs.
  auto source = CpiProfileSource::factory;
  if (static_cast<u8>(marker) == static_cast<u8>(kFlashProfileMarker)) {
    source = customTable ? CpiProfileSource::custom : CpiProfileSource::unknown;
  }
  return {.factory = std::move(*factoryTable), .custom = std::move(customTable), .source = source};
}

}  // namespace ob
