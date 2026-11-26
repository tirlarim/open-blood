module;

#include <unistd.h>

export module ob:platform.posix.FileDescriptor;

import std;
import foundation;

export namespace ob {

class FileDescriptor : private NonCopyable {
public:
  explicit FileDescriptor(i32 fd) : fd_(fd) {}

  ~FileDescriptor() {
    if (fd_ >= 0) {
      ::close(fd_);
    }
  }

  [[nodiscard]] i32 get() const { return fd_; }

  i32 close() { return ::close(std::exchange(fd_, -1)); }

private:
  i32 fd_;
};

}  // namespace ob
