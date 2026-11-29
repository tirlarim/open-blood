#pragma once
#include <string>

namespace tlr {
class IStringRepresentable {
public:
  virtual ~IStringRepresentable() noexcept = default;

  virtual std::string toString() const = 0;
};
}  // namespace tlr
