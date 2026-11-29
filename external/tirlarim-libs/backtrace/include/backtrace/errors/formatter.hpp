#pragma once
#include <fmt/format.h>
#include "utils/exceptionChain.hpp"

namespace fmt {
template <>
struct formatter<tlr::ExceptionChain> : formatter<std::string_view> {
  // parse() can be inherited from formatter<string_view> if you don't need custom flags

  auto format(const tlr::ExceptionChain& chain, format_context& ctx) const {
    auto out = ctx.out();

    for (size_t i = 0; i < chain.entries.size(); ++i) {
      const auto& entry = chain.entries.at(i);
      const auto indent = std::string(static_cast<size_t>(std::max(0, entry.depth)) * 2, ' ');

      // 1. Format Header (Type and Message)
      out = fmt::format_to(out, "{}{}: {}\n", indent, entry.typeName, entry.message);

      // 2. Format Stacktrace
      if (entry.hasStacktrace) {
        out = fmt::format_to(out, "{}stack:\n", indent);
        if (entry.frames.empty()) {
          out = fmt::format_to(out, "{}  <empty stacktrace>\n", indent);
        } else {
          // You can calculate indexWidth here just like in your print method
          for (const auto& frame : entry.frames) {
            if (!frame.sourceFile.empty() && frame.sourceLine != 0) {
              out = fmt::format_to(out, "{}  #{:02} {} [{}:{}]\n",
                                   indent, frame.index, frame.symbol, frame.sourceFile, frame.sourceLine);
            } else {
              out = fmt::format_to(out, "{}  #{:02} {} [addr={}]\n",
                                   indent, frame.index, frame.symbol, frame.address);
            }
          }
        }
      }

      // 3. Format Causality/Nesting
      if (i + 1 < chain.entries.size()) {
        out = fmt::format_to(out, "{}caused by:\n", indent);
      }

      if (entry.hasNonStdNestedException) {
        const auto nestedIndent = std::string(static_cast<size_t>(std::max(0, entry.depth + 1)) * 2, ' ');
        out = fmt::format_to(out, "{}<non-std nested exception>\n", nestedIndent);
      }
    }

    return out;
  }
};
} // namespace fmt
