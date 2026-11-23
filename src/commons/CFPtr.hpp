#pragma once

#include <CoreFoundation/CoreFoundation.h>
#include <memory>
#include <type_traits>

namespace ob {

struct CFReleaseRef {
  void operator()(CFTypeRef ref) const noexcept { CFRelease(ref); }
};

// Owns a retained Core Foundation reference.
template <typename Ref>
using CFPtr = std::unique_ptr<std::remove_pointer_t<Ref>, CFReleaseRef>;

}  // namespace ob
