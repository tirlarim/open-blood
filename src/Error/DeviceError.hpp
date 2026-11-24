#pragma once

#include <backtrace/errors/TracedBaseError.hpp>
#include <fmt/format.h>
#include <string>
#include <types/types.h>
#include <utility>

namespace ob {

class DeviceError : public TracedBaseError {
public:
  explicit DeviceError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit DeviceError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

class IokitError final : public DeviceError {
public:
  IokitError(const i32 result, std::string message) : DeviceError(std::move(message)), result_(result) {}
  [[nodiscard]] i32 result() const { return result_; }

private:
  i32 result_;
};

}  // namespace ob
