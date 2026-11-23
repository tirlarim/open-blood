#include "pch.h"
#include "App.hpp"
#include <gtest/gtest.h>

namespace ob {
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

TEST(App, BackupRequiresDestination) {
  const std::array argv{"bloody-a70", "backup"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRejectsExistingDestination) {
  const std::array argv{"bloody-a70", "backup", "."};
  EXPECT_THROW(App{}.run(static_cast<i32>(argv.size()), argv.data()), TracedBaseError);
}

}  // namespace
}  // namespace ob
