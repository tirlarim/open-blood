#include "pch.h"
#include "App.hpp"
#include "cli/CommandLine.hpp"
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

TEST(CommandLine, ParsesButtonSlots) {
  const std::array argv{"bloody-a70", "button-slots"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  EXPECT_TRUE(std::holds_alternative<ButtonSlotsCommand>(command));
}

TEST(CommandLine, ParsesCpiProfile) {
  const std::array argv{"bloody-a70", "cpi-profile"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiProfileCommand>(command));
  EXPECT_FALSE(std::get<CpiProfileCommand>(command).showRaw);
}

TEST(CommandLine, ParsesRawCpiProfile) {
  const std::array argv{"bloody-a70", "raw", "cpi-profile"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiProfileCommand>(command));
  EXPECT_TRUE(std::get<CpiProfileCommand>(command).showRaw);
}

TEST(CommandLine, RawRequiresSubcommand) {
  const std::array argv{"bloody-a70", "raw"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRequiresDestination) {
  const std::array argv{"bloody-a70", "backup"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRejectsExistingDestination) {
  const std::array argv{"bloody-a70", "backup", "."};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRequiresParentDirectory) {
  const std::array argv{"bloody-a70", "backup", "/dev/null/backup.bin"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

}  // namespace
}  // namespace ob
