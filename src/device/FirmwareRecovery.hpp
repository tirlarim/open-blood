#pragma once

#include "Config.hpp"
#include <filesystem>
#include <vector>

namespace ob {

class A70RecoveryImage {
public:
  [[nodiscard]] static A70RecoveryImage load(const std::filesystem::path& path);

  [[nodiscard]] std::span<const HidReport> reports() const { return reports_; }

private:
  explicit A70RecoveryImage(std::vector<HidReport> reports) : reports_(std::move(reports)) {}

  std::vector<HidReport> reports_;
};

}  // namespace ob
