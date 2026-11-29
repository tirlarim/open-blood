#include "random/RandomCheckerCryptographic.hpp"
#include <types/types.h>

using namespace tlr;

bool RandomCheckerCryptographic::checkProbability(const float probability) {
  constexpr u32 precision = 1000000;
  const auto threshold = static_cast<u32>(probability * precision);
  return (rd() % precision) < threshold;
}

bool RandomCheckerCryptographic::checkOneIn(const u32 n) {
  if (n == 0) return false;
  return (rd() % n) == 0;
}

bool RandomCheckerCryptographic::check() {
  return (rd() % 2) == 0;
}
