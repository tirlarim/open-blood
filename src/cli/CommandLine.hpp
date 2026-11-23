#pragma once

#include <string>
#include <types/types.h>
#include <variant>

namespace ob {

struct StatusCommand {};

struct ButtonSlotsCommand {};

struct BackupCommand {
  std::string path;
};

struct CommandLineExit {
  i32 code;
};

using ParsedCommandLine = std::variant<StatusCommand, ButtonSlotsCommand, BackupCommand, CommandLineExit>;

[[nodiscard]] ParsedCommandLine parseCommandLine(i32 argc, const char* const* argv);

}  // namespace ob
