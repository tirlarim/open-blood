#include <fmt/format.h>
#include <gtest/gtest.h>

import std;
import foundation;
import ob;
import ob.cli;

namespace ob {
namespace {

std::vector<std::byte> bytes(const std::initializer_list<u8> values) {
  std::vector<std::byte> result;
  for (const auto value : values) {
    result.push_back(static_cast<std::byte>(value));
  }
  return result;
}

HidReport report(const std::initializer_list<u8> values) {
  HidReport result{};
  std::ranges::copy(bytes(values), result.begin());
  return result;
}

class TraceDirectory {
public:
  TraceDirectory()
      : path_(fs::temp_directory_path() /
              fmt::format("open-blood-traces-{}", ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
    fs::remove_all(path_);
  }

  ~TraceDirectory() {
    std::error_code ignored;
    fs::remove_all(path_, ignored);
  }

  TraceDirectory(const TraceDirectory&) = delete;
  TraceDirectory& operator=(const TraceDirectory&) = delete;

  [[nodiscard]] const fs::path& path() const { return path_; }

private:
  fs::path path_;
};

TEST(HidTrace, KeepsTheNewestRecordsInOrder) {
  HidTrace trace(3);
  for (u8 value = 1; value <= 5; ++value) {
    trace.record(HidTraceKind::featureSent, bytes({7, value}));
  }
  const auto snapshot = trace.snapshot("test");
  EXPECT_EQ(snapshot.dropped, 2u);
  ASSERT_EQ(snapshot.records.size(), 3u);
  EXPECT_EQ(snapshot.records[0].sequence, 3u);
  EXPECT_EQ(snapshot.records[0].data[1], std::byte{3});
  EXPECT_EQ(snapshot.records[2].sequence, 5u);
  EXPECT_EQ(snapshot.records[2].data[1], std::byte{5});
}

TEST(HidTrace, TruncatesLongRecordsAndKeepsTheirSize) {
  HidTrace trace(2);
  const std::vector<std::byte> longReport(80, std::byte{0xab});
  trace.record(HidTraceKind::inputReceived, longReport, 80);
  trace.note("Reading the CPI profile");
  const auto snapshot = trace.snapshot("test");
  EXPECT_EQ(snapshot.records[0].size, kHidTraceDataSize);
  EXPECT_EQ(snapshot.records[0].detail, 80);
  EXPECT_EQ(snapshot.records[1].text(), "Reading the CPI profile");
}

TEST(HidTrace, EncodesAndDecodesTheFile) {
  HidTrace trace(8);
  trace.note("Reading the CPI profile");
  trace.record(HidTraceKind::featureSent, report({7, 6}), kReportSize);
  trace.record(HidTraceKind::inputTimedOut, {}, 500);
  auto original = trace.snapshot("no live status report");
  original.program = "bloody";
  const auto decoded = decodeHidTrace(encodeHidTrace(original));
  EXPECT_EQ(decoded.program, "bloody");
  EXPECT_EQ(decoded.reason, "no live status report");
  EXPECT_EQ(decoded.savedMicroseconds, original.savedMicroseconds);
  ASSERT_EQ(decoded.records.size(), 3u);
  for (usize index = 0; index < decoded.records.size(); ++index) {
    EXPECT_EQ(decoded.records[index].microseconds, original.records[index].microseconds);
    EXPECT_EQ(decoded.records[index].sequence, original.records[index].sequence);
    EXPECT_EQ(decoded.records[index].kind, original.records[index].kind);
    EXPECT_EQ(decoded.records[index].detail, original.records[index].detail);
    EXPECT_TRUE(std::ranges::equal(decoded.records[index].bytes(), original.records[index].bytes()));
  }
}

TEST(HidTrace, RejectsOtherAndTruncatedFiles) {
  EXPECT_THROW(static_cast<void>(decodeHidTrace(bytes({'n', 'o', 't', ' ', 'a', ' ', 't', 'r', 1, 0}))), HidTraceError);
  HidTrace trace(2);
  trace.record(HidTraceKind::featureSent, report({7, 2}));
  auto encoded = encodeHidTrace(trace.snapshot("test"));
  encoded.pop_back();
  EXPECT_THROW(static_cast<void>(decodeHidTrace(encoded)), HidTraceError);
}

TEST(HidTrace, PrintsRequestNamesAndTrimsPadding) {
  HidTrace trace(8);
  trace.note("Reading the CPI profile");
  trace.record(HidTraceKind::featureSent, report({7, 6}), kReportSize);
  trace.record(HidTraceKind::inputReceived, report({7, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x11, 0x03}), kReportSize);
  trace.record(HidTraceKind::inputTimedOut, {}, 500);
  trace.record(HidTraceKind::featureSent, report({7, 2, 0, 0x24, 0x00, 0x60}), kReportSize);
  const auto text = formatHidTrace(trace.snapshot("test"));
  EXPECT_NE(text.find("note      Reading the CPI profile"), std::string::npos) << text;
  EXPECT_NE(text.find("sent      07 06 (+62 zero bytes)  [request live status]"), std::string::npos) << text;
  EXPECT_NE(text.find("input     07 01 00 00 00 00 00 00 00 00 00 11 03 (+51 zero bytes)  [live status]"), std::string::npos)
      << text;
  EXPECT_NE(text.find("no input  after 500 ms"), std::string::npos) << text;
  EXPECT_NE(text.find("07 02 00 24 00 60 (+58 zero bytes)  [read flash]"), std::string::npos) << text;
}

TEST(HidTrace, SavesAndPrunesTraceFiles) {
  const TraceDirectory directory;
  HidTrace trace(4);
  EXPECT_FALSE(trace.save("no output"));
  trace.setOutput(directory.path(), "bloody", 42);
  trace.record(HidTraceKind::featureSent, report({7, 2}));
  std::vector<fs::path> saved;
  for (usize index = 0; index < kKeptHidTraceFiles + 2; ++index) {
    saved.push_back(*trace.save("test"));
  }
  EXPECT_TRUE(saved.back().filename().string().starts_with("bloody-"));
  EXPECT_EQ(saved.back().extension(), kHidTraceExtension);
  EXPECT_EQ(readHidTraceFile(saved.back()).program, "bloody");
  usize files = 0;
  for (const auto& entry : fs::directory_iterator(directory.path())) {
    files += entry.path().extension() == kHidTraceExtension ? 1 : 0;
  }
  EXPECT_EQ(files, kKeptHidTraceFiles);
}

TEST(HidTrace, LimitsAutomaticSaves) {
  const TraceDirectory directory;
  HidTrace trace(4);
  trace.setOutput(directory.path(), "bloody", 42);
  for (usize index = 0; index < kMaxAutomaticHidTraces; ++index) {
    EXPECT_TRUE(trace.saveAfterFault("fault"));
  }
  EXPECT_FALSE(trace.saveAfterFault("fault"));
  EXPECT_TRUE(trace.save("requested"));
}

TEST(HidTrace, ParsesTraceShow) {
  const TraceDirectory directory;
  HidTrace trace(2);
  trace.setOutput(directory.path(), "bloody", 42);
  const auto path = trace.save("test")->string();
  const std::array argv{"bloody", "trace-show", path.c_str()};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<TraceShowCommand>(command));
  EXPECT_EQ(std::get<TraceShowCommand>(command).path, path);
}

TEST(LiveStatus, NamesWhyAReportIsNotUsable) {
  auto status = report({7, 1});
  EXPECT_EQ(classifyLiveStatusReport(status), LiveStatusRejection::none);
  EXPECT_EQ(classifyLiveStatusReport(std::span{status}.first<63>()), LiveStatusRejection::otherReport);
  status[2] = std::byte{0x10};
  EXPECT_EQ(classifyLiveStatusReport(status), LiveStatusRejection::statusFlags);
  EXPECT_EQ(classifyLiveStatusReport(status, kLiveButtonTableStatusFlagsMask), LiveStatusRejection::none);
  status[2] = std::byte{};
  status[kLiveButtonOffset] = std::byte{2};
  EXPECT_EQ(classifyLiveStatusReport(status), LiveStatusRejection::buttonHeld);
  status[kLiveButtonOffset] = std::byte{};
  status[kLiveCpiPresetOffset] = std::byte{0x0b};
  EXPECT_EQ(classifyLiveStatusReport(status), LiveStatusRejection::cpiButtonHeld);
}

}  // namespace
}  // namespace ob
