module;

#include <fmt/format.h>

export module ob:error.HidTraceError;

import std;
import foundation;

export namespace ob {

// A HID trace file could not be read or saved.
class HidTraceError final : public TracedBaseError {
public:
  explicit HidTraceError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit HidTraceError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
