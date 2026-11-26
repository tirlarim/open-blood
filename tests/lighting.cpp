#include "core/device/Lighting.hpp"
#include "Error/DeviceError.hpp"
#include "interface/cli/CommandLine.hpp"
#include "core/commons/LittleEndian.hpp"
#include "core/device/ProfileRecord.hpp"
#include <gtest/gtest.h>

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

TEST(CommandLine, ValidatesLightingArguments) {
  const std::array effectArgs{"bloody", "lighting-effect-set", "lights-off"};
  const auto effect = parseCommandLine(static_cast<i32>(effectArgs.size()), effectArgs.data());
  EXPECT_EQ(std::get<LightingEffectSetCommand>(effect).effect, LightingEffect::lightsOff);
  const std::array brightnessArgs{"bloody", "brightness-set", "0"};
  const auto brightness = parseCommandLine(static_cast<i32>(brightnessArgs.size()), brightnessArgs.data());
  EXPECT_EQ(std::get<BrightnessSetCommand>(brightness).level, 0);
  for (const auto& argv : {std::array{"bloody", "lighting-effect-set", "rainbow"}, std::array{"bloody", "brightness-set", "4"}}) {
    EXPECT_EQ(std::get<CommandLineExit>(parseCommandLine(static_cast<i32>(argv.size()), argv.data())).code, 2);
  }
}

}  // namespace
}  // namespace ob
