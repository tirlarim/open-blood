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

// WorkShop 8 picks one of these encoders by sensor number (sub_45D740). Each returns the X word,
// the Y word, and the code of a preset.
enum class CpiEncoder {
  // BC3332-A and BC3332-S: linked axes as one code, other pairs as scales of a table resolution.
  bc3332a,
  bc3332s,
  // PMW3325, PMW3389, A9800, and PMW3360: one code per axis and no shared code.
  pmw3325,
  perAxis50,
  perAxis100,
  // A3050 and PMW3305: a native resolution step and per-axis scales in units of 1/16.
  a3050,
  pmw3305,
  // PMW3104: linked axes as one code, and above 3200 CPI scales of 3200.
  pmw3104,
};

std::optional<CpiEncoder> cpiEncoder(const u16 workshopId) {
  switch (workshopId) {
    case 3327:
      return CpiEncoder::bc3332a;
    case 3326:
      return CpiEncoder::bc3332s;
    case 3325:
      return CpiEncoder::pmw3325;
    case 3389:
    case 9800:
      return CpiEncoder::perAxis50;
    case 3360:
      return CpiEncoder::perAxis100;
    case 3050:
      return CpiEncoder::a3050;
    case 3305:
      return CpiEncoder::pmw3305;
    case 3104:
      return CpiEncoder::pmw3104;
    default:
      return std::nullopt;
  }
}

CpiEncoder requireCpiEncoder(const CpiSensor& sensor) {
  const auto encoder = cpiEncoder(sensor.workshopId);
  if (!encoder) {
    throw DeviceError("OpenBlood has no CPI encoder for WorkShop sensor {}.", sensor.workshopId);
  }
  return *encoder;
}

using CpiTriple = std::array<u16, kCpiPresetWords>;

// The code table of the table encoders, indexed by CPI / 100 - 1, and the linked code divisor.
std::pair<std::span<const u16>, u32> cpiCodeTable(const CpiEncoder encoder) {
  if (encoder == CpiEncoder::bc3332s) {
    return {kBc3332sCpiCodes, 43};
  }
  return {kScaledCpiCodes, kLinkedCpiRegisterStep};
}

u16 roundedScale(const u32 value, const u32 base) {
  return static_cast<u16>((value * u32{kCpiUnitScale} + base / 2) / base);
}

// WorkShop's sub_45CCD4: a value in units of 1/16 of a native step.
u16 sixteenths(const u32 value, const u32 step) {
  return static_cast<u16>((value + (step >> 5u)) / (step >> 4u));
}

CpiTriple encodeTableCpi(const CpiEncoder encoder, const CpiAxes cpi) {
  const auto [codes, divisor] = cpiCodeTable(encoder);
  const auto nativeMax = static_cast<u32>(codes.size() * kCpiStep);
  if (cpi.x == cpi.y && cpi.x <= nativeMax) {
    return {kCpiUnitScale, kCpiUnitScale, static_cast<u16>((cpi.x + 22u) / divisor - 1)};
  }
  const auto base = std::min<u32>(std::max(cpi.x, cpi.y), nativeMax);
  return {roundedScale(cpi.x, base), roundedScale(cpi.y, base), codes[base / kCpiStep - 1]};
}

CpiTriple encodeStepCpi(const CpiEncoder encoder, CpiAxes cpi, const u16 maxCpi) {
  const auto& steps = encoder == CpiEncoder::a3050 ? kA3050CpiSteps : kPmw3305CpiSteps;
  // The A3050 encoder caps its range at 3900 CPI. Its codes count steps from 1, the PMW3305's from 0.
  const u16 first = encoder == CpiEncoder::a3050 ? 1 : 0;
  if (encoder == CpiEncoder::a3050 && maxCpi >= 4000) {
    cpi = {.x = std::min<u16>(cpi.x, 3900), .y = std::min<u16>(cpi.y, 3900)};
  }
  const auto near = [&](const u16 step) {
    return encoder == CpiEncoder::a3050 ? std::abs(cpi.x - step) <= 50 && std::abs(cpi.y - step) <= 50 : cpi.x == step && cpi.y == step;
  };
  for (usize index = 0; index < steps.size(); ++index) {
    if (near(steps[index])) {
      return {16, 16, static_cast<u16>(0x80 + first + index)};
    }
  }
  for (usize index = 0; index < steps.size(); ++index) {
    if (steps[index] >= cpi.x && steps[index] >= cpi.y) {
      return {sixteenths(cpi.x, steps[index]), sixteenths(cpi.y, steps[index]), static_cast<u16>(0x80 + first + index)};
    }
  }
  return {sixteenths(cpi.x, steps.back()), sixteenths(cpi.y, steps.back()), static_cast<u16>(0x80 + first + steps.size() - 1)};
}

u16 encodeAxisCpi(const CpiEncoder encoder, const u16 value) {
  switch (encoder) {
    case CpiEncoder::pmw3325:
      return static_cast<u16>((std::max<u16>(value, 50) + 22u) / 43u - 1);
    case CpiEncoder::perAxis50:
      return static_cast<u16>((std::max<u16>(value, 50) + 25u) / 50u);
    default:
      return static_cast<u16>((std::max<u16>(value, 100) + 50u) / 100u);
  }
}

CpiTriple encodeSensorCpi(const CpiSensor& sensor, const CpiAxes cpi) {
  const auto encoder = requireCpiEncoder(sensor);
  switch (encoder) {
    case CpiEncoder::bc3332a:
    case CpiEncoder::bc3332s:
      return encodeTableCpi(encoder, cpi);
    case CpiEncoder::pmw3325:
    case CpiEncoder::perAxis50:
    case CpiEncoder::perAxis100:
      return {encodeAxisCpi(encoder, cpi.x), encodeAxisCpi(encoder, cpi.y), 0};
    case CpiEncoder::a3050:
    case CpiEncoder::pmw3305:
      return encodeStepCpi(encoder, cpi, sensor.maxCpi);
    case CpiEncoder::pmw3104:
      if (std::max(cpi.x, cpi.y) > 3200) {
        return {roundedScale(cpi.x, 3200), roundedScale(cpi.y, 3200), 106};
      }
      if (cpi.x != cpi.y) {
        throw DeviceError("This sensor takes one CPI for both axes up to 3200.");
      }
      return {kCpiUnitScale, kCpiUnitScale, static_cast<u16>((cpi.x + 16) * 10u / 304u)};
  }
  std::unreachable();
}

// Finds the CPI, in steps of 50 and preferring steps of 100, whose encoding gives a code.
std::optional<u16> searchCpi(const u16 maxCpi, const auto& encode, const u16 code) {
  std::optional<u16> match;
  for (u16 cpi = 50; cpi <= maxCpi; cpi += 50) {
    if (encode(cpi) == code && (!match || cpi % kCpiStep == 0)) {
      match = cpi;
      if (cpi % kCpiStep == 0) {
        break;
      }
    }
  }
  return match;
}

u16 roundToFifty(const u32 cpi) {
  return static_cast<u16>(std::max<u32>((cpi + 25) / 50 * 50, 50));
}

std::optional<CpiAxes> decodePresetCpi(const CpiPreset& preset, const bool custom, const CpiSensor& sensor) {
  const auto encoder = cpiEncoder(sensor.workshopId);
  if (!encoder) {
    return std::nullopt;
  }
  const auto limit = std::max<u16>(sensor.maxCpi, kMaxSupportedCpi);
  switch (*encoder) {
    case CpiEncoder::bc3332a:
    case CpiEncoder::bc3332s: {
      const auto [codes, divisor] = cpiCodeTable(*encoder);
      if (custom && preset.xWord == kCpiUnitScale && preset.yWord == kCpiUnitScale) {
        const auto linked = [&](const u16 cpi) { return encodeTableCpi(*encoder, {.x = cpi, .y = cpi})[2]; };
        if (const auto cpi = searchCpi(static_cast<u16>(codes.size() * kCpiStep), linked, preset.code); cpi && *cpi % kCpiStep == 0) {
          return CpiAxes{.x = *cpi, .y = *cpi};
        }
      }
      const auto code = std::ranges::find(codes, preset.code);
      const auto maxScale = std::max(preset.xWord, preset.yWord);
      if (code == codes.end() || maxScale < kCpiUnitScale || (maxScale > kCpiUnitScale && preset.code != codes.back())) {
        return std::nullopt;
      }
      const auto base = static_cast<u32>(code - codes.begin() + 1) * kCpiStep;
      const auto axis = [&](const u16 scale) {
        constexpr u32 scaledStep = kCpiUnitScale * kCpiStep;
        return (base * scale + scaledStep / 2) / scaledStep * kCpiStep;
      };
      const auto x = axis(preset.xWord);
      const auto y = axis(preset.yWord);
      if (x < kCpiStep || y < kCpiStep || x > limit || y > limit) {
        return std::nullopt;
      }
      return CpiAxes{.x = static_cast<u16>(x), .y = static_cast<u16>(y)};
    }
    case CpiEncoder::pmw3325:
    case CpiEncoder::perAxis50:
    case CpiEncoder::perAxis100: {
      if (preset.code != 0) {
        return std::nullopt;
      }
      const auto axis = [&](const u16 cpi) { return encodeAxisCpi(*encoder, cpi); };
      const auto x = searchCpi(limit, axis, preset.xWord);
      const auto y = searchCpi(limit, axis, preset.yWord);
      return x && y ? std::optional{CpiAxes{.x = *x, .y = *y}} : std::nullopt;
    }
    case CpiEncoder::a3050:
    case CpiEncoder::pmw3305: {
      // Factory records store the step index without bit 7, which WorkShop sets.
      const auto& steps = *encoder == CpiEncoder::a3050 ? kA3050CpiSteps : kPmw3305CpiSteps;
      const usize first = *encoder == CpiEncoder::a3050 ? 1 : 0;
      const usize index = preset.code & 0x7fu;
      if (index < first || index - first >= steps.size() || preset.xWord == 0 || preset.yWord == 0) {
        return std::nullopt;
      }
      const u32 step = steps[index - first];
      return CpiAxes{.x = roundToFifty(step * preset.xWord / 16), .y = roundToFifty(step * preset.yWord / 16)};
    }
    case CpiEncoder::pmw3104: {
      if (preset.code == 106 && (preset.xWord != kCpiUnitScale || preset.yWord != kCpiUnitScale)) {
        return CpiAxes{.x = roundToFifty(3200u * preset.xWord / kCpiUnitScale), .y = roundToFifty(3200u * preset.yWord / kCpiUnitScale)};
      }
      if (preset.xWord != kCpiUnitScale || preset.yWord != kCpiUnitScale) {
        return std::nullopt;
      }
      // WorkShop truncates (CPI + 16) / 30.4, so a code covers about 30 CPI. Take the middle.
      const auto cpi = roundToFifty(static_cast<u32>((preset.code * 304u + 152u) / 10u - 16u));
      return CpiAxes{.x = cpi, .y = cpi};
    }
  }
  std::unreachable();
}

// Several CPI values share one encoding. Near the decoded estimate, prefer the one in steps of 100
// that encodes to the same words, so an edit reads back as entered. Factory step codes lack bit 7.
CpiAxes refineCpi(const CpiSensor& sensor, const CpiPreset& preset, const CpiAxes estimate) {
  std::optional<std::tuple<int, int, CpiAxes>> best;
  for (int dx = -150; dx <= 150; dx += 50) {
    for (int dy = -150; dy <= 150; dy += 50) {
      const int x = estimate.x + dx;
      const int y = estimate.y + dy;
      if (x < 50 || y < 50 || x > kMaxSupportedCpi || y > kMaxSupportedCpi) {
        continue;
      }
      const CpiAxes candidate{.x = static_cast<u16>(x), .y = static_cast<u16>(y)};
      if (sensor.workshopId == 3104 && x != y && std::max(x, y) <= 3200) {
        continue;
      }
      const auto encoded = encodeSensorCpi(sensor, candidate);
      if (encoded[0] != preset.xWord || encoded[1] != preset.yWord || (encoded[2] & 0x7fu) != (preset.code & 0x7fu)) {
        continue;
      }
      const std::tuple score{-(x % kCpiStep == 0) - (y % kCpiStep == 0), std::abs(dx) + std::abs(dy), candidate};
      if (!best || std::tie(std::get<0>(score), std::get<1>(score)) < std::tie(std::get<0>(*best), std::get<1>(*best))) {
        best = score;
      }
    }
  }
  return best ? std::get<2>(*best) : estimate;
}

void annotateCpi(CpiTable& table, const bool custom, const CpiSensor& sensor) {
  const auto encoder = cpiEncoder(sensor.workshopId);
  const bool refine = encoder == CpiEncoder::a3050 || encoder == CpiEncoder::pmw3305 || encoder == CpiEncoder::pmw3104;
  for (auto& preset : table.presets) {
    preset.cpi = decodePresetCpi(preset, custom, sensor);
    if (refine && preset.cpi) {
      preset.cpi = refineCpi(sensor, preset, *preset.cpi);
    }
  }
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
    table.presets.push_back({.xWord = words[offset], .yWord = words[offset + 1], .code = words[offset + 2], .cpi = std::nullopt});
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

CpiTriple encodeCpiAxes(const CpiAxes cpi, const CpiSensor& sensor) {
  const auto valid = [&](const u16 value) { return value >= kCpiStep && value <= sensor.maxCpi && value % kCpiStep == 0; };
  if (!valid(cpi.x) || !valid(cpi.y)) {
    throw DeviceError("CPI must be a multiple of {} from {} to {}.", kCpiStep, kCpiStep, sensor.maxCpi);
  }
  return encodeSensorCpi(sensor, cpi);
}

// WorkShop fills words 36-52 of each custom CPI record it writes: 7, then the encoding of 50 to
// 800 CPI in steps of 50, as the low byte of the X word and the code in the high byte.
std::array<u16, kCpiWorkShopTable.size()> workShopCpiTable(const CpiSensor& sensor) {
  std::array<u16, kCpiWorkShopTable.size()> table{kCpiWorkShopTable.front()};
  for (usize index = 1; index < table.size(); ++index) {
    const auto cpi = static_cast<u16>(50 * index);
    const auto encoded = encodeSensorCpi(sensor, {.x = cpi, .y = cpi});
    table[index] = static_cast<u16>((encoded[0] & 0xffu) | static_cast<u32>(encoded[2]) << 8u);
  }
  return table;
}

}  // namespace

bool supportsCpiSensor(const u16 workshopId) {
  return cpiEncoder(workshopId).has_value();
}

CpiRecord makeCustomCpiRecordFromFactory(const std::span<const std::byte, kCpiRecordSize> factory, const CpiSensor& sensor) {
  const auto factoryWords = unpackCpiWords(factory);
  auto table = decodeCpiTable(factoryWords, false);
  if (table) {
    annotateCpi(*table, false, sensor);
  }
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
    // A factory value can fall between the steps that an edit accepts.
    std::ranges::copy(encodeSensorCpi(sensor, *cpi), words.begin() + static_cast<isize>(kFirstCpiPresetWord + index * kCpiPresetWords));
  }
  words[kCpiReportRateWord] = factoryWords[kCpiReportRateWord];
  // The high byte is 0xff in the factory record and 0 in WorkShop's records.
  words[kCpiSensorCalibrationWord] = factoryWords[kCpiSensorCalibrationWord] & 0x00ffu;
  std::ranges::copy(workShopCpiTable(sensor), words.begin() + kCpiWorkShopTableWord);
  return packCustomCpiRecord(words);
}

CpiRecord editableCustomCpiRecord(const CpiRecord& factory, const CpiRecord& custom, const CpiSensor& sensor) {
  const auto words = unpackCpiWords(custom);
  if (words[0] == kFlashProfileMarker && decodeCustomCpiTable(words, custom)) {
    return custom;
  }
  // The mouse uses its factory record, so edits start from the values it shows.
  return makeCustomCpiRecordFromFactory(factory, sensor);
}

CpiRecord customCpiRecordKeepingSource(const CpiRecord& factory, const CpiRecord& custom, const CpiSensor& sensor) {
  if (decodeCustomCpiTable(unpackCpiWords(custom), custom)) {
    return custom;
  }
  return makeCustomCpiStateRecord(makeCustomCpiRecordFromFactory(factory, sensor), false);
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

CpiRecord makeEditedCpiRecord(const CpiRecord& record, const usize presetIndex, const CpiAxes cpi, const CpiSensor& sensor) {
  auto words = unpackCpiWords(record);
  auto table = requireEnabledCustomCpiTable(words, record);
  annotateCpi(table, true, sensor);
  if (presetIndex >= table.presets.size()) {
    throw DeviceError("CPI preset {} is unavailable. Choose a preset from 1 to {}.", presetIndex + 1, table.presets.size());
  }
  const auto& current = table.presets[presetIndex];
  if (current.cpi == cpi) {
    return record;
  }
  const auto encoded = encodeCpiAxes(cpi, sensor);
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

CpiRecord makeCustomCpiSourceRecord(const CpiRecord& factory, const CpiRecord& custom, const bool enabled, const CpiSensor& sensor) {
  // Enabling keeps a saved custom record, even a disabled one. Without one it creates it from the
  // factory record.
  if (enabled && !decodeCustomCpiTable(unpackCpiWords(custom), custom)) {
    return makeCustomCpiRecordFromFactory(factory, sensor);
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
  if (preset.code > maxReportValue || table->reportRateCode > maxReportValue) {
    throw DeviceError("CPI preset {} contains values outside the supported HID report format.", presetIndex + 1);
  }

  // Bytes 14 and 15 carry the high bytes of the X and Y words, which the PMW3389 needs above 12750 CPI.
  HidReport report{kReportId, kSetLiveCpiPreset};
  const std::array payload{
      static_cast<std::byte>(enabledCount - 1),
      static_cast<std::byte>(presetIndex),
      static_cast<std::byte>(preset.xWord & 0xffu),
      static_cast<std::byte>(preset.yWord & 0xffu),
      static_cast<std::byte>(preset.code),
      static_cast<std::byte>(table->reportRateCode),
      static_cast<std::byte>(preset.xWord >> 8u),
      static_cast<std::byte>(preset.yWord >> 8u)};
  std::ranges::copy(payload, report.begin() + kCpiSelectionOffset);
  return report;
}

LiveStatusRejection classifyLiveStatusReport(const std::span<const std::byte> report) {
  if (report.size() < kLiveStatusReportMinimumSize || report[0] != kReportId || report[1] != kLiveStatusReport) {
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
    const std::span<const std::byte, kCpiRecordSize> custom,
    const CpiSensor& sensor) {
  const auto factoryWords = unpackCpiWords(factory);
  auto factoryTable = decodeCpiTable(factoryWords, false);
  if (factoryWords[0] != kFlashProfileMarker || factoryWords[1] != kFlashProfileMarker || !factoryTable) {
    throw DeviceError("Unrecognized factory CPI table.");
  }
  annotateCpi(*factoryTable, false, sensor);

  const auto customWords = unpackCpiWords(custom);
  const auto marker = customWords[0];
  auto customTable = decodeCustomCpiTable(customWords, custom);
  if (customTable) {
    annotateCpi(*customTable, true, sensor);
  }

  // The firmware selects its factory table when the low byte of the custom marker differs.
  auto source = CpiProfileSource::factory;
  if (static_cast<u8>(marker) == static_cast<u8>(kFlashProfileMarker)) {
    source = customTable ? CpiProfileSource::custom : CpiProfileSource::unknown;
  }
  auto maxCpi = sensor.maxCpi;
  for (const auto& preset : factoryTable->presets) {
    if (preset.cpi) {
      maxCpi = std::max({maxCpi, static_cast<u16>(preset.cpi->x / kCpiStep * kCpiStep), static_cast<u16>(preset.cpi->y / kCpiStep * kCpiStep)});
    }
  }
  return {.factory = std::move(*factoryTable), .custom = std::move(customTable), .source = source, .maxCpi = maxCpi};
}

}  // namespace ob
