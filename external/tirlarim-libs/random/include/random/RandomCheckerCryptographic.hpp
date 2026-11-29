#pragma once
#include "random/IRandomChecker.hpp"
#include <random>
#include <types/types.h>

namespace tlr {
class RandomCheckerCryptographic final : public IRandomChecker {
public:
  bool checkProbability(float probability) override;
  bool checkOneIn(u32 n) override;
  bool check() override;

private:
  std::random_device rd;
};
}  // namespace tlr
