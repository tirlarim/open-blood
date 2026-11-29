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
