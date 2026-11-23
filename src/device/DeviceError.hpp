#pragma once

#include "pch.h"

namespace bloody_a70 {

class DeviceError final : public TracedBaseError {
public:
  explicit DeviceError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit DeviceError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace bloody_a70
