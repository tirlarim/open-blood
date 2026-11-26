module;

#include <fmt/format.h>

export module ob:error.RequestError;

import std;
import foundation;

export namespace ob {

// A service request that is malformed or names an invalid value. Nothing was written.
class InvalidRequestError final : public TracedBaseError {
public:
  explicit InvalidRequestError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit InvalidRequestError(fmt::format_string<Args...> format, Args&&... args)
      : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
