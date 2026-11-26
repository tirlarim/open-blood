export module ob:core.commons.LittleEndian;

import std;
import foundation;

export namespace ob {

[[nodiscard]] constexpr u16 littleEndianWord(const std::span<const std::byte> data, const usize offset) {
  return static_cast<u16>(std::to_integer<u32>(data[offset]) | (std::to_integer<u32>(data[offset + 1]) << 8u));
}

constexpr void storeLittleEndianWord(const std::span<std::byte> data, const usize offset, const u16 word) {
  data[offset] = static_cast<std::byte>(word & 0xffu);
  data[offset + 1] = static_cast<std::byte>(word >> 8u);
}

}  // namespace ob
