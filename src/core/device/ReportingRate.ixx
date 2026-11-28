export module ob:core.device.ReportingRate;

import std;
import foundation;

export namespace ob {

struct ReportingRateStatus {
  std::optional<u16> savedCode;
  std::optional<u8> liveCode;
  // The highest rate that WorkShop offers for the model.
  u16 maxHz{};
};

[[nodiscard]] ReportingRateStatus readReportingRateStatus(const std::function<bool()>& cancelled = {});
[[nodiscard]] std::optional<u16> decodeReportingRate(u16 code);
[[nodiscard]] u8 encodeReportingRate(u16 hertz);
void saveReportingRate(u16 hertz, const std::function<bool()>& cancelled = {});

}  // namespace ob
