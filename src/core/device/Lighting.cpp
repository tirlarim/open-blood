module ob;

namespace ob {
namespace {

struct LightingSection {
  // The byte offset of the first entry, and the number of entries.
  usize offset;
  usize entries;
};

std::optional<LightingSection> lightingSection(const std::span<const std::byte> record) {
  if (record.size() < kButtonProfileHeaderSize) {
    return std::nullopt;
  }
  const auto pointer = littleEndianWord(record, kLightingSectionPointerWord * kFlashWordSize);
  const usize section = pointer & kButtonPointerMask;
  const usize references = littleEndianWord(record, kFirstButtonTablePointerWord * kFlashWordSize) & kButtonPointerMask;
  // Every factory record has seven entries. WorkShop writes one for each profile that it stores.
  const auto entries = (pointer & kFactoryPointerFlag) != 0 ? std::optional{kLightingPaletteSize} : storedButtonProfiles(record);
  if (!entries || section < kButtonProfileHeaderSize / kFlashWordSize || section != references + kReferenceSectionWords ||
      section + *entries * kLightingEntryWords >= record.size() / kFlashWordSize) {
    return std::nullopt;
  }
  return LightingSection{.offset = section * kFlashWordSize, .entries = *entries};
}

usize effectByteOffset(const LightingSection& section, const usize entry) {
  return section.offset + entry * kLightingEntryWords * kFlashWordSize + 1;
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
  const auto section = lightingSection(record);
  if (!section) {
    return std::nullopt;
  }
  // WorkShop writes one effect into all entries. The colors may differ from its palette, and the upper bits
  // may hold the smooth-palette wave and speed.
  const auto value = record[effectByteOffset(*section, 0)];
  for (usize entry = 1; entry < section->entries; ++entry) {
    if (record[effectByteOffset(*section, entry)] != value) {
      return std::nullopt;
    }
  }
  const auto bits = std::to_integer<u8>(value);
  const auto effect = static_cast<LightingEffect>(bits & kLightingEffectMask);
  const auto wave = static_cast<usize>(bits >> kLightingWaveShift & kLightingWaveMask);
  // A wave belongs to Breathing. Lights Off and Constant Light with wave 1 would read as the firmware's
  // internal effect values 4 and 6.
  if (wave >= kLightingWaves.size() || (wave != 0 && effect != LightingEffect::breathing)) {
    return std::nullopt;
  }
  return effect;
}

std::optional<u8> decodeSavedLightingSpeed(const std::span<const std::byte> record) {
  if (!decodeSavedLightingEffect(record)) {
    return std::nullopt;
  }
  return static_cast<u8>(std::to_integer<u8>(record[effectByteOffset(*lightingSection(record), 0)]) >> kLightingSpeedShift);
}

std::optional<LightingWave> decodeSavedLightingWave(const std::span<const std::byte> record) {
  if (!decodeSavedLightingEffect(record)) {
    return std::nullopt;
  }
  return static_cast<LightingWave>(
      std::to_integer<u8>(record[effectByteOffset(*lightingSection(record), 0)]) >> kLightingWaveShift & kLightingWaveMask);
}

namespace {

std::vector<std::byte>
makeEffectByteRecord(const std::span<const std::byte> record, const LightingEffect effect, const LightingWave wave, const u8 speed) {
  const auto section = lightingSection(record);
  const auto bits =
      static_cast<u8>(speed << kLightingSpeedShift | std::to_underlying(wave) << kLightingWaveShift | effectBits(effect) >> 8u);
  std::vector<std::byte> updated(record.begin(), record.end());
  for (usize entry = 0; entry < section->entries; ++entry) {
    updated[effectByteOffset(*section, entry)] = static_cast<std::byte>(bits);
  }
  updateProfileChecksums(updated);
  return updated;
}

LightingEffect recognizedEffect(const std::span<const std::byte> record) {
  verifyCustomButtonProfile(record);
  const auto effect = decodeSavedLightingEffect(record);
  if (!effect) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  return *effect;
}

LightingPalette recognizedPalette(const std::span<const std::byte> record) {
  const auto palette = decodeSavedLightingPalette(record);
  if (!palette) {
    throw DeviceError("The current button profile does not hold the {} colors of a lighting palette.", kLightingPaletteSize);
  }
  return *palette;
}

}  // namespace

std::vector<std::byte> makeLightingSpeedRecord(const std::span<const std::byte> record, const u8 speed) {
  const auto effect = recognizedEffect(record);
  static_cast<void>(recognizedPalette(record));
  if (speed > kMaxLightingSpeed) {
    throw DeviceError("The Breathing speed must be between 0 and {}.", kMaxLightingSpeed);
  }
  return makeEffectByteRecord(record, effect, *decodeSavedLightingWave(record), speed);
}

std::vector<std::byte> makeLightingWaveRecord(const std::span<const std::byte> record, const LightingWave wave) {
  static_cast<void>(recognizedEffect(record));
  // The patch that adds the waves fades through all colors of the palette.
  static_cast<void>(recognizedPalette(record));
  if (std::to_underlying(wave) >= kLightingWaves.size()) {
    throw DeviceError("Unrecognized lighting wave code {}.", std::to_underlying(wave));
  }
  const auto updated = makeEffectByteRecord(record, LightingEffect::breathing, wave, *decodeSavedLightingSpeed(record));
  if (wave != LightingWave::channels || decodeSavedLightingWave(record) == LightingWave::channels) {
    return updated;
  }
  // The palette colors would read as channel settings, so channel mode starts with every channel off.
  return makeLightingPaletteRecord(updated, encodeLightingChannels(recognizedPalette(updated), {}));
}

std::vector<std::byte> makeLightingAnimationRecord(const std::span<const std::byte> record, const LightingAnimation& animation) {
  static_cast<void>(recognizedEffect(record));
  if (std::to_underlying(animation.wave) >= kLightingWaves.size()) {
    throw DeviceError("Unrecognized lighting wave code {}.", std::to_underlying(animation.wave));
  }
  if (animation.speed > kMaxLightingSpeed) {
    throw DeviceError("The Breathing speed must be between 0 and {}.", kMaxLightingSpeed);
  }
  if (std::ranges::any_of(
          animation.channels, [](const auto& channel) { return std::to_underlying(channel.curve) >= kLightingCurves.size(); })) {
    throw DeviceError("Unrecognized lighting curve.");
  }
  const auto palette =
      animation.wave == LightingWave::channels ? encodeLightingChannels(animation.palette, animation.channels) : animation.palette;
  return makeLightingPaletteRecord(makeEffectByteRecord(record, LightingEffect::breathing, animation.wave, animation.speed), palette);
}

std::vector<std::byte>
makeLightingChannelRecord(const std::span<const std::byte> record, const usize channel, const LightingChannelChange& change) {
  if (channel >= kLightingChannelNames.size()) {
    throw DeviceError("Unrecognized lighting channel {}.", channel);
  }
  if (change.curve && std::to_underlying(*change.curve) >= kLightingCurves.size()) {
    throw DeviceError("Unrecognized lighting curve code {}.", std::to_underlying(*change.curve));
  }
  const auto base = makeLightingWaveRecord(record, LightingWave::channels);
  const auto palette = recognizedPalette(base);
  auto channels = decodeLightingChannels(palette);
  auto& target = channels[channel];
  target.speed = change.speed.value_or(target.speed);
  target.curve = change.curve.value_or(target.curve);
  target.phase = change.phase.value_or(target.phase);
  target.low = change.low.value_or(target.low);
  target.high = change.high.value_or(target.high);
  return makeLightingPaletteRecord(base, encodeLightingChannels(palette, channels));
}

namespace {

// Entry n holds field n of the three channels as its red, green, and blue bytes.
enum ChannelField : u8 { speedField, curveField, phaseField, lowField, highField };

u8 channelByte(const LightingColor& color, const usize channel) {
  return std::array{color.red, color.green, color.blue}[channel];
}

void setChannelByte(LightingColor& color, const usize channel, const u8 value) {
  (channel == 0 ? color.red : channel == 1 ? color.green : color.blue) = value;
}

}  // namespace

LightingChannels decodeLightingChannels(const LightingPalette& palette) {
  LightingChannels channels{};
  for (usize channel = 0; channel < channels.size(); ++channel) {
    channels[channel] = {
        .speed = channelByte(palette[speedField], channel),
        .curve = static_cast<LightingCurve>(
            std::min<u8>(channelByte(palette[curveField], channel), std::to_underlying(LightingCurve::constant))),
        .phase = channelByte(palette[phaseField], channel),
        .low = channelByte(palette[lowField], channel),
        .high = channelByte(palette[highField], channel),
    };
  }
  return channels;
}

LightingPalette encodeLightingChannels(const LightingPalette& palette, const LightingChannels& channels) {
  auto updated = palette;
  for (usize channel = 0; channel < channels.size(); ++channel) {
    const auto& settings = channels[channel];
    setChannelByte(updated[speedField], channel, settings.speed);
    setChannelByte(updated[curveField], channel, std::to_underlying(settings.curve));
    setChannelByte(updated[phaseField], channel, settings.phase);
    setChannelByte(updated[lowField], channel, settings.low);
    setChannelByte(updated[highField], channel, settings.high);
  }
  return updated;
}

std::string_view lightingCurveName(const LightingCurve curve) {
  const auto code = std::to_underlying(curve);
  if (code >= kLightingCurves.size()) {
    throw DeviceError("Unrecognized lighting curve code {}.", code);
  }
  return kLightingCurves[code].argument;
}

std::vector<std::byte> makeLightingEffectRecord(const std::span<const std::byte> record, const LightingEffect effect) {
  static_cast<void>(recognizedEffect(record));
  // Only Breathing keeps its wave; other effects with a wave would collide with internal effect values.
  const auto wave = effect == LightingEffect::breathing ? *decodeSavedLightingWave(record) : LightingWave::fade;
  return makeEffectByteRecord(record, effect, wave, *decodeSavedLightingSpeed(record));
}

std::string_view lightingWaveName(const LightingWave wave) {
  const auto code = std::to_underlying(wave);
  if (code >= kLightingWaves.size()) {
    throw DeviceError("Unrecognized lighting wave code {}.", code);
  }
  return kLightingWaves[code].argument;
}

std::optional<LightingPalette> decodeSavedLightingPalette(const std::span<const std::byte> record) {
  const auto section = lightingSection(record);
  // OpenBlood edits the seven colors that its animations use, so a record with fewer has no palette.
  if (!section || section->entries != kLightingPaletteSize || !decodeSavedLightingEffect(record)) {
    return std::nullopt;
  }
  LightingPalette palette{};
  for (usize entry = 0; entry < palette.size(); ++entry) {
    const auto first = section->offset + entry * kLightingEntryWords * kFlashWordSize;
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
  const auto section = lightingSection(record);
  if (!section || section->entries != kLightingPaletteSize || !decodeSavedLightingEffect(record)) {
    throw DeviceError("The current button profile does not use a recognized lighting preset layout.");
  }
  std::vector<std::byte> updated(record.begin(), record.end());
  for (usize entry = 0; entry < palette.size(); ++entry) {
    const auto first = section->offset + entry * kLightingEntryWords * kFlashWordSize;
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
