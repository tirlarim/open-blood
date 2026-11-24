#pragma once

#include "Config.hpp"
#include <vector>

namespace ob {

using ButtonProfileHeader = std::array<std::byte, kButtonProfileHeaderSize>;

[[nodiscard]] usize buttonProfileSize(std::span<const std::byte, kButtonProfileHeaderSize> header, bool includeDisabled = false);
[[nodiscard]] usize buttonProfileWriteSize(usize recordSize);
void verifyCustomButtonProfile(std::span<const std::byte> record, bool includeDisabled = false);
[[nodiscard]] std::array<u16, 2> profileChecksums(std::span<const std::byte> record);
void updateProfileChecksums(std::span<std::byte> record);
[[nodiscard]] HidReport makeProfileMarkerReport(u16 address, u16 marker);
[[nodiscard]] std::vector<HidReport> makeProfileWriteReports(u16 address, std::span<const std::byte> record, usize markerCount);

}  // namespace ob
