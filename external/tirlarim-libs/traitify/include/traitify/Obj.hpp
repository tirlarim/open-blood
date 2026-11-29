#pragma once
#include <string>
#include <traitify/IStringRepresentable.hpp>
#include <traitify/TypeNameable.hpp>

namespace tlr {
class Obj : public IStringRepresentable, public TypeNameable {
public:
  ~Obj() override;
  std::string toString() const override;
};
}  // namespace tlr
