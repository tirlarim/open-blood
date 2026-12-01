module ob;

namespace ob {
namespace {

constexpr usize kWheelWords = 1 + kWheelColorSlots;

bool hasWheelMarker(const std::span<const std::byte, kCpiRecordSize> record) {
  return littleEndianWord(record, kCpiWheelMarkerWord * kFlashWordSize) == kWheelColorMarker;
}

}  // namespace

std::optional<WheelColors> decodeWheelColors(const std::span<const std::byte, kCpiRecordSize> record) {
  if (!hasWheelMarker(record)) {
    return std::nullopt;
  }
  WheelColors colors{};
  for (usize slot = 0; slot < colors.size(); ++slot) {
    const auto word = littleEndianWord(record, (kCpiWheelMarkerWord + 1 + slot) * kFlashWordSize);
    colors[slot] = {.red = static_cast<u8>(word & 0xffu), .green = static_cast<u8>(word >> 8u)};
  }
  return colors;
}

CpiRecord makeWheelColorRecord(CpiRecord record, const std::optional<WheelColors>& colors) {
  std::array<u16, kWheelWords> words{};
  if (colors) {
    words[0] = kWheelColorMarker;
    std::ranges::transform(
        *colors, words.begin() + 1, [](const WheelColor color) { return static_cast<u16>(color.green << 8u | color.red); });
  }
  for (usize index = 0; index < words.size(); ++index) {
    storeLittleEndianWord(record, (kCpiWheelMarkerWord + index) * kFlashWordSize, words[index]);
  }
  updateProfileChecksums(record);
  return record;
}

CpiRecord keepWheelColors(const std::span<const std::byte, kCpiRecordSize> saved, CpiRecord updated) {
  const auto colors = decodeWheelColors(saved);
  if (!colors || hasWheelMarker(updated)) {
    return updated;
  }
  return makeWheelColorRecord(updated, colors);
}

std::optional<WheelColor> parseWheelColor(const std::string_view text) {
  const auto color = parseLightingColor(text);
  if (!color || color->blue != 0) {
    return std::nullopt;
  }
  return WheelColor{.red = color->red, .green = color->green};
}

}  // namespace ob
