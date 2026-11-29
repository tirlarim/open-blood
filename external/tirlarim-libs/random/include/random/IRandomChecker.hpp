#pragma once
#include <types/types.h>

namespace tlr {
class IRandomChecker {
public:
  virtual ~IRandomChecker() = default;

  // Returns true with the given probability (e.g., 0.25 means 25% chance)
  virtual bool checkProbability(float probability) = 0;

  // Returns true with a 1-in-N chance (e.g., 1-in-10)
  virtual bool checkOneIn(u32 n) = 0;

  // Returns true or false with 50% probability
  virtual bool check() = 0;
};
}  // namespace tlr
