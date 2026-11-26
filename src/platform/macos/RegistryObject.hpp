#pragma once

#include <IOKit/IOKitLib.h>
#include <traitify/copy_move/NonCopyable.hpp>

namespace ob {

class RegistryObject : private NonCopyable {
public:
  explicit RegistryObject(io_object_t object) : object_(object) {}

  ~RegistryObject() {
    if (object_ != IO_OBJECT_NULL) {
      IOObjectRelease(object_);
    }
  }

  [[nodiscard]] io_object_t get() const { return object_; }

private:
  io_object_t object_;
};

}  // namespace ob
