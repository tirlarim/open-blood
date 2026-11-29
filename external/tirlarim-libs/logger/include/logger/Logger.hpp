#pragma once
#include <spdlog/spdlog.h>
#include <concepts>
#include <cstddef>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <traitify/IStringRepresentable.hpp>

namespace tlr {

enum class LoggerOverflowPolicy { Block, OverrunOldest };

struct LoggerSyncMode {};

struct LoggerAsyncMode {
  std::size_t queueSize = 8192;
  std::size_t threadCount = 1;
  LoggerOverflowPolicy overflowPolicy = LoggerOverflowPolicy::OverrunOldest;
};

using LoggerMode = std::variant<LoggerSyncMode, LoggerAsyncMode>;

class Logger {
public:
  enum class Level { Trace, Debug, Info, Warning, Error, Critical, Off };
  using OverflowPolicy = LoggerOverflowPolicy;

  static void init(const std::string& logFilePattern = "logs/%Y-%m-%d_%H-%M-%S.log", const LoggerMode& mode = LoggerSyncMode{});

  static void init(const LoggerMode& mode);

  template <typename... Args>
  static void trace(fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void debug(fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void info(fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void warning(fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void error(fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void critical(fmt::format_string<Args...> fmtStr, Args&&... args);

  static void trace(std::string_view msg);
  static void debug(std::string_view msg);
  static void info(std::string_view msg);
  static void warning(std::string_view msg);
  static void error(std::string_view msg);
  static void critical(std::string_view msg);

  // Overloads with source_location
  template <typename... Args>
  static void trace(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void debug(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void info(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void warning(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void error(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);
  template <typename... Args>
  static void critical(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args);

  static void trace(const std::source_location& loc, std::string_view msg);
  static void debug(const std::source_location& loc, std::string_view msg);
  static void info(const std::source_location& loc, std::string_view msg);
  static void warning(const std::source_location& loc, std::string_view msg);
  static void error(const std::source_location& loc, std::string_view msg);
  static void critical(const std::source_location& loc, std::string_view msg);

  // --- Interface-only logging (no ints, no random types) -----------------

  // By reference
  static void trace(const IStringRepresentable& obj);
  static void debug(const IStringRepresentable& obj);
  static void info(const IStringRepresentable& obj);
  static void warning(const IStringRepresentable& obj);
  static void error(const IStringRepresentable& obj);
  static void critical(const IStringRepresentable& obj);

  // With source_location
  static void trace(const std::source_location& loc, const IStringRepresentable& obj);
  static void debug(const std::source_location& loc, const IStringRepresentable& obj);
  static void info(const std::source_location& loc, const IStringRepresentable& obj);
  static void warning(const std::source_location& loc, const IStringRepresentable& obj);
  static void error(const std::source_location& loc, const IStringRepresentable& obj);
  static void critical(const std::source_location& loc, const IStringRepresentable& obj);

  // Raw pointer (null-safe)
  static void trace(const IStringRepresentable* obj);
  static void debug(const IStringRepresentable* obj);
  static void info(const IStringRepresentable* obj);
  static void warning(const IStringRepresentable* obj);
  static void error(const IStringRepresentable* obj);
  static void critical(const IStringRepresentable* obj);

  // Smart pointers (null-safe)
  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void trace(const std::shared_ptr<T>& p) {
    trace(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void debug(const std::shared_ptr<T>& p) {
    debug(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void info(const std::shared_ptr<T>& p) {
    info(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void warning(const std::shared_ptr<T>& p) {
    warning(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void error(const std::shared_ptr<T>& p) {
    error(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void critical(const std::shared_ptr<T>& p) {
    critical(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void trace(const std::unique_ptr<T>& p) {
    trace(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void debug(const std::unique_ptr<T>& p) {
    debug(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void info(const std::unique_ptr<T>& p) {
    info(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void warning(const std::unique_ptr<T>& p) {
    warning(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void error(const std::unique_ptr<T>& p) {
    error(p.get());
  }

  template <class T>
    requires std::derived_from<T, IStringRepresentable>
  static void critical(const std::unique_ptr<T>& p) {
    critical(p.get());
  }

  static void setLevel(Level level);
  static Level getLevel();

private:
  static inline std::shared_ptr<spdlog::logger> logger = nullptr;

  static spdlog::logger& backend();
  static constexpr spdlog::level::level_enum toSpdlogLevel(Level level);
  static constexpr Level fromSpdlogLevel(spdlog::level::level_enum level);
  static std::string formatRepresentable(const IStringRepresentable& obj);
};

#pragma region Impl

template <typename... Args>
void Logger::trace(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().trace(fmtStr, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::debug(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().debug(fmtStr, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::info(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().info(fmtStr, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::warning(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().warn(fmtStr, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::error(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().error(fmtStr, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::critical(fmt::format_string<Args...> fmtStr, Args&&... args) {
  backend().critical(fmtStr, std::forward<Args>(args)...);
}

// Source location overloads
template <typename... Args>
void Logger::trace(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().trace("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

template <typename... Args>
void Logger::debug(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().debug("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

template <typename... Args>
void Logger::info(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().info("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

template <typename... Args>
void Logger::warning(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().warn("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

template <typename... Args>
void Logger::error(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().error("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

template <typename... Args>
void Logger::critical(const std::source_location& loc, fmt::format_string<Args...> fmtStr, Args&&... args) {
  const auto msg = fmt::format(fmtStr, std::forward<Args>(args)...);
  backend().critical("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

constexpr spdlog::level::level_enum Logger::toSpdlogLevel(const Level level) {  // NOLINT(*-convert-member-functions-to-static)
  switch (level) {
    case Level::Trace:
      return spdlog::level::trace;
    case Level::Debug:
      return spdlog::level::debug;
    case Level::Info:
      return spdlog::level::info;
    case Level::Warning:
      return spdlog::level::warn;
    case Level::Error:
      return spdlog::level::err;
    case Level::Critical:
      return spdlog::level::critical;
    case Level::Off:
      return spdlog::level::off;
  }
  return spdlog::level::off;
}

constexpr Logger::Level Logger::fromSpdlogLevel(const spdlog::level::level_enum level) {  // NOLINT(*-convert-member-functions-to-static)
  switch (level) {
    case spdlog::level::trace:
      return Level::Trace;
    case spdlog::level::debug:
      return Level::Debug;
    case spdlog::level::info:
      return Level::Info;
    case spdlog::level::warn:
      return Level::Warning;
    case spdlog::level::err:
      return Level::Error;
    case spdlog::level::critical:
      return Level::Critical;
    case spdlog::level::off:  // NOLINT(*-branch-clone)
      return Level::Off;
    default:
      return Level::Off;
  }
}

#pragma endregion Impl
}  // namespace tlr
