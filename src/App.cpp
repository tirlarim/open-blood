#include "pch.h"

#include "App.hpp"

i32 App::run(const std::span<const std::string_view> args) {
  fmt::println("Hello, world!");
  return 0;
}
