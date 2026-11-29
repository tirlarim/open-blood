#pragma once
#include <cstddef>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>
#include <types/types.h>

namespace tlr {
struct ExceptionChainFrame {
  usize index{};
  std::string symbol{};
  std::string sourceFile{};
  usize sourceLine{};
  std::string address{};
};

struct ExceptionChainEntry {
  i32 depth{};
  std::string typeName{};
  std::string message{};
  bool hasStacktrace{};
  std::vector<ExceptionChainFrame> frames{};
  bool hasNonStdNestedException{};
};

struct ExceptionChain {
  std::vector<ExceptionChainEntry> entries{};

  void print(std::FILE* output = stderr) const;
};

[[nodiscard]] ExceptionChain getExceptionChain(const std::exception& e);

void printExceptionChain(const std::exception& e, std::FILE* output = stderr);
}  // namespace tlr
