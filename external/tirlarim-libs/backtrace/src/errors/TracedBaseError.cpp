#include "backtrace/errors/TracedBaseError.hpp"

#include <sstream>
#include <utility>

namespace tlr {
TracedBaseError::TracedBaseError(const TracedBaseError&) = default;
TracedBaseError& TracedBaseError::operator=(const TracedBaseError&) = default;
TracedBaseError::TracedBaseError(TracedBaseError&&) noexcept = default;
TracedBaseError& TracedBaseError::operator=(TracedBaseError&&) noexcept = default;
TracedBaseError::~TracedBaseError() = default;

const char* TracedBaseError::what() const noexcept {
  return message_.c_str();
}

const std::string& TracedBaseError::message() const noexcept {
  return message_;
}

const backtrace_t& TracedBaseError::stacktrace() const noexcept {
  return stack_;
}

std::string TracedBaseError::stacktrace_string() const {
  std::ostringstream oss;
  oss << stack_;
  return oss.str();
}

TracedBaseError::TracedBaseError(std::string message) : message_(std::move(message)), stack_(backtrace_t{}) {}

TracedBaseError::TracedBaseError(std::string message, backtrace_t st)
    : message_(std::move(message)), stack_(std::move(st)) {}
}  // namespace tlr
