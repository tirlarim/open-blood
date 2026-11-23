#include "pch.h"

#include "App.hpp"

#include <gtest/gtest.h>

namespace bloody_a70 {
namespace {

TEST(App, ShowsHelp) {
  const std::array argv{"bloody-a70", "--help"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

TEST(App, RejectsUnknownCommand) {
  const std::array argv{"bloody-a70", "unknown"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, ScansDeviceStatus) {
  const std::array argv{"bloody-a70", "status"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

}  // namespace
}  // namespace bloody_a70
