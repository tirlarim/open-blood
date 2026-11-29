// Identifiable.hpp
// ReSharper disable CppClassCanBeFinal
#pragma once
#include <stduuid/uuid.h>

namespace tlr {
class Identifiable {
public:
  Identifiable();

  virtual ~Identifiable();

  virtual uuids::uuid getUUID() const noexcept final;

private:
  uuids::uuid uuid;
};
}  // namespace tlr
