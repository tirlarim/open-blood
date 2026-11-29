#include "random/RandomCheckerFast.hpp"
#include <chrono>
#include <types/types.h>

using namespace tlr;

RandomCheckerFast::RandomCheckerFast()  //
    : rng(static_cast<u32>(std::chrono::steady_clock::now().time_since_epoch().count())), distFloat(0.0f, 1.0f) {}

bool RandomCheckerFast::checkProbability(const float probability) noexcept {
  return distFloat(rng) < probability;
}

bool RandomCheckerFast::checkOneIn(const u32 n) noexcept {
  if (n == 0)
    return false;
  std::uniform_int_distribution<u32> dist(1, n);
  return dist(rng) == 1;
}

bool RandomCheckerFast::check() noexcept {
  return checkProbability(0.5f);
}
