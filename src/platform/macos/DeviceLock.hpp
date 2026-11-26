#pragma once

#include "platform/posix/FileDescriptor.hpp"

namespace ob {

class DeviceLock : private NonCopyable {
public:
  DeviceLock();
  ~DeviceLock();

private:
  FileDescriptor userLock_;
  FileDescriptor machineLock_;
};

}  // namespace ob
