export module ob:platform.LogLocation;

import std;
import foundation;

export namespace ob {

inline constexpr usize kKeptLogFiles = 20;

// The per-user log directory: ~/Library/Logs/OpenBlood on macOS,
// $XDG_STATE_HOME/open-blood/logs on Linux, and %LOCALAPPDATA%\OpenBlood\Logs on Windows.
[[nodiscard]] std::filesystem::path userLogDirectory();

// Removes the oldest "<program>-*<extension>" files in the directory until at most keep remain.
void pruneLogFiles(const std::filesystem::path& directory, std::string_view program, usize keep, std::string_view extension = ".log");

// Starts the shared logger with one file per run in userLogDirectory(), named after the program.
// Keeps the newest kKeptLogFiles files of the program. Logging falls back to stderr on failure.
// HID traces of the program are saved to the same directory.
void initLogging(std::string_view program);

// Saves the HID trace of this process when OPEN_BLOOD_HID_TRACE is set and not "0".
std::optional<std::filesystem::path> saveRequestedHidTrace();

}  // namespace ob
