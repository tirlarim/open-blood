module;

#include <fmt/format.h>
#if defined(_WIN32)
#include <process.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif

module ob;

namespace ob {
namespace {

[[nodiscard]] std::string environment(const char* name) {
#if defined(_WIN32)
  char* value = nullptr;
  usize size = 0;
  if (_dupenv_s(&value, &size, name) != 0 || value == nullptr) {
    return {};
  }
  std::string result(value);
  std::free(value);
  return result;
#else
  const char* value = std::getenv(name);
  return value ? value : "";
#endif
}

#if !defined(_WIN32)
[[nodiscard]] fs::path homeDirectory() {
  if (auto home = environment("HOME"); !home.empty()) {
    return home;
  }
  std::vector<char> buffer(16384);
  passwd entry{};
  passwd* result = nullptr;
  if (getpwuid_r(getuid(), &entry, buffer.data(), buffer.size(), &result) == 0 && result && result->pw_dir) {
    return result->pw_dir;
  }
  return {};
}
#endif

[[nodiscard]] u64 processId() {
#if defined(_WIN32)
  return static_cast<u64>(_getpid());
#else
  return static_cast<u64>(getpid());
#endif
}

// The logger expands the pattern with strftime, so literal percent signs must be doubled.
[[nodiscard]] std::string strftimeLiteral(const std::string_view text) {
  std::string escaped;
  for (const char character : text) {
    escaped += character;
    if (character == '%') {
      escaped += '%';
    }
  }
  return escaped;
}

}  // namespace

fs::path userLogDirectory() {
#if defined(__APPLE__)
  if (const auto home = homeDirectory(); !home.empty()) {
    return home / "Library" / "Logs" / "OpenBlood";
  }
#elif defined(_WIN32)
  if (const auto local = environment("LOCALAPPDATA"); !local.empty()) {
    return fs::path(local) / "OpenBlood" / "Logs";
  }
#else
  if (const fs::path state = environment("XDG_STATE_HOME"); state.is_absolute()) {
    return state / "open-blood" / "logs";
  }
  if (const auto home = homeDirectory(); !home.empty()) {
    return home / ".local" / "state" / "open-blood" / "logs";
  }
#endif
  std::error_code error;
  return fs::temp_directory_path(error) / "OpenBlood" / "Logs";
}

void pruneLogFiles(const fs::path& directory, const std::string_view program, const usize keep, const std::string_view extension) {
  const auto prefix = std::string(program) + '-';
  std::vector<fs::path> logs;
  std::error_code error;
  for (fs::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error)) {
    const auto name = entry->path().filename().string();
    if (name.starts_with(prefix) && name.ends_with(extension) && entry->is_regular_file(error)) {
      logs.push_back(entry->path());
    }
  }
  if (logs.size() <= keep) {
    return;
  }
  // File names start with the program and a sortable timestamp.
  std::ranges::sort(logs);
  for (const auto& old : std::span{logs}.first(logs.size() - keep)) {
    fs::remove(old, error);
  }
}

void initLogging(const std::string_view program) {
  const auto directory = userLogDirectory();
  pruneLogFiles(directory, program, kKeptLogFiles - 1);
  const auto stem = strftimeLiteral((directory / program).string());
  Logger::init(fmt::format("{}-%Y-%m-%d_%H-%M-%S-{}.log", stem, processId()));
  HidTrace::global().setOutput(directory, std::string(program), processId());
}

std::optional<fs::path> saveRequestedHidTrace() {
  if (const auto value = environment("OPEN_BLOOD_HID_TRACE"); value.empty() || value == "0") {
    return std::nullopt;
  }
  return HidTrace::global().save("requested with OPEN_BLOOD_HID_TRACE");
}

}  // namespace ob
