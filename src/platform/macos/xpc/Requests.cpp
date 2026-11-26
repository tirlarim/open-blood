#include "Requests.hpp"
#include <CoreGraphics/CoreGraphics.h>

import std;
import foundation;
import ob;

namespace ob::xpc {

void initServiceLogging() {
  initLogging("OpenBloodCore");
}

std::string handleRequest(const std::string_view bytes, const std::function<bool()>& cancelled) {
  return handleServiceRequest(bytes, {.cancelled = cancelled, .inputAccessGranted = [] { return CGPreflightListenEventAccess(); }});
}

}  // namespace ob::xpc
