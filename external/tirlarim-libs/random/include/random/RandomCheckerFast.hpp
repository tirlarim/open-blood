#pragma once
#include "random/IRandomChecker.hpp"
#include <random>
#include <types/types.h>

namespace tlr {
class RandomCheckerFast final : public IRandomChecker {
public:
  RandomCheckerFast();

  bool checkProbability(float probability) noexcept override;
  bool checkOneIn(u32 n) noexcept override;
  bool check() noexcept override;

private:
  std::mt19937 rng;
  std::uniform_real_distribution<float> distFloat;
};
}  // namespace tlr
