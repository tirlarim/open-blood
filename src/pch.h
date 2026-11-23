#pragma once

// C headers
// C & C++ headers
#include <types/types.h>

#ifdef __cplusplus
// Standard Library
#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <ranges>
#include <set>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Namespaces
namespace tlr {
namespace fs = std::filesystem;
}

using namespace tlr;

// Project-wide utilities (frequently used headers)
#include <logger/Logger.hpp>
#include <traitify/TypeNameable.hpp>
#include <traitify/Identifiable.hpp>
#include <traitify/IStringRepresentable.hpp>
#include <backtrace/errors/TracedBaseError.hpp>
#include <backtrace/common.hpp>
#include <fmt/core.h>
#include <fmt/compile.h>

// Third-party libraries (commonly used, heavy ones)
#define LOC std::source_location::current()  // Dangerous shortcut. Maybe rework it in the future.
#endif
