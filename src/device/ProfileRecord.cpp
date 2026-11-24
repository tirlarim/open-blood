#include "ProfileRecord.hpp"
#include "Error/DeviceError.hpp"
#include "commons/LittleEndian.hpp"
#include <algorithm>
#include <limits>

namespace ob {

usize buttonProfileSize(const std::span<const std::byte, kButtonProfileHeaderSize> header, const bool includeDisabled) {
  const auto marker = littleEndianWord(header, 0);
  if ((marker != kFlashProfileMarker && !(includeDisabled && marker == 0)) ||
      littleEndianWord(header, kFlashWordSize) != kFlashProfileMarker) {
    throw DeviceError("An enabled custom button profile is required.");
  }
  const usize lastSection = littleEndianWord(header, kButtonProfileLastSectionWord * kFlashWordSize);
  const usize words = lastSection + kButtonProfileEndWords;
  if (lastSection < kButtonProfileHeaderSize / kFlashWordSize || words > kMaxButtonProfileWords) {
    throw DeviceError("Unrecognized custom button profile length.");
  }
  return ((words + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkSize;
}

usize buttonProfileWriteSize(const usize recordSize) {
  static_assert(kCustomButtonProfileWord % kButtonProfileEraseBlockWords == 0);
  static_assert(kMaxButtonProfileWords % kButtonProfileEraseBlockWords == 0);
  constexpr auto blockSize = kButtonProfileEraseBlockWords * kFlashWordSize;
  if (recordSize == 0 || recordSize % kProfileWriteChunkSize != 0 || recordSize > kMaxButtonProfileWords * kFlashWordSize) {
    throw DeviceError("Invalid custom button profile write length.");
  }
  return ((recordSize + blockSize - 1) / blockSize) * blockSize;
}

void verifyCustomButtonProfile(const std::span<const std::byte> record, const bool includeDisabled) {
  if (record.size() < kButtonProfileHeaderSize ||
      buttonProfileSize(record.first<kButtonProfileHeaderSize>(), includeDisabled) != record.size()) {
    throw DeviceError("The custom button profile length does not match its header.");
  }
  const auto [sum, weighted] = profileChecksums(record);
  if (sum != littleEndianWord(record, kProfileChecksumWord * kFlashWordSize) ||
      weighted != littleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize)) {
    throw DeviceError("The custom button profile checksums are invalid.");
  }
}

std::array<u16, 2> profileChecksums(const std::span<const std::byte> record) {
  u32 sum = 0;
  u32 weighted = 0;
  for (usize index = kProfileDataWord; index < record.size() / kFlashWordSize; ++index) {
    const auto word = littleEndianWord(record, index * kFlashWordSize);
    sum += word;
    weighted += static_cast<u32>(index) * word;
  }
  return {static_cast<u16>(sum), static_cast<u16>(weighted)};
}

void updateProfileChecksums(const std::span<std::byte> record) {
  const auto [sum, weighted] = profileChecksums(record);
  storeLittleEndianWord(record, kProfileChecksumWord * kFlashWordSize, sum);
  storeLittleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize, weighted);
}

HidReport makeProfileMarkerReport(const u16 address, const u16 marker) {
  HidReport report{
      kReportId, kProfileTransfer, kProfileWriteFinish, static_cast<std::byte>(address >> 8u), static_cast<std::byte>(address & 0xffu)};
  storeLittleEndianWord(report, kFlashHeaderSize, marker);
  return report;
}

std::vector<HidReport> makeProfileWriteReports(const u16 address, const std::span<const std::byte> record, const usize markerCount) {
  if (record.empty() || record.size() % kProfileWriteChunkSize != 0 ||
      record.size() / kFlashWordSize > static_cast<usize>(std::numeric_limits<u16>::max()) + 1 - address || markerCount == 0 ||
      markerCount > kProfileChecksumWord) {
    throw DeviceError("Invalid profile write size or marker count.");
  }

  const auto chunkCount = record.size() / kProfileWriteChunkSize;
  std::vector<HidReport> reports(chunkCount + markerCount);
  for (usize index = 0; index < chunkCount; ++index) {
    const auto chunkAddress = address + index * kProfileWriteChunkWords;
    auto& chunk = reports[index];
    chunk = {
        kReportId,
        kProfileTransfer,
        kProfileWriteChunk,
        static_cast<std::byte>(chunkAddress >> 8u),
        static_cast<std::byte>(chunkAddress & 0xffu),
        kProfileWriteFlag};
    std::ranges::copy(record.subspan(index * kProfileWriteChunkSize, kProfileWriteChunkSize), chunk.begin() + kFlashHeaderSize);
  }
  for (usize index = 0; index < markerCount; ++index) {
    const auto offset = index * kFlashWordSize;
    storeLittleEndianWord(reports.front(), kFlashHeaderSize + offset, kDeferredProfileMarker);
    reports[chunkCount + index] = makeProfileMarkerReport(static_cast<u16>(address + index), littleEndianWord(record, offset));
  }
  return reports;
}

}  // namespace ob
