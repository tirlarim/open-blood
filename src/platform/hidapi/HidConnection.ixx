module;

#include <hidapi/hidapi.h>

export module ob:platform.hidapi.HidConnection;

import std;
import foundation;

export namespace ob {

void initializeHidApi();

class HidConnection {
public:
  explicit HidConnection(std::string_view path);

  void sendFeature(std::span<const std::byte> report) const;
  [[nodiscard]] usize readFeature(std::span<std::byte> report) const;
  [[nodiscard]] usize readInput(std::span<std::byte> report, std::chrono::milliseconds timeout) const;
  [[nodiscard]] std::optional<u32> locationId() const;

private:
  struct Close {
    void operator()(hid_device_* device) const noexcept;
  };

  std::unique_ptr<hid_device_, Close> device_;
  std::string path_;
};

}  // namespace ob
