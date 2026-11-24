#include "KeyResponse.hpp"
#include "Error/DeviceError.hpp"
#include "ProfileRecord.hpp"
#include "commons/LittleEndian.hpp"

namespace ob {

KeyResponse decodeKeyResponse(const KeyResponseHeader& factory, const KeyResponseHeader& custom) {
  if (littleEndianWord(factory, 0) != kFlashProfileMarker || littleEndianWord(factory, kFlashWordSize) != kFlashProfileMarker) {
    throw DeviceError("Unrecognized factory button profile header.");
  }

  const bool customProfile = std::to_integer<u8>(custom.front()) == kCustomButtonProfileMarker;
  const auto& profile = customProfile ? custom : factory;
  const auto code = std::to_integer<u8>(profile[kKeyResponseCodeOffset]);
  if (code < kMinKeyResponseCode || code > kMaxKeyResponseCode) {
    throw DeviceError("Unrecognized Key Response code 0x{:02x} in the {} button profile.", code, customProfile ? "custom" : "factory");
  }
  return KeyResponse{.milliseconds = static_cast<u8>(code - kMinKeyResponseCode), .customProfile = customProfile};
}

usize buttonProfileSize(const std::span<const std::byte, kButtonProfileHeaderSize> header) {
  if (littleEndianWord(header, 0) != kFlashProfileMarker || littleEndianWord(header, kFlashWordSize) != kFlashProfileMarker) {
    throw DeviceError("Saving Key Response requires an enabled custom button profile.");
  }
  const usize lastSection = littleEndianWord(header, kButtonProfileLastSectionWord * kFlashWordSize);
  const usize words = lastSection + kButtonProfileEndWords;
  if (lastSection < kButtonProfileHeaderSize / kFlashWordSize || words > kMaxButtonProfileWords) {
    throw DeviceError("Unrecognized custom button profile length.");
  }
  return ((words + kProfileWriteChunkWords - 1) / kProfileWriteChunkWords) * kProfileWriteChunkSize;
}

std::vector<std::byte> makeKeyResponseRecord(const std::span<const std::byte> record, const u8 milliseconds) {
  if (milliseconds > kMaxKeyResponseMilliseconds) {
    throw DeviceError("Key Response must be between 0 and {} ms.", kMaxKeyResponseMilliseconds);
  }
  if (record.size() < kButtonProfileHeaderSize || buttonProfileSize(record.first<kButtonProfileHeaderSize>()) != record.size()) {
    throw DeviceError("The custom button profile length does not match its header.");
  }
  const auto [sum, weighted] = profileChecksums(record);
  if (sum != littleEndianWord(record, kProfileChecksumWord * kFlashWordSize) ||
      weighted != littleEndianWord(record, kProfileWeightedChecksumWord * kFlashWordSize)) {
    throw DeviceError("The custom button profile checksums are invalid.");
  }

  std::vector<std::byte> updated(record.begin(), record.end());
  updated[kKeyResponseCodeOffset] = static_cast<std::byte>(milliseconds + kMinKeyResponseCode);
  updateProfileChecksums(updated);
  return updated;
}

HidReport makeKeyResponseApplyReport(const std::span<const std::byte, kButtonProfileHeaderSize> header) {
  HidReport report{kReportId, kApplyButtonSettings};
  report[kApplyButtonTableLimitOffset] = header[kButtonTableLimitWord * kFlashWordSize + 1];
  // A clear bit 7 at byte 9 leaves the active button table selected.
  report[kApplyKeyResponseOffset] = header[kKeyResponseCodeOffset];
  return report;
}

}  // namespace ob
