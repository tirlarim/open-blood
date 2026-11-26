export module ob:platform.windows.DeviceLock;

import std;
import foundation;

export namespace ob {

// Serializes HID exchanges across OpenBlood processes of all users on this machine.
class DeviceLock : private NonCopyable {
public:
  DeviceLock();
  ~DeviceLock();

private:
  // A Windows HANDLE to the locked file, or null for a nested lock.
  void* file_;
};

}  // namespace ob
