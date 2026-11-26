#include "ReportingRate.hpp"
#include "Config.hpp"
#include "Error/DeviceError.hpp"
#include <algorithm>

namespace ob {

std::optional<u16> decodeReportingRate(const u16 code) {
  const auto rate = std::ranges::find(kReportingRates, code, &std::pair<u16, u8>::second);
  if (rate == kReportingRates.end()) {
    return std::nullopt;
  }
  return rate->first;
}

u8 encodeReportingRate(const u16 hertz) {
  const auto rate = std::ranges::find(kReportingRates, hertz, &std::pair<u16, u8>::first);
  if (rate == kReportingRates.end()) {
    throw DeviceError("Unsupported reporting rate of {} Hz. Choose 125, 250, 500, 1000, or 2000 Hz.", hertz);
  }
  return rate->second;
}

}  // namespace ob
