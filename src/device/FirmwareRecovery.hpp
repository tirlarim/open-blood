#pragma once

#include "models/A70Recovery.hpp"
#include <filesystem>
#include <vector>

namespace ob {

class A70RecoveryImage {
public:
  [[nodiscard]] static A70RecoveryImage load(const std::filesystem::path& path, A70RecoveryMode mode);

  [[nodiscard]] std::span<const HidReport> reports() const { return reports_; }

  [[nodiscard]] const A70RecoveryProfile& profile() const { return recoveryProfile(mode_); }

private:
  A70RecoveryImage(std::vector<HidReport> reports, const A70RecoveryMode mode) : reports_(std::move(reports)), mode_(mode) {}

  std::vector<HidReport> reports_;
  A70RecoveryMode mode_;
};

}  // namespace ob
