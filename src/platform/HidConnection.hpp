#pragma once

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <types/types.h>

struct hid_device_;

namespace ob {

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
};

}  // namespace ob
