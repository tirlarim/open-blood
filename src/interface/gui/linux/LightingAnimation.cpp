#include "LightingAnimation.h"
#include <QJsonArray>
#include <cmath>
#include <numbers>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

int clamped(const int value, const int low, const int high) { return std::clamp(value, low, high); }

}  // namespace

std::optional<LightingAnimation> LightingAnimation::fromJson(const QJsonObject& object) {
  const auto palette = object[u"palette"].toArray();
  const auto channels = object[u"channels"].toArray();
  if (!object[u"wave"].isString() || palette.size() != 7 || channels.size() != 3) {
    return std::nullopt;
  }
  LightingAnimation animation{.wave = object[u"wave"].toString(), .speed = object[u"speed"].toInt()};
  for (const auto color : palette) {
    animation.palette.append(color.toString());
  }
  for (std::size_t index = 0; index < animation.channels.size(); ++index) {
    const auto channel = channels[static_cast<qsizetype>(index)].toObject();
    animation.channels[index] = {
        .speed = channel[u"speed"].toInt(),
        .curve = channel[u"curve"].toString(u"triangle"_s),
        .phase = channel[u"phase"].toInt(),
        .low = channel[u"low"].toInt(),
        .high = channel[u"high"].toInt(),
    };
  }
  return animation;
}

std::optional<LightingAnimation> LightingAnimation::fromVariant(const QVariantMap& map) {
  return fromJson(QJsonObject::fromVariantMap(map));
}

QJsonObject LightingAnimation::toJson() const {
  QJsonArray channelArray;
  for (const auto& channel : channels) {
    channelArray.append(QJsonObject{{u"speed"_s, channel.speed},
                                    {u"curve"_s, channel.curve},
                                    {u"phase"_s, channel.phase},
                                    {u"low"_s, channel.low},
                                    {u"high"_s, channel.high}});
  }
  return {{u"wave"_s, wave},
          {u"speed"_s, speed},
          {u"palette"_s, QJsonArray::fromStringList(palette)},
          {u"channels"_s, channelArray}};
}

QVariantMap LightingAnimation::toVariant() const { return toJson().toVariantMap(); }

bool LightingAnimation::shows(const LightingAnimation& other) const {
  if (wave != other.wave || speed != other.speed) {
    return false;
  }
  return usesChannels() ? channels == other.channels : palette == other.palette;
}

void LightingAnimation::use(const LightingAnimation& preset) {
  wave = preset.wave;
  speed = preset.speed;
  if (preset.usesChannels()) {
    channels = preset.channels;
  } else {
    palette = preset.palette;
  }
}

int LightingAnimation::speedPosition() const {
  const auto found = std::ranges::find(kSpeedOrder, speed);
  return found == kSpeedOrder.end() ? 2 : static_cast<int>(found - kSpeedOrder.begin()) + 1;
}

void LightingAnimation::setSpeedPosition(const int position) {
  speed = kSpeedOrder[static_cast<std::size_t>(clamped(position, 1, static_cast<int>(kSpeedOrder.size())) - 1)];
}

double LightingAnimation::span() const {
  if (!usesChannels()) {
    return static_cast<double>(palette.size());
  }
  double longest = 0;
  for (const auto& channel : channels) {
    if (channel.moves()) {
      longest = std::max(longest, channel.cycleBreaths());
    }
  }
  return std::min(16.0, std::max(4.0, std::ceil(longest > 0 ? longest : 4)));
}

double LightingAnimation::shape(const QString& curve, const double phase) {
  const double p = phase - std::floor(phase);
  const double triangle = 1 - std::abs(2 * p - 1);
  if (curve == u"triangle") return triangle;
  if (curve == u"sine") return (1 - std::cos(2 * std::numbers::pi * p)) / 2;
  if (curve == u"log") return std::log(1 + 63 * triangle) / std::log(64.0);
  if (curve == u"steps") return std::min(3.0, std::floor(4 * triangle)) / 3;
  if (curve == u"sawtooth") return p;
  return 1;
}

double LightingAnimation::component(const int color, const int channel) const {
  if (color < 0 || color >= palette.size()) {
    return 0;
  }
  return (palette[color].toInt(nullptr, 16) >> (16 - 8 * channel)) & 255;
}

void LightingAnimation::setComponent(const int color, const int channel, const int value) {
  if (color < 0 || color >= palette.size() || channel < 0 || channel > 2) {
    return;
  }
  const int shift = 16 - 8 * channel;
  const int rgb = (palette[color].toInt(nullptr, 16) & ~(255 << shift)) | (clamped(value, 0, 255) << shift);
  palette[color] = u"%1"_s.arg(rgb, 6, 16, QChar(u'0'));
}

double LightingAnimation::value(const int channel, const double time) const {
  if (!usesChannels()) {
    if (palette.isEmpty()) {
      return 0;
    }
    const int color = static_cast<int>(std::floor(time)) % static_cast<int>(palette.size());
    const double t = time - std::floor(time);
    const double current = component(color, channel);
    if (wave == kFade) {
      return current + (component((color + 1) % static_cast<int>(palette.size()), channel) - current) * t;
    }
    return current * shape(wave, t);
  }
  const auto& settings = channels[static_cast<std::size_t>(channel)];
  if (settings.curve == u"constant") {
    return settings.high;
  }
  const double phase = time * settings.speed / 128 + settings.phase / 256.0;
  return settings.low + (settings.high - settings.low) * shape(settings.curve, phase);
}

double LightingAnimation::peak(const int channel) const {
  const auto& settings = channels[static_cast<std::size_t>(channel)];
  if (settings.speed <= 0) {
    return 0;
  }
  const double peakPhase = settings.curve == u"sawtooth" ? 0.999 : 0.5;
  double time = (peakPhase - settings.phase / 256.0) * settings.cycleBreaths();
  while (time < 0) {
    time += settings.cycleBreaths();
  }
  return time;
}

std::optional<LightingAnimation> savedLightingAnimation(const QJsonObject& lighting,
                                                        const std::vector<LightingPreset>& presets) {
  if (!lighting[u"smoothPalettePatch"].toBool() || !lighting[u"savedWave"].isString()) {
    return std::nullopt;
  }
  const auto wave = lighting[u"savedWave"].toString();
  const auto channelPreset = std::ranges::find_if(presets, [](const auto& preset) { return preset.animation.usesChannels(); });
  const auto palettePreset = std::ranges::find_if(presets, [](const auto& preset) { return !preset.animation.usesChannels(); });

  QJsonObject object{{u"wave"_s, wave}, {u"speed"_s, lighting[u"savedSpeed"].toInt()}};
  if (wave == LightingAnimation::kChannelWave) {
    if (palettePreset == presets.end()) {
      return std::nullopt;
    }
    object[u"palette"_s] = QJsonArray::fromStringList(palettePreset->animation.palette);
  } else {
    object[u"palette"_s] = lighting[u"savedPalette"];
  }
  if (lighting[u"savedChannels"].isArray()) {
    object[u"channels"_s] = lighting[u"savedChannels"];
  } else if (channelPreset != presets.end()) {
    object[u"channels"_s] = channelPreset->animation.toJson()[u"channels"];
  }
  return LightingAnimation::fromJson(object);
}

}  // namespace ob::gui
