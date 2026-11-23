#pragma once

#include <IOKit/IOKitLib.h>

namespace ob {

class RegistryObject {
public:
  explicit RegistryObject(io_object_t object) : object_(object) {}

  ~RegistryObject() {
    if (object_ != IO_OBJECT_NULL) {
      IOObjectRelease(object_);
    }
  }

  RegistryObject(const RegistryObject&) = delete;
  RegistryObject& operator=(const RegistryObject&) = delete;

  [[nodiscard]] io_object_t get() const { return object_; }

private:
  io_object_t object_;
};

}  // namespace ob
