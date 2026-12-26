#pragma once

// A smooth-palette lighting animation as `lighting.setAnimation` takes it, and its red,
// green, and blue values over time, measured in breaths at the selected speed. The math
// matches the macOS app's LightingAnimation.swift.

#include <QJsonObject>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace ob::gui {

struct LightingChannel {
  // Added to a 16-bit phase per breathing step: one cycle takes 128 / speed breaths, and 0 holds still.
  int speed = 0;
  QString curve = QStringLiteral("triangle");
  int phase = 0;
  int low = 0;
  int high = 0;

  [[nodiscard]] bool moves() const { return speed > 0 && curve != u"constant"; }
  [[nodiscard]] double cycleBreaths() const { return 128.0 / std::max(speed, 1); }
  bool operator==(const LightingChannel&) const = default;
};

struct LightingAnimation {
  static constexpr QStringView kChannelWave = u"channels";
  static constexpr QStringView kFade = u"fade";
  // Firmware speed settings from slowest to fastest, with breathing increments 1, 2, 3, 4, 6, 8, 11, and 15.
  static constexpr std::array kSpeedOrder{1, 0, 2, 3, 4, 5, 6, 7};

  QString wave;
  // The firmware's speed setting: 0 is the stock speed, between settings 1 and 2.
  int speed = 0;
  QStringList palette;
  std::array<LightingChannel, 3> channels;

  static std::optional<LightingAnimation> fromJson(const QJsonObject& object);
  static std::optional<LightingAnimation> fromVariant(const QVariantMap& map);
  [[nodiscard]] QJsonObject toJson() const;
  [[nodiscard]] QVariantMap toVariant() const;

  [[nodiscard]] bool usesChannels() const { return wave == kChannelWave; }
  // Whether two animations look the same on the mouse.
  [[nodiscard]] bool shows(const LightingAnimation& other) const;
  // Takes the wave, the speed, and the half of the animation that a preset uses.
  void use(const LightingAnimation& preset);

  // The speed setting as a position from 1 (slowest) to 8.
  [[nodiscard]] int speedPosition() const;
  void setSpeedPosition(int position);

  // The graph's time window: the palette's seven breaths, or whole breaths that show one
  // cycle of the slowest moving channel, 4 to 16 of them.
  [[nodiscard]] double span() const;
  static double shape(const QString& curve, double phase);
  [[nodiscard]] double component(int color, int channel) const;
  void setComponent(int color, int channel, int value);
  // A channel's value 0-255 at a time in breaths.
  [[nodiscard]] double value(int channel, double time) const;
  // The first peak of a channel, where its shift handle sits.
  [[nodiscard]] double peak(int channel) const;

  bool operator==(const LightingAnimation&) const = default;
};

struct LightingPreset {
  QString id;
  QString label;
  LightingAnimation animation;
};

// The saved animation from `lighting.get`, when the firmware has the smooth-palette patch.
// Channel mode stores its settings over the palette, and a palette animation has no
// channels, so the missing half comes from the first preset that has it.
std::optional<LightingAnimation> savedLightingAnimation(const QJsonObject& lighting,
                                                        const std::vector<LightingPreset>& presets);

}  // namespace ob::gui
