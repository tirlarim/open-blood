#pragma once

#include "pch.h"

class App : public Obj {
public:
  i32 run(std::span<const std::string_view> args);
};
