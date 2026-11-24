#include "KeyResponse.hpp"
#include "Error/DeviceError.hpp"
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

}  // namespace ob
