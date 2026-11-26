#pragma once

#include <filesystem>
#include <string_view>
#include <types/types.h>

namespace ob {

inline constexpr usize kKeptLogFiles = 20;

// The per-user log directory: ~/Library/Logs/OpenBlood on macOS,
// $XDG_STATE_HOME/open-blood/logs on Linux, and %LOCALAPPDATA%\OpenBlood\Logs on Windows.
[[nodiscard]] std::filesystem::path userLogDirectory();

// Removes the oldest "<program>-*.log" files in the directory until at most keep remain.
void pruneLogFiles(const std::filesystem::path& directory, std::string_view program, usize keep);

// Starts the shared logger with one file per run in userLogDirectory(), named after the program.
// Keeps the newest kKeptLogFiles files of the program. Logging falls back to stderr on failure.
void initLogging(std::string_view program);

}  // namespace ob
