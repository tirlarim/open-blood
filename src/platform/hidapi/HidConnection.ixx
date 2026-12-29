module;

#include <hidapi/hidapi.h>

export module ob:platform.hidapi.HidConnection;

import std;
import foundation;

export namespace ob {

void initializeHidApi();

// The length of a numbered feature report with its ID, from the HID report descriptor. Returns
// nothing when the descriptor is malformed or has no such report.
[[nodiscard]] std::optional<usize> featureReportSize(std::span<const std::byte> descriptor, std::byte reportId);

// The report exchange a device session needs. Tests substitute a scripted device.
class HidReportTransport {
public:
  HidReportTransport() = default;
  HidReportTransport(const HidReportTransport&) = default;
  HidReportTransport(HidReportTransport&&) = default;
  HidReportTransport& operator=(const HidReportTransport&) = default;
  HidReportTransport& operator=(HidReportTransport&&) = default;
  virtual ~HidReportTransport() = default;

  // The length of the configuration report that the mouse declares. Its firmware ignores a request
  // of another length.
  [[nodiscard]] virtual usize featureReportSize() const = 0;
  virtual void sendFeature(std::span<const std::byte> report) const = 0;
  [[nodiscard]] virtual usize readFeature(std::span<std::byte> report) const = 0;
  [[nodiscard]] virtual usize readInput(std::span<std::byte> report, std::chrono::milliseconds timeout) const = 0;
  // Gives the mouse time to write its memory. A scripted device needs none.
  virtual void settle(const std::chrono::milliseconds duration) const { std::this_thread::sleep_for(duration); }
};

class HidConnection final : public HidReportTransport {
public:
  explicit HidConnection(std::string_view path);

  [[nodiscard]] usize featureReportSize() const override { return featureReportSize_; }
  void sendFeature(std::span<const std::byte> report) const override;
  [[nodiscard]] usize readFeature(std::span<std::byte> report) const override;
  [[nodiscard]] usize readInput(std::span<std::byte> report, std::chrono::milliseconds timeout) const override;
  [[nodiscard]] std::optional<u32> locationId() const;

private:
  struct Close {
    void operator()(hid_device_* device) const noexcept;
  };

  std::unique_ptr<hid_device_, Close> device_;
  std::string path_;
  usize featureReportSize_;
};

}  // namespace ob
