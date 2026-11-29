module ob;

namespace ob {
namespace {

std::optional<usize> lightingSectionOffset(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    return std::nullopt;
  }
  // Factory records set the 0x4000 flag on these pointers.
  const usize section = littleEndianWord(record, kLightingSectionPointerWord * kFlashWordSize) & kButtonPointerMask;
  const usize firstTable =
      (littleEndianWord(record, kFirstButtonTablePointerWord * kFlashWordSize) & kButtonPointerMask) + kFirstButtonTableOffset;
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
  // WorkShop writes one effect into all 7 entries. The colors may differ from its palette, and the high
  // nibble may hold the smooth-palette speed.
  const auto value = record[*offset + 1];
  if ((std::to_integer<u8>(value) & kLightingEffectReservedBits) != 0) {
    return std::nullopt;
  }
  for (usize entry = 1; entry < kLightingPaletteSize; ++entry) {
    if (record[*offset + entry * 2 * kFlashWordSize + 1] != value) {
      return std::nullopt;
    }
  }
  return static_cast<LightingEffect>(std::to_integer<u8>(value) & kLightingEffectMask);
}

std::optional<u8> decodeSavedLightingSpeed(const std::span<const std::byte> record) {
  if (!decodeSavedLightingEffect(record)) {
    return std::nullopt;
  }
  return static_cast<u8>(std::to_integer<u8>(record[*lightingSectionOffset(record) + 1]) >> kLightingSpeedShift);
}

std::vector<std::byte> makeLightingSpeedRecord(const std::span<const std::byte> record, const u8 speed) {
  verifyCustomButtonProfile(record);
  if (speed > kMaxLightingSpeed) {
    throw DeviceError("The Breathing speed must be between 0 and {}.", kMaxLightingSpeed);
  }
  const auto effect = decodeSavedLightingEffect(record);
  if (!effect) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  const auto offset = *lightingSectionOffset(record);
  std::vector<std::byte> updated(record.begin(), record.end());
  for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
    updated[offset + entry * 2 * kFlashWordSize + 1] = static_cast<std::byte>(speed << kLightingSpeedShift | std::to_underlying(*effect));
  }
  updateProfileChecksums(updated);
  return updated;
}

std::vector<std::byte> makeLightingEffectRecord(const std::span<const std::byte> record, const LightingEffect effect) {
  verifyCustomButtonProfile(record);
  const auto offset = lightingSectionOffset(record);
  if (!offset || !decodeSavedLightingEffect(record)) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  const auto speed = *decodeSavedLightingSpeed(record);
  for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
    updated[*offset + entry * 2 * kFlashWordSize + 1] = static_cast<std::byte>(speed << kLightingSpeedShift | effectBits(effect) >> 8u);
  }
  updateProfileChecksums(updated);
  return updated;
}

std::optional<LightingPalette> decodeSavedLightingPalette(const std::span<const std::byte> record) {
  const auto offset = lightingSectionOffset(record);
  if (!offset || !decodeSavedLightingEffect(record)) {
    return std::nullopt;
  }
  LightingPalette palette{};
  for (usize entry = 0; entry < palette.size(); ++entry) {
    const auto first = *offset + entry * 2 * kFlashWordSize;
    palette[entry] = {
        .red = std::to_integer<u8>(record[first]),
        .green = std::to_integer<u8>(record[first + 3]),
        .blue = std::to_integer<u8>(record[first + 2]),
    };
  }
  return palette;
}

std::vector<std::byte> makeLightingPaletteRecord(const std::span<const std::byte> record, const LightingPalette& palette) {
  verifyCustomButtonProfile(record);
  const auto offset = lightingSectionOffset(record);
  if (!offset || !decodeSavedLightingEffect(record)) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  for (usize entry = 0; entry < palette.size(); ++entry) {
    const auto first = *offset + entry * 2 * kFlashWordSize;
    updated[first] = static_cast<std::byte>(palette[entry].red);
    updated[first + 2] = static_cast<std::byte>(palette[entry].blue);
    updated[first + 3] = static_cast<std::byte>(palette[entry].green);
  }
  updateProfileChecksums(updated);
  return updated;
}

std::optional<LightingColor> parseLightingColor(std::string_view text) {
  if (text.starts_with('#')) {
    text.remove_prefix(1);
  }
  constexpr usize kDigits = 6;
  if (text.size() != kDigits ||
      !std::ranges::all_of(text, [](const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; })) {
    return std::nullopt;
  }
  std::array<u8, 3> channels{};
  for (usize index = 0; index < channels.size(); ++index) {
    std::from_chars(text.data() + 2 * index, text.data() + 2 * index + 2, channels[index], 16);
  }
  return LightingColor{.red = channels[0], .green = channels[1], .blue = channels[2]};
}

HidReport makeLightingColorSourceReport(const bool hostColor) {
  HidReport report{kReportId, kSetLightingColorSource};
  report[kLightingColorSourceOffset] = hostColor ? kHostLightingColor : kSavedLightingColor;
  return report;
}

HidReport makeLiveLightingReport(const LightingEffect effect, const LightingColor color) {
  HidReport report{kReportId, kSetLiveLighting};
  report[kLiveLightingEffectOffset] = static_cast<std::byte>(effectBits(effect) >> 8u);
  report[kLiveLightingEffectOffset + 1] = static_cast<std::byte>(color.red);
  report[kLiveLightingEffectOffset + 2] = static_cast<std::byte>(color.green);
  report[kLiveLightingEffectOffset + 3] = static_cast<std::byte>(color.blue);
  return report;
}

std::string_view lightingEffectName(const LightingEffect effect) {
  const auto code = std::to_underlying(effect);
  if (code >= kLightingEffects.size()) {
    throw DeviceError("Unrecognized lighting effect code {}.", code);
  }
  return kLightingEffects[code].label;
}

}  // namespace ob
