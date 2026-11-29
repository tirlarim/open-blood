#include "traitify/Obj.hpp"
#include <format>

namespace tlr {
Obj::~Obj() = default;

std::string Obj::toString() const {
  return std::format("{}@{:p}", getTypeName(), static_cast<const void*>(this));
}
}  // namespace tlr
