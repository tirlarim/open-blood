#pragma once

#include <backtrace/errors/TracedBaseError.hpp>
#include <fmt/format.h>
#include <utility>

namespace ob {

class BackupError final : public TracedBaseError {
public:
  template <typename... Args>
  explicit BackupError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
