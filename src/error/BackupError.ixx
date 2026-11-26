module;

#include <fmt/format.h>

export module ob:error.BackupError;

import std;
import foundation;

export namespace ob {

class BackupError final : public TracedBaseError {
public:
  template <typename... Args>
  explicit BackupError(fmt::format_string<Args...> format, Args&&... args) : TracedBaseError(format, std::forward<Args>(args)...) {}
};

}  // namespace ob
