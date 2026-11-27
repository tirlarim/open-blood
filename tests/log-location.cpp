#include <cstdlib>
#include <fmt/format.h>
#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

class TemporaryDirectory {
public:
  TemporaryDirectory()
      // CTest runs each test in its own process, possibly in parallel.
      : path_(fs::temp_directory_path() /
              fmt::format("open-blood-logs-{}", ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
    fs::remove_all(path_);
    fs::create_directories(path_);
  }

  ~TemporaryDirectory() {
    std::error_code ignored;
    fs::remove_all(path_, ignored);
  }

  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

  [[nodiscard]] const fs::path& path() const { return path_; }

private:
  fs::path path_;
};

void touch(const fs::path& path) {
  std::ofstream{path} << "log\n";
}

TEST(LogLocation, KeepsTheNewestLogsOfTheProgram) {
  const TemporaryDirectory directory;
  for (const auto* name :
       {"bloody-2026-11-24_10-00-00-1.log",
        "bloody-2026-11-25_10-00-00-2.log",
        "bloody-2026-11-26_09-00-00-3.log",
        "bloody-2026-11-26_10-00-00-4.log",
        "OpenBloodCore-2026-11-20_10-00-00-5.log",
        "bloody-notes.txt"}) {
    touch(directory.path() / name);
  }

  pruneLogFiles(directory.path(), "bloody", 2);

  EXPECT_FALSE(fs::exists(directory.path() / "bloody-2026-11-24_10-00-00-1.log"));
  EXPECT_FALSE(fs::exists(directory.path() / "bloody-2026-11-25_10-00-00-2.log"));
  EXPECT_TRUE(fs::exists(directory.path() / "bloody-2026-11-26_09-00-00-3.log"));
  EXPECT_TRUE(fs::exists(directory.path() / "bloody-2026-11-26_10-00-00-4.log"));
  EXPECT_TRUE(fs::exists(directory.path() / "OpenBloodCore-2026-11-20_10-00-00-5.log"));
  EXPECT_TRUE(fs::exists(directory.path() / "bloody-notes.txt"));
}

TEST(LogLocation, PrunesOnlyFilesWithTheGivenExtension) {
  const TemporaryDirectory directory;
  for (const auto* name :
       {"bloody-2026-11-24_10-00-00Z-1-1.hidtrace", "bloody-2026-11-25_10-00-00Z-2-1.hidtrace", "bloody-2026-11-24_10-00-00-1.log"}) {
    touch(directory.path() / name);
  }

  pruneLogFiles(directory.path(), "bloody", 1, ".hidtrace");

  EXPECT_FALSE(fs::exists(directory.path() / "bloody-2026-11-24_10-00-00Z-1-1.hidtrace"));
  EXPECT_TRUE(fs::exists(directory.path() / "bloody-2026-11-25_10-00-00Z-2-1.hidtrace"));
  EXPECT_TRUE(fs::exists(directory.path() / "bloody-2026-11-24_10-00-00-1.log"));
}

TEST(LogLocation, IgnoresAMissingDirectory) {
  const TemporaryDirectory directory;
  pruneLogFiles(directory.path() / "missing", "bloody", 0);
  EXPECT_FALSE(fs::exists(directory.path() / "missing"));
}

#if defined(__APPLE__)
TEST(LogLocation, UsesTheUserLibraryLogsFolderOnMacOS) {
  const std::string previous = std::getenv("HOME") ? std::getenv("HOME") : "";
  ASSERT_EQ(setenv("HOME", "/Users/example", 1), 0);
  EXPECT_EQ(userLogDirectory(), fs::path("/Users/example/Library/Logs/OpenBlood"));
  ASSERT_EQ(setenv("HOME", previous.c_str(), 1), 0);
}
#endif

}  // namespace
}  // namespace ob
