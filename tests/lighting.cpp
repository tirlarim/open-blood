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

TEST(Lighting, KeepsTheBreathingSpeedInTheHighNibble) {
  const auto original = neonGlareProfile();
  EXPECT_EQ(decodeSavedLightingSpeed(original), 0);
  const auto fast = makeLightingSpeedRecord(original, 15);
  EXPECT_EQ(decodeSavedLightingSpeed(fast), 15);
  EXPECT_EQ(decodeSavedLightingEffect(fast), LightingEffect::neonGlare);
  for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
    EXPECT_EQ(fast[kEffectOffset + entry * 4 + 1], std::byte{0xf1});
  }
  EXPECT_EQ(decodeSavedLightingPalette(fast), decodeSavedLightingPalette(original));

  const auto breathing = makeLightingEffectRecord(fast, LightingEffect::breathing);
  EXPECT_EQ(decodeSavedLightingSpeed(breathing), 15);
  EXPECT_EQ(decodeSavedLightingEffect(breathing), LightingEffect::breathing);
  EXPECT_EQ(decodeSavedLightingSpeed(makeLightingSpeedRecord(breathing, 0)), 0);
  EXPECT_THROW(std::ignore = makeLightingSpeedRecord(original, 16), DeviceError);

  auto reserved = original;
  for (usize entry = 0; entry < kLightingPaletteSize; ++entry) {
    reserved[kEffectOffset + entry * 4 + 1] = std::byte{0x05};
  }
  updateProfileChecksums(reserved);
  EXPECT_FALSE(decodeSavedLightingEffect(reserved));
  EXPECT_FALSE(decodeSavedLightingSpeed(reserved));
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
  const std::array speedArgs{"bloody", "lighting-speed-set", "15"};
  EXPECT_EQ(std::get<LightingSpeedSetCommand>(parseCommandLine(static_cast<i32>(speedArgs.size()), speedArgs.data())).speed, 15);
  const std::array tooFast{"bloody", "lighting-speed-set", "16"};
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

}  // namespace
}  // namespace ob
