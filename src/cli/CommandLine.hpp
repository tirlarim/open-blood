#pragma once

#include <string>
#include <types/types.h>
#include <variant>

namespace ob {

struct StatusCommand {};

struct BackupCommand {
  std::string path;
};

struct CommandLineExit {
  i32 code;
};

using ParsedCommandLine = std::variant<StatusCommand, BackupCommand, CommandLineExit>;

[[nodiscard]] ParsedCommandLine parseCommandLine(i32 argc, const char* const* argv);

}  // namespace ob
