export module ob:platform.macos.DeviceLock;

import std;
import foundation;
import :platform.posix.FileDescriptor;

export namespace ob {

class DeviceLock : private NonCopyable {
public:
  DeviceLock();
  ~DeviceLock();

private:
  FileDescriptor userLock_;
  FileDescriptor machineLock_;
};

}  // namespace ob
