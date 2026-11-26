#pragma once

// The plain C++ boundary between the Objective-C++ service and the engine modules.
// The engine handles the JSON protocol in ob:core.application.ServiceRequests.

#include <functional>
#include <string>
#include <string_view>

namespace ob::xpc {

// Starts the shared logger for the XPC service.
void initServiceLogging();

[[nodiscard]] std::string handleRequest(std::string_view bytes, const std::function<bool()>& cancelled);

}  // namespace ob::xpc
