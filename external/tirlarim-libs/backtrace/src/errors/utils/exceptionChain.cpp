#include "backtrace/errors/utils/exceptionChain.hpp"
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <typeinfo>
#include "backtrace/errors/TracedBaseError.hpp"

namespace tlr {
namespace {
std::string normalizeTypeName(const std::string& typeName) {
  constexpr std::string_view nestedPrefix = "std::__nested<";
  constexpr std::string_view nestedPrefixLibCpp = "std::__1::__nested<";

  std::string prefix;
  if (typeName.starts_with(nestedPrefix)) {
    prefix = nestedPrefix;
  } else if (typeName.starts_with(nestedPrefixLibCpp)) {
    prefix = nestedPrefixLibCpp;
  }

  if (!prefix.empty() && typeName.ends_with('>')) {
    return typeName.substr(prefix.size(), typeName.size() - prefix.size() - 1);
  }

  return typeName;
}

usize decimalDigits(usize value) {
  usize count = 0;
  if (value == 0) return 1;
  for (; value > 0; value /= 10) {
    ++count;
  }
  return count;
}

ExceptionChainEntry createEntry(const std::exception& e, const i32 depth) {
  const auto* tracedError = dynamic_cast<const TracedBaseError*>(&e);
  ExceptionChainEntry entry;
  entry.depth = depth;
  entry.message = e.what();

  if (tracedError != nullptr) {
    entry.typeName = normalizeTypeName(tracedError->getTypeName());
    entry.hasStacktrace = true;

    const auto& frames = tracedError->stacktrace().as_vector();
    entry.frames.reserve(frames.size());
    for (usize index = 0; index < frames.size(); ++index) {
      const auto& frame = frames.at(index);
      auto symbol = frame.name().empty() ? std::string("<unknown>") : frame.name();
      entry.frames.push_back(ExceptionChainFrame{
          .index = index,
          .symbol = std::move(symbol),
          .sourceFile = frame.source_file(),
          .sourceLine = frame.source_line(),
          .address = fmt::format("{}", frame.address()),
      });
    }
  } else {
    entry.typeName = typeid(e).name();
  }

  return entry;
}

void getExceptionChainImpl(const std::exception& e, const i32 depth, ExceptionChain& chain) {
  chain.entries.push_back(createEntry(e, depth));

  try {
    std::rethrow_if_nested(e);
  } catch (const std::exception& nested) {
    getExceptionChainImpl(nested, depth + 1, chain);
  } catch (...) {
    chain.entries.back().hasNonStdNestedException = true;
  }
}
}  // namespace

ExceptionChain getExceptionChain(const std::exception& e) {
  ExceptionChain chain;
  getExceptionChainImpl(e, 0, chain);
  return chain;
}

void ExceptionChain::print(std::FILE* output) const {
  for (usize i = 0; i < entries.size(); ++i) {
    const auto& [                 //
        depth,                    //
        typeName,                 //
        message,                  //
        hasStacktrace,            //
        frames,                   //
        hasNonStdNestedException  //
    ] = entries.at(i);
    const auto indentWidth = static_cast<usize>(std::max(0, depth)) * 2u;
    const auto indent = std::string(indentWidth, ' ');

    fmt::println(output, "{}{}: {}", indent, typeName, message);

    if (hasStacktrace) {
      fmt::println(output, "{}stack:", indent);

      if (frames.empty()) {
        fmt::println(output, "{}  <empty stacktrace>", indent);
      } else {
        const auto indexWidth = std::max(1uz, decimalDigits(frames.size() - 1u));

        for (const auto& [index, symbol, sourceFile, sourceLine, address] : frames) {
          if (!sourceFile.empty() && sourceLine != 0) {
            fmt::println(output, "{}  #{:0{}} {} [{}:{}]", indent, index, indexWidth, symbol, sourceFile,
                         sourceLine);
          } else {
            fmt::println(output, "{}  #{:0{}} {} [addr={}]", indent, index, indexWidth, symbol, address);
          }
        }
      }
    }

    if (i + 1 < entries.size()) {
      fmt::println(output, "{}caused by:", indent);
    }

    if (hasNonStdNestedException) {
      const auto nestedIndentWidth = static_cast<usize>(std::max(0, depth + 1)) * 2u;
      const auto nestedIndent = std::string(nestedIndentWidth, ' ');
      fmt::println(output, "{}<non-std nested exception>", nestedIndent);
    }
  }
}

void printExceptionChain(const std::exception& e, std::FILE* output) {
  getExceptionChain(e).print(output);
}
}  // namespace tlr
