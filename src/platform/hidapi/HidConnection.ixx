module;

#include <hidapi/hidapi.h>

export module ob:platform.hidapi.HidConnection;

import std;
import foundation;

export namespace ob {

void initializeHidApi();

// The report exchange a device session needs. Tests substitute a scripted device.
class HidReportTransport {
public:
  HidReportTransport() = default;
  HidReportTransport(const HidReportTransport&) = default;
  HidReportTransport(HidReportTransport&&) = default;
  HidReportTransport& operator=(const HidReportTransport&) = default;
  HidReportTransport& operator=(HidReportTransport&&) = default;
  virtual ~HidReportTransport() = default;

  virtual void sendFeature(std::span<const std::byte> report) const = 0;
  [[nodiscard]] virtual usize readFeature(std::span<std::byte> report) const = 0;
  [[nodiscard]] virtual usize readInput(std::span<std::byte> report, std::chrono::milliseconds timeout) const = 0;
};

class HidConnection final : public HidReportTransport {
public:
  explicit HidConnection(std::string_view path);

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
};

}  // namespace ob
