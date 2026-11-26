module;

#include <fmt/format.h>

export module ob:error.ServiceError;

import std;
import foundation;

export namespace ob {

// The local service could not set up or use its IPC transport.
class ServiceTransportError final : public TracedBaseError {
public:
  explicit ServiceTransportError(std::string message) : TracedBaseError(std::move(message)) {}

  template <typename... Args>
  explicit ServiceTransportError(fmt::format_string<Args...> format, Args&&... args)
      : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
