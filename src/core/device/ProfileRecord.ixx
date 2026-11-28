export module ob:core.device.ProfileRecord;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

using ButtonProfileHeader = std::array<std::byte, kButtonProfileHeaderSize>;

[[nodiscard]] usize buttonProfileSize(std::span<const std::byte, kButtonProfileHeaderSize> header, bool includeDisabled = false);
[[nodiscard]] usize buttonProfileWriteSize(usize recordSize);
void verifyCustomButtonProfile(std::span<const std::byte> record, bool includeDisabled = false);
[[nodiscard]] std::array<u16, 2> profileChecksums(std::span<const std::byte> record);
void updateProfileChecksums(std::span<std::byte> record);
[[nodiscard]] usize appendButtonProfileSection(std::vector<std::byte>& record, std::span<const std::byte> section);
[[nodiscard]] u16 storeButtonProfileSequence(std::vector<std::byte>& record, std::span<const u16> words);
// Rebuilds a custom button record in WorkShop's layout. Sequences that nothing references are
// dropped and identical sequences are stored once. A record in another layout is returned as is.
[[nodiscard]] std::vector<std::byte> normalizeButtonProfile(std::span<const std::byte> record);
[[nodiscard]] HidReport makeProfileMarkerReport(u16 address, u16 marker);
[[nodiscard]] std::vector<HidReport> makeProfileWriteReports(u16 address, std::span<const std::byte> record, usize markerCount);

}  // namespace ob
