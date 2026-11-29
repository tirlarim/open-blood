#pragma once
#include <boost/stacktrace/stacktrace.hpp>
#include <fmt/format.h>
#include <exception>
#include <string>
#include <type_traits>
#include <utility>
#include <traitify/Obj.hpp>

namespace tlr {
using backtrace_t = boost::stacktrace::stacktrace;

class TracedBaseError : public Obj, public std::exception {
public:
  TracedBaseError(const TracedBaseError&);
  TracedBaseError& operator=(const TracedBaseError&);
  TracedBaseError(TracedBaseError&&) noexcept;
  TracedBaseError& operator=(TracedBaseError&&) noexcept;

  ~TracedBaseError() override;

  [[nodiscard]] const char* what() const noexcept override;

  [[nodiscard]] const std::string& message() const noexcept;
  [[nodiscard]] const backtrace_t& stacktrace() const noexcept;

  [[nodiscard]] std::string stacktrace_string() const;

protected:
  explicit TracedBaseError(std::string message);
  TracedBaseError(std::string message, backtrace_t st);

  template <typename... Args>
  explicit TracedBaseError(fmt::format_string<Args...> formatStr, Args&&... args)
      : TracedBaseError(fmt::format(formatStr, std::forward<Args>(args)...)) {}

private:
  std::string message_;
  backtrace_t stack_;
};

class ContextErrorDemo : public TracedBaseError { // demo
public:
  explicit ContextErrorDemo(std::string context) : TracedBaseError(std::move(context)) {}

  template <typename... Args>
  explicit ContextErrorDemo(fmt::format_string<Args...> formatStr, Args&&... args)
      : TracedBaseError(formatStr, std::forward<Args>(args)...) {}
};
}  // namespace tlr
