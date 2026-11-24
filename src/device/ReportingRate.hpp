#pragma once

#include <functional>
#include <optional>
#include <types/types.h>

namespace ob {

struct ReportingRateStatus {
  std::optional<u16> savedCode;
  std::optional<u8> liveCode;
};

[[nodiscard]] ReportingRateStatus readReportingRateStatus(const std::function<bool()>& cancelled = {});
[[nodiscard]] std::optional<u16> decodeReportingRate(u16 code);
[[nodiscard]] u8 encodeReportingRate(u16 hertz);
void saveReportingRate(u16 hertz, const std::function<bool()>& cancelled = {});

}  // namespace ob
