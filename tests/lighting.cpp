#include <gtest/gtest.h>

import std;
import foundation;
import ob;
import ob.cli;

namespace ob {
namespace {

constexpr usize kEffectOffset = 0xbb * 2;

auto neonGlareProfile() {
  std::array<std::byte, 1280> record{};
  storeLittleEndianWord(record, 0, 0xa4a4);
  storeLittleEndianWord(record, 2, 0xa4a4);
  // Seven button table pointers and seven wheel tables lie between these directories.
  storeLittleEndianWord(record, 7 * 2, 0xf9);
  storeLittleEndianWord(record, 8 * 2, 0x10e);
  storeLittleEndianWord(record, 10 * 2, 0xbb);
  storeLittleEndianWord(record, 11 * 2, 0xa5);
  storeLittleEndianWord(record, 13 * 2, 0x26f);
  constexpr std::array<u16, 14> neonGlare{
      0x01ff,
      0x0000,
      0x0100,
      0xff00,
      0x01ff,
      0xff00,
      0x0100,
      0x00ff,
      0x0100,
      0xffff,
      0x01ff,
      0x00ff,
      0x01ff,
      0xffff,
  };
  for (usize index = 0; index < neonGlare.size(); ++index) {
    storeLittleEndianWord(record, kEffectOffset + index * 2, neonGlare[index]);
  }
  storeLittleEndianWord(record, kEffectOffset + neonGlare.size() * 2, 0xc081);
  updateProfileChecksums(record);
  return record;
}

TEST(Lighting, UsesTheCapturedBrightnessReport) {
  for (const auto level : std::array<u8, 4>{0, 1, 2, 3}) {
    HidReport expected{std::byte{0x07}, std::byte{0x11}, {}, {}, std::byte{0x80}};
    expected[8] = static_cast<std::byte>(level);
    EXPECT_EQ(makeBrightnessWriteReport(level), expected);
    EXPECT_EQ(decodeBrightness(expected[8]), level);
  }
  EXPECT_THROW(std::ignore = makeBrightnessWriteReport(4), DeviceError);
}

TEST(Lighting, WritesOnlyTheCapturedEffectBytesAndChecksums) {
  const auto original = neonGlareProfile();
  EXPECT_EQ(decodeSavedLightingEffect(original), LightingEffect::neonGlare);
  for (const auto& [effect, argument, label] : kLightingEffects) {
    auto expected = original;
    for (usize offset = kEffectOffset + 1; offset < kEffectOffset + 28; offset += 4) {
      expected[offset] = static_cast<std::byte>(effect);
    }
    updateProfileChecksums(expected);
    const auto updated = makeLightingEffectRecord(original, effect);
    EXPECT_TRUE(std::ranges::equal(updated, expected));
    EXPECT_EQ(decodeSavedLightingEffect(updated), effect);
  }
}

TEST(Lighting, RejectsAnUnknownSectionWithoutOverwritingIt) {
  auto original = neonGlareProfile();
  original[kEffectOffset + 5] = std::byte{2};
  updateProfileChecksums(original);
  EXPECT_FALSE(decodeSavedLightingEffect(original));
  EXPECT_THROW(std::ignore = makeLightingEffectRecord(original, LightingEffect::breathing), DeviceError);
  storeLittleEndianWord(original, 10 * 2, 0xffff);
  EXPECT_FALSE(decodeSavedLightingEffect(original));
}

TEST(Lighting, ReadsAndWritesTheProfileColors) {
  const auto original = neonGlareProfile();
  const auto stock = decodeSavedLightingPalette(original);
  ASSERT_TRUE(stock);
  EXPECT_EQ(stock->front(), (LightingColor{.red = 0xff, .green = 0, .blue = 0}));
  EXPECT_EQ(stock->back(), (LightingColor{.red = 0xff, .green = 0xff, .blue = 0xff}));

  LightingPalette palette{};
  for (usize entry = 0; entry < palette.size(); ++entry) {
    palette[entry] = {.red = static_cast<u8>(entry), .green = static_cast<u8>(0x10 + entry), .blue = static_cast<u8>(0x20 + entry)};
  }
  const auto updated = makeLightingPaletteRecord(original, palette);
  EXPECT_EQ(decodeSavedLightingPalette(updated), palette);
  EXPECT_EQ(decodeSavedLightingEffect(updated), LightingEffect::neonGlare);
  // Entry 1: word 0 is effect << 8 | red, word 1 is green << 8 | blue.
  EXPECT_EQ(littleEndianWord(updated, kEffectOffset + 4), 0x0101);
  EXPECT_EQ(littleEndianWord(updated, kEffectOffset + 6), 0x1121);
  auto expected = updated;
  std::ranges::copy(std::span{original}.subspan(kEffectOffset, 28), expected.begin() + static_cast<std::ptrdiff_t>(kEffectOffset));
  updateProfileChecksums(expected);
  EXPECT_TRUE(std::ranges::equal(expected, original));

  const auto breathing = makeLightingEffectRecord(updated, LightingEffect::breathing);
  EXPECT_EQ(decodeSavedLightingEffect(breathing), LightingEffect::breathing);
  EXPECT_EQ(decodeSavedLightingPalette(breathing), palette);
}

TEST(Lighting, KeepsTheWaveAndSpeedInTheEffectByte) {
  const auto original = neonGlareProfile();
  EXPECT_EQ(decodeSavedLightingSpeed(original), 0);
  EXPECT_EQ(decodeSavedLightingWave(original), LightingWave::fade);
  const auto fast = makeLightingSpeedRecord(original, 7);
  EXPECT_EQ(decodeSavedLightingSpeed(fast), 7);
  EXPECT_EQ(decodeSavedLightingEffect(fast), LightingEffect::neonGlare);
  for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
    EXPECT_EQ(fast[kEffectOffset + entry * 4 + 1], std::byte{0xe1});
  }
  EXPECT_EQ(decodeSavedLightingPalette(fast), decodeSavedLightingPalette(original));
  EXPECT_THROW(std::ignore = makeLightingSpeedRecord(original, 8), DeviceError);

  // A wave selects Breathing and keeps the speed: 7 << 5 | sawtooth (4) << 2 | 3.
  const auto sawtooth = makeLightingWaveRecord(fast, LightingWave::sawtooth);
  EXPECT_EQ(sawtooth[kEffectOffset + 1], std::byte{0xf3});
  EXPECT_EQ(decodeSavedLightingEffect(sawtooth), LightingEffect::breathing);
  EXPECT_EQ(decodeSavedLightingWave(sawtooth), LightingWave::sawtooth);
  EXPECT_EQ(decodeSavedLightingSpeed(makeLightingSpeedRecord(sawtooth, 2)), 2);
  EXPECT_EQ(decodeSavedLightingWave(makeLightingSpeedRecord(sawtooth, 2)), LightingWave::sawtooth);
  EXPECT_EQ(decodeSavedLightingWave(makeLightingEffectRecord(sawtooth, LightingEffect::breathing)), LightingWave::sawtooth);

  // Other effects drop the wave, so Constant Light never becomes the internal effect value 6.
  const auto constant = makeLightingEffectRecord(makeLightingWaveRecord(original, LightingWave::sine), LightingEffect::constant);
  EXPECT_EQ(constant[kEffectOffset + 1], std::byte{0x02});
  EXPECT_EQ(decodeSavedLightingWave(constant), LightingWave::fade);

  // Wave 6 does not exist, and channel mode (wave 5) belongs to Breathing.
  for (const auto bits : {std::byte{0x06}, std::byte{0x05}, std::byte{0x1b}, std::byte{0x16}}) {
    auto invalid = original;
    for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
      invalid[kEffectOffset + entry * 4 + 1] = bits;
    }
    updateProfileChecksums(invalid);
    EXPECT_FALSE(decodeSavedLightingEffect(invalid)) << std::to_integer<int>(bits);
    EXPECT_THROW(std::ignore = makeLightingWaveRecord(invalid, LightingWave::sine), DeviceError);
  }
}

TEST(Lighting, StoresTheChannelsInTheFirstFiveProfileColors) {
  const auto original = makeLightingSpeedRecord(neonGlareProfile(), 3);
  // Entering channel mode turns every channel off instead of reading the Neon Glare colors as settings.
  const auto red = makeLightingChannelRecord(original, 0, {.speed = 40, .curve = LightingCurve::sine, .high = 0xff});
  EXPECT_EQ(red[kEffectOffset + 1], std::byte{3 << 5 | 5 << 2 | 3});
  EXPECT_EQ(decodeSavedLightingWave(red), LightingWave::channels);
  EXPECT_EQ(decodeSavedLightingSpeed(red), 3);
  const auto channels = decodeLightingChannels(*decodeSavedLightingPalette(red));
  EXPECT_EQ(channels[0], (LightingChannel{.speed = 40, .curve = LightingCurve::sine, .phase = 0, .low = 0, .high = 0xff}));
  EXPECT_EQ(channels[1], LightingChannel{});
  EXPECT_EQ(channels[2], LightingChannel{});

  // Later changes keep the other fields and channels. Entry n holds field n as red, green, and blue.
  const auto blue = makeLightingChannelRecord(red, 2, {.curve = LightingCurve::constant, .phase = 170, .low = 0x20, .high = 0x80});
  const auto palette = *decodeSavedLightingPalette(blue);
  EXPECT_EQ(palette[0], (LightingColor{.red = 40, .green = 0, .blue = 0}));
  EXPECT_EQ(palette[1], (LightingColor{.red = 1, .green = 0, .blue = 5}));
  EXPECT_EQ(palette[2], (LightingColor{.red = 0, .green = 0, .blue = 170}));
  EXPECT_EQ(palette[3], (LightingColor{.red = 0, .green = 0, .blue = 0x20}));
  EXPECT_EQ(palette[4], (LightingColor{.red = 0xff, .green = 0, .blue = 0x80}));
  EXPECT_EQ(palette[5], decodeSavedLightingPalette(original)->at(5));
  EXPECT_EQ(decodeLightingChannels(palette)[0], channels[0]);
  EXPECT_EQ(decodeSavedLightingWave(makeLightingWaveRecord(blue, LightingWave::channels)), LightingWave::channels);
  EXPECT_EQ(decodeSavedLightingPalette(makeLightingWaveRecord(blue, LightingWave::channels)), palette);

  // The firmware shows curve values past constant as constant.
  auto custom = palette;
  custom[1].green = 9;
  EXPECT_EQ(decodeLightingChannels(custom)[1].curve, LightingCurve::constant);
  EXPECT_EQ(encodeLightingChannels(palette, decodeLightingChannels(palette)), palette);
  EXPECT_THROW(std::ignore = makeLightingChannelRecord(original, 3, {}), DeviceError);
  EXPECT_THROW(std::ignore = makeLightingChannelRecord(original, 0, {.curve = static_cast<LightingCurve>(6)}), DeviceError);
}

TEST(Lighting, WritesEachPresetInOneRecord) {
  const auto original = neonGlareProfile();
  for (const auto& preset : kLightingPresets) {
    const auto record = makeLightingAnimationRecord(original, preset.animation);
    EXPECT_EQ(decodeSavedLightingEffect(record), LightingEffect::breathing) << preset.id;
    EXPECT_EQ(decodeSavedLightingWave(record), preset.animation.wave) << preset.id;
    EXPECT_EQ(decodeSavedLightingSpeed(record), preset.animation.speed) << preset.id;
    const auto palette = *decodeSavedLightingPalette(record);
    if (preset.animation.wave == LightingWave::channels) {
      EXPECT_EQ(decodeLightingChannels(palette), preset.animation.channels) << preset.id;
      EXPECT_EQ(palette[6], preset.animation.palette[6]) << preset.id;
    } else {
      EXPECT_EQ(palette, preset.animation.palette) << preset.id;
    }
  }
  auto invalid = kLightingPresets.front().animation;
  invalid.speed = kMaxLightingSpeed + 1;
  EXPECT_THROW(std::ignore = makeLightingAnimationRecord(original, invalid), DeviceError);
}

TEST(Lighting, UsesTheTestedHostColorReports) {
  // 07 04 ... 02 and 07 18 ... 02 ff 80 00 turned the test A70's rear-center LED orange.
  HidReport source{std::byte{0x07}, std::byte{0x04}};
  source[9] = std::byte{0x02};
  EXPECT_EQ(makeLightingColorSourceReport(true), source);
  source[9] = std::byte{0x01};
  EXPECT_EQ(makeLightingColorSourceReport(false), source);
  HidReport live{std::byte{0x07}, std::byte{0x18}};
  live[8] = std::byte{0x02};
  live[9] = std::byte{0xff};
  live[10] = std::byte{0x80};
  EXPECT_EQ(makeLiveLightingReport(LightingEffect::constant, {.red = 0xff, .green = 0x80, .blue = 0x00}), live);
}

TEST(Lighting, ParsesHexColors) {
  EXPECT_EQ(parseLightingColor("ff8000"), (LightingColor{.red = 0xff, .green = 0x80, .blue = 0x00}));
  EXPECT_EQ(parseLightingColor("#00Ff10"), (LightingColor{.red = 0x00, .green = 0xff, .blue = 0x10}));
  for (const auto* text : {"", "#", "fff", "ff80001", "gg0000", "#ff 000", "+f8000"}) {
    EXPECT_FALSE(parseLightingColor(text)) << text;
  }
}

TEST(CommandLine, ValidatesLightingArguments) {
  const std::array effectArgs{"bloody", "lighting-effect-set", "lights-off"};
  const auto effect = parseCommandLine(static_cast<i32>(effectArgs.size()), effectArgs.data());
  EXPECT_EQ(std::get<LightingEffectSetCommand>(effect).effect, LightingEffect::lightsOff);
  const std::array brightnessArgs{"bloody", "brightness-set", "0"};
  const auto brightness = parseCommandLine(static_cast<i32>(brightnessArgs.size()), brightnessArgs.data());
  EXPECT_EQ(std::get<BrightnessSetCommand>(brightness).level, 0);
  const std::array colorArgs{"bloody", "lighting-color-set", "#ff0000"};
  const auto color = parseCommandLine(static_cast<i32>(colorArgs.size()), colorArgs.data());
  EXPECT_EQ(std::get<LightingColorSetCommand>(color).color, (LightingColor{.red = 0xff, .green = 0, .blue = 0}));
  const std::array resetArgs{"bloody", "lighting-color-reset"};
  EXPECT_TRUE(std::holds_alternative<LightingColorResetCommand>(parseCommandLine(static_cast<i32>(resetArgs.size()), resetArgs.data())));
  const std::array paletteArgs{"bloody", "lighting-palette-set", "ff0000", "00ff00", "0000ff", "ffff00", "00ffff", "ff00ff", "#ffffff"};
  const auto palette = parseCommandLine(static_cast<i32>(paletteArgs.size()), paletteArgs.data());
  EXPECT_EQ(std::get<LightingPaletteSetCommand>(palette).palette[6], (LightingColor{.red = 0xff, .green = 0xff, .blue = 0xff}));
  const std::array speedArgs{"bloody", "lighting-speed-set", "7"};
  EXPECT_EQ(std::get<LightingSpeedSetCommand>(parseCommandLine(static_cast<i32>(speedArgs.size()), speedArgs.data())).speed, 7);
  const std::array waveArgs{"bloody", "lighting-wave-set", "steps"};
  EXPECT_EQ(
      std::get<LightingWaveSetCommand>(parseCommandLine(static_cast<i32>(waveArgs.size()), waveArgs.data())).wave, LightingWave::steps);
  const std::array channelArgs{"bloody", "lighting-channel-set", "green", "--curve", "log", "--phase", "85", "--high", "200"};
  const auto channel = std::get<LightingChannelSetCommand>(parseCommandLine(static_cast<i32>(channelArgs.size()), channelArgs.data()));
  EXPECT_EQ(channel.channel, 1);
  EXPECT_EQ(channel.change.curve, LightingCurve::log);
  EXPECT_EQ(channel.change.phase, 85);
  EXPECT_EQ(channel.change.high, 200);
  EXPECT_FALSE(channel.change.speed);
  EXPECT_FALSE(channel.change.low);
  for (const auto& argv :
       {std::array{"bloody", "lighting-channel-set", "alpha", "--speed", "1"},
        std::array{"bloody", "lighting-channel-set", "red", "--speed", "256"},
        std::array{"bloody", "lighting-channel-set", "red", "--curve", "square"}}) {
    EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(argv.size()), argv.data())).code, 2);
  }
  const std::array unknownWave{"bloody", "lighting-wave-set", "square"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(unknownWave.size()), unknownWave.data())).code, 2);
  const std::array tooFast{"bloody", "lighting-speed-set", "8"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(tooFast.size()), tooFast.data())).code, 2);
  const std::array shortPalette{"bloody", "lighting-palette-set", "ff0000", "00ff00"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(shortPalette.size()), shortPalette.data())).code, 2);
  const std::array patchArgs{"bloody", "switch-mode", "click", "--patch", "profile-palette"};
  const auto patch = parseCommandLine(static_cast<i32>(patchArgs.size()), patchArgs.data());
  EXPECT_EQ(std::get<SwitchModeCommand>(patch).patch, &kFirmwarePatches.front());
  const std::array smoothArgs{"bloody", "recover", "--mode", "click", "--patch", "smooth-palette"};
  const auto smooth = parseCommandLine(static_cast<i32>(smoothArgs.size()), smoothArgs.data());
  EXPECT_EQ(std::get<RecoverCommand>(smooth).patch->argument, "smooth-palette");
  const std::array unknownPatch{"bloody", "recover", "--patch", "rainbow"};
  EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(unknownPatch.size()), unknownPatch.data())).code, 2);
  for (const auto& argv :
       {std::array{"bloody", "lighting-effect-set", "rainbow"},
        std::array{"bloody", "brightness-set", "4"},
        std::array{"bloody", "lighting-color-set", "red"}}) {
    EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(argv.size()), argv.data())).code, 2);
  }
}

TEST(WheelColor, StoresTheSlotsInFreeCpiRecordWordsWithChecksums) {
  CpiRecord record{};
  storeLittleEndianWord(record, 0, kFlashProfileMarker);
  storeLittleEndianWord(record, kFlashWordSize, kCustomCpiHeader);
  storeLittleEndianWord(record, 4 * kFlashWordSize, 4);
  updateProfileChecksums(record);
  EXPECT_FALSE(decodeWheelColors(record));

  const WheelColors colors{{{.red = 0xff, .green = 0x40}, {.red = 0x00, .green = 0x20}, {.red = 0x01, .green = 0xff}}};
  const auto saved = makeWheelColorRecord(record, colors);
  EXPECT_EQ(decodeWheelColors(saved), colors);
  EXPECT_EQ(littleEndianWord(saved, kCpiWheelMarkerWord * kFlashWordSize), kWheelColorMarker);
  EXPECT_EQ(littleEndianWord(saved, (kCpiWheelMarkerWord + 1) * kFlashWordSize), 0x40ff);
  const auto [sum, weighted] = profileChecksums(saved);
  EXPECT_EQ(sum, littleEndianWord(saved, kProfileChecksumWord * kFlashWordSize));
  EXPECT_EQ(weighted, littleEndianWord(saved, kProfileWeightedChecksumWord * kFlashWordSize));
  for (usize word = 0; word < kCpiRecordWords; ++word) {
    if (word != kProfileChecksumWord && word != kProfileWeightedChecksumWord &&
        (word < kCpiWheelMarkerWord || word > kCpiWheelMarkerWord + kWheelColorSlots)) {
      EXPECT_EQ(littleEndianWord(saved, word * kFlashWordSize), littleEndianWord(record, word * kFlashWordSize)) << word;
    }
  }
  EXPECT_EQ(makeWheelColorRecord(saved, std::nullopt), record);

  // An edit rebuilt from the factory record gets the saved colors back; an explicit change keeps its own.
  EXPECT_EQ(decodeWheelColors(keepWheelColors(saved, record)), colors);
  const auto changed = makeWheelColorRecord(record, kStockWheelColors);
  EXPECT_EQ(keepWheelColors(saved, changed), changed);
  EXPECT_EQ(keepWheelColors(record, record), record);
}

TEST(WheelColor, ParsesRedAndGreenOnly) {
  EXPECT_EQ(parseWheelColor("ff8000"), (WheelColor{.red = 0xff, .green = 0x80}));
  EXPECT_EQ(parseWheelColor("#00Ff00"), (WheelColor{.red = 0x00, .green = 0xff}));
  for (const auto* text : {"ff8001", "ff80", "red", "#ff800000"}) {
    EXPECT_FALSE(parseWheelColor(text)) << text;
  }
}

TEST(CommandLine, ValidatesWheelColorArguments) {
  const std::array setArgs{"bloody", "wheel-color-set", "2", "#20ff00"};
  const auto set = std::get<WheelColorSetCommand>(parseCommandLine(static_cast<i32>(setArgs.size()), setArgs.data()));
  EXPECT_EQ(set.slot, 1u);
  EXPECT_EQ(set.color, (WheelColor{.red = 0x20, .green = 0xff}));
  const std::array showArgs{"bloody", "wheel-color"};
  EXPECT_TRUE(std::holds_alternative<WheelColorCommand>(parseCommandLine(static_cast<i32>(showArgs.size()), showArgs.data())));
  const std::array resetArgs{"bloody", "wheel-color-reset"};
  EXPECT_TRUE(std::holds_alternative<WheelColorResetCommand>(parseCommandLine(static_cast<i32>(resetArgs.size()), resetArgs.data())));
  const std::array patchArgs{"bloody", "switch-mode", "key", "--patch", "wheel-color"};
  EXPECT_EQ(
      std::get<SwitchModeCommand>(parseCommandLine(static_cast<i32>(patchArgs.size()), patchArgs.data())).patch->argument,
      kWheelColorPatch);
  for (const auto& argv :
       {std::array{"bloody", "wheel-color-set", "0", "ff0000"},
        std::array{"bloody", "wheel-color-set", "4", "ff0000"},
        std::array{"bloody", "wheel-color-set", "1", "ff0001"}}) {
    EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(argv.size()), argv.data())).code, 2);
  }
}

}  // namespace
}  // namespace ob
