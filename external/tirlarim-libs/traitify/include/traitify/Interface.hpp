#pragma once

namespace tlr {
class Interface {
protected:
  constexpr Interface() noexcept = default;
  constexpr Interface(const Interface&) noexcept = default;
  constexpr Interface(Interface&&) noexcept = default;

  Interface& operator=(const Interface&) noexcept = default;
  Interface& operator=(Interface&&) noexcept = default;

public:
  virtual ~Interface() noexcept = default;
};
}  // namespace tlr
