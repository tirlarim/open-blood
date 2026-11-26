module;

#include <CoreFoundation/CoreFoundation.h>

export module ob:platform.macos.CFPtr;

import std;
import foundation;

export namespace ob {

template <typename T> // very bad but better than nothing.
concept isCFRef = std::is_pointer_v<T> && std::convertible_to<T, CFTypeRef>;

struct CFReleaseRef {
  void operator()(CFTypeRef ref) const noexcept { CFRelease(ref); }
};

// Owns a retained Core Foundation reference.
template <typename Ref> requires isCFRef<Ref>
using CFPtr = std::unique_ptr<std::remove_pointer_t<Ref>, CFReleaseRef>;

}  // namespace ob
