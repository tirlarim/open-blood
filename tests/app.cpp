#include "pch.h"

#include "App.hpp"

#include <gtest/gtest.h>

namespace bloody_a70 {
namespace {

TEST(App, ShowsHelp) {
  char program[] = "bloody-a70";
  char help[] = "--help";
  char* argv[] = {program, help, nullptr};
  EXPECT_EQ(App{}.run(2, argv), 0);
}

TEST(App, RejectsUnknownCommand) {
  char program[] = "bloody-a70";
  char unknown[] = "unknown";
  char* argv[] = {program, unknown, nullptr};
  EXPECT_EQ(App{}.run(2, argv), 2);
}

TEST(App, ScansDeviceStatus) {
  char program[] = "bloody-a70";
  char status[] = "status";
  char* argv[] = {program, status, nullptr};
  EXPECT_EQ(App{}.run(2, argv), 0);
}

}  // namespace
}  // namespace bloody_a70
