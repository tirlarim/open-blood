#include "logger/Logger.hpp"
#include <algorithm>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <vector>
#include <spdlog/async.h>
#include <spdlog/async_logger.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <traitify/TypeNameable.hpp>

using namespace tlr;

namespace {
std::string_view safe_file(const char* p) {
  return p ? p : "<unknown>";
}

std::string_view safe_func(const char* p) {
  return p ? p : "<unknown>";
}

spdlog::async_overflow_policy to_spdlog_overflow_policy(const LoggerOverflowPolicy policy) {
  switch (policy) {
    case LoggerOverflowPolicy::Block:
      return spdlog::async_overflow_policy::block;
    case LoggerOverflowPolicy::OverrunOldest:
      return spdlog::async_overflow_policy::overrun_oldest;
  }
  return spdlog::async_overflow_policy::block;
}

std::string expandLogFilePattern(const std::string_view pattern) {
  if (pattern.empty()) {
    throw std::invalid_argument("Logger log file pattern must not be empty.");
  }

  const auto t = std::time(nullptr);
  std::tm localTime{};
#if defined(_WIN32)
  localtime_s(&localTime, &t);
#else
  localtime_r(&t, &localTime);
#endif

  std::string formatted(std::max<std::size_t>(pattern.size() + 1, 128), '\0');
  while (true) {
    if (const size_t written = std::strftime(formatted.data(), formatted.size(), pattern.data(), &localTime); written != 0) {
      formatted.resize(written);
      return formatted;
    }

    if (formatted.size() >= 32768) {
      throw std::runtime_error(fmt::format("Logger log file pattern is too long: '{}'", pattern));
    }
    formatted.resize(formatted.size() * 2);
  }
}

inline std::once_flag init_flag{};

std::shared_ptr<spdlog::logger> makeConfiguredLogger(const std::string& logFilePattern, const LoggerMode& mode) {
  const std::string logFilename = expandLogFilePattern(logFilePattern);
  if (const std::filesystem::path logPath{logFilename}; !logPath.parent_path().empty()) {
    std::filesystem::create_directories(logPath.parent_path());
  }

  const auto fileSink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logFilename, true);
  const auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

  consoleSink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%P:%t] [%^%l%$] %v");
  fileSink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%P:%t] [%l] %v");

  std::vector<spdlog::sink_ptr> sinks{consoleSink, fileSink};

  if (const auto* asyncMode = std::get_if<LoggerAsyncMode>(&mode)) {
    if (asyncMode->queueSize == 0) [[unlikely]] {
      throw std::invalid_argument("Logger async queue size must be greater than 0.");
    }
    if (asyncMode->threadCount == 0) [[unlikely]] {
      throw std::invalid_argument("Logger async thread count must be greater than 0.");
    }

    spdlog::init_thread_pool(asyncMode->queueSize, asyncMode->threadCount);
    return std::make_shared<spdlog::async_logger>(
        "async_multi_sink", sinks.begin(), sinks.end(), spdlog::thread_pool(), to_spdlog_overflow_policy(asyncMode->overflowPolicy));
  }

  return std::make_shared<spdlog::logger>("sync_multi_sink", sinks.begin(), sinks.end());
}

std::shared_ptr<spdlog::logger> makeFallbackLogger() {
  try {
    return spdlog::stderr_color_mt("logger_fallback");
  } catch (const spdlog::spdlog_ex&) {
    if (auto existing = spdlog::get("logger_fallback")) {
      return existing;
    }
    auto sink = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    return std::make_shared<spdlog::logger>("logger_fallback", std::move(sink));
  }
}

std::shared_ptr<spdlog::logger> makeLoggerOrFallback(const std::string& logFilePattern, const LoggerMode& mode) {
  try {
    return makeConfiguredLogger(logFilePattern, mode);
  } catch (const std::exception&) {
    return makeFallbackLogger();
  }
}
}  // namespace

std::string Logger::formatRepresentable(const IStringRepresentable& obj) {
  // IStringRepresentable has a virtual dtor, so dynamic_cast is legal.
  if (const auto* tn = dynamic_cast<const TypeNameable*>(std::addressof(obj))) {
    return fmt::format("[{}] {}", tn->getTypeName(), obj.toString());
  }
  return obj.toString();
}

void Logger::init(const std::string& logFilePattern, const LoggerMode& mode) {
  std::call_once(init_flag, [&] { logger = makeLoggerOrFallback(logFilePattern, mode); });
}

void Logger::init(const LoggerMode& mode) {
  init("logs/%Y-%m-%d_%H-%M-%S.log", mode);
}

void Logger::trace(const std::string_view msg) {
  backend().trace(msg);
}

void Logger::debug(const std::string_view msg) {
  backend().debug(msg);
}

void Logger::info(const std::string_view msg) {
  backend().info(msg);
}

void Logger::warning(const std::string_view msg) {
  backend().warn(msg);
}

void Logger::error(const std::string_view msg) {
  backend().error(msg);
}

void Logger::critical(const std::string_view msg) {
  backend().critical(msg);
}

// Source location overloads
void Logger::trace(const std::source_location& loc, const std::string_view msg) {
  backend().trace("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::debug(const std::source_location& loc, const std::string_view msg) {
  backend().debug("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::info(const std::source_location& loc, const std::string_view msg) {
  backend().info("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::warning(const std::source_location& loc, const std::string_view msg) {
  backend().warn("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::error(const std::source_location& loc, const std::string_view msg) {
  backend().error("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::critical(const std::source_location& loc, const std::string_view msg) {
  backend().critical("[{}:{}:{}] {}", loc.file_name(), loc.line(), loc.function_name(), msg);
}

void Logger::setLevel(const Level level) {
  backend().set_level(toSpdlogLevel(level));
}

Logger::Level Logger::getLevel() {
  return fromSpdlogLevel(backend().level());
}

spdlog::logger& Logger::backend() {
  std::call_once(init_flag, [] { logger = makeLoggerOrFallback("logs/%Y-%m-%d_%H-%M-%S.log", LoggerSyncMode{}); });
  return *logger;
}

// ---- by reference ---------------------------------------------------

void Logger::trace(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().trace("{}", s);
}

void Logger::debug(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().debug("{}", s);
}

void Logger::info(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().info("{}", s);
}

void Logger::warning(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().warn("{}", s);
}

void Logger::error(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().error("{}", s);
}

void Logger::critical(const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().critical("{}", s);
}

// ---- with source_location -------------------------------------------

void Logger::trace(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().trace("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

void Logger::debug(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().debug("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

void Logger::info(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().info("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

void Logger::warning(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().warn("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

void Logger::error(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().error("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

void Logger::critical(const std::source_location& loc, const IStringRepresentable& obj) {
  const auto s = formatRepresentable(obj);
  backend().critical("[{}:{}:{}] {}", safe_file(loc.file_name()), loc.line(), safe_func(loc.function_name()), s);
}

// ---- pointer overloads (null-safe) ----------------------------------

void Logger::trace(const IStringRepresentable* obj) {
  if (!obj) {
    backend().trace("<null>");
    return;
  }
  trace(*obj);
}

void Logger::debug(const IStringRepresentable* obj) {
  if (!obj) {
    backend().debug("<null>");
    return;
  }
  debug(*obj);
}

void Logger::info(const IStringRepresentable* obj) {
  if (!obj) {
    backend().info("<null>");
    return;
  }
  info(*obj);
}

void Logger::warning(const IStringRepresentable* obj) {
  if (!obj) {
    backend().warn("<null>");
    return;
  }
  warning(*obj);
}

void Logger::error(const IStringRepresentable* obj) {
  if (!obj) {
    backend().error("<null>");
    return;
  }
  error(*obj);
}

void Logger::critical(const IStringRepresentable* obj) {
  if (!obj) {
    backend().critical("<null>");
    return;
  }
  critical(*obj);
}
