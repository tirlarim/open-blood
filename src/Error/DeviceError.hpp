#pragma once

#include <backtrace/errors/TracedBaseError.hpp>
#include <fmt/format.h>
#include <string>
#include <utility>

namespace ob {

class DeviceError final : public TracedBaseError {
public:
  explicit DeviceError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit DeviceError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
