#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace ob::xpc {

[[nodiscard]] std::string handleRequest(std::string_view bytes, const std::function<bool()>& cancelled);

}  // namespace ob::xpc
