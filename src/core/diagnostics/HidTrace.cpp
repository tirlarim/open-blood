module;

#include <fmt/format.h>

module ob;

namespace ob {
namespace {

// File layout, little-endian: the magic and version, the header, then fixed-size records.
constexpr std::array<char, 8> kMagic{'O', 'B', 'H', 'I', 'D', 'T', 'R', 'C'};
constexpr u16 kVersion = 1;
constexpr usize kRecordBytes = 8 + 4 + 1 + 1 + 2 + kHidTraceDataSize;

[[nodiscard]] i64 nowMicroseconds() {
  using namespace std::chrono;
  return duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
}

class Writer {
public:
  template <std::unsigned_integral T>
  void integer(const T value) {
    for (usize index = 0; index < sizeof(T); ++index) {
      bytes_.push_back(static_cast<std::byte>(value >> (8 * index)));
    }
  }

  void text(const std::string_view value) {
    const auto size = static_cast<u16>(std::min<usize>(value.size(), std::numeric_limits<u16>::max()));
    integer(size);
    for (const char character : value.substr(0, size)) {
      bytes_.push_back(static_cast<std::byte>(character));
    }
  }

  void raw(const std::span<const std::byte> value) { bytes_.insert(bytes_.end(), value.begin(), value.end()); }

  [[nodiscard]] std::vector<std::byte> take() { return std::move(bytes_); }

private:
  std::vector<std::byte> bytes_;
};

class Reader {
public:
  explicit Reader(const std::span<const std::byte> bytes) : bytes_(bytes) {}

  template <std::unsigned_integral T>
  [[nodiscard]] T integer() {
    const auto field = take(sizeof(T));
    T value{};
    for (usize index = 0; index < sizeof(T); ++index) {
      value |= static_cast<T>(std::to_integer<T>(field[index]) << (8 * index));
    }
    return value;
  }

  [[nodiscard]] std::string text() {
    const auto field = take(integer<u16>());
    std::string value(field.size(), '\0');
    std::ranges::transform(field, value.begin(), [](const std::byte byte) { return static_cast<char>(byte); });
    return value;
  }

  [[nodiscard]] std::span<const std::byte> take(const usize size) {
    if (bytes_.size() < size) {
      throw HidTraceError("The HID trace ends early.");
    }
    const auto field = bytes_.first(size);
    bytes_ = bytes_.subspan(size);
    return field;
  }

  [[nodiscard]] bool empty() const { return bytes_.empty(); }

private:
  std::span<const std::byte> bytes_;
};

// Request names for the reports of the normal firmware. The bootloader reuses some opcodes.
[[nodiscard]] std::string_view requestName(const HidTraceRecord& record) {
  const auto bytes = record.bytes();
  if (bytes.size() < 2 || bytes[0] != kReportId) {
    return {};
  }
  if (record.kind == HidTraceKind::inputReceived) {
    return bytes[1] == kLiveStatusReport ? "live status" : "";
  }
  if (record.kind != HidTraceKind::featureSent && record.kind != HidTraceKind::featureReceived) {
    return {};
  }
  // Configuration reads with the window mode byte read a flash window at the address in bytes 3 and 4.
  if (bytes[1] == kReadConfiguration && bytes.size() > 5 && bytes[5] == kFlashWindowMode) {
    return "read flash";
  }
  static constexpr std::array<std::pair<std::byte, std::string_view>, 17> names{{
      {kRestartDevice, "restart"},
      {kReadConfiguration, "read configuration"},
      {kRequestLiveStatus, "request live status"},
      {kSetLiveStatusReporting, "live status reporting"},
      {kSaveSettings, "save settings"},
      {kApplyButtonSettings, "apply button settings"},
      {kSetLiveCpiPreset, "select CPI preset"},
      {kBrightness, "brightness"},
      {kSensorCalibrationMeasurement, "calibration measurement"},
      {kSensorCalibration, "sensor calibration"},
      {kReloadLightingEffect, "reload lighting effect"},
      {kSetLightingColorSource, "lighting color source"},
      {kSetLiveLighting, "live lighting"},
      {kReadDeviceInfo, "read device info"},
      {kProfileWriteMode, "profile write mode"},
      {kFlashAccessRequest[1], "flash access"},
      {kProfileTransfer, "profile transfer"},
  }};
  const auto found = std::ranges::find(names, bytes[1], &std::pair<std::byte, std::string_view>::first);
  return found == names.end() ? "" : found->second;
}

[[nodiscard]] std::string_view kindName(const HidTraceKind kind) {
  switch (kind) {
    case HidTraceKind::featureSent:
      return "sent";
    case HidTraceKind::featureReceived:
      return "reply";
    case HidTraceKind::inputReceived:
      return "input";
    case HidTraceKind::inputTimedOut:
      return "no input";
    case HidTraceKind::note:
      return "note";
    case HidTraceKind::failed:
      return "failed";
  }
  return "unknown";
}

// Hex bytes without the trailing zeros, which pad most reports.
[[nodiscard]] std::string hexBytes(const HidTraceRecord& record) {
  const auto bytes = record.bytes();
  auto used = bytes.size();
  while (used > 2 && bytes[used - 1] == std::byte{}) {
    --used;
  }
  std::string text;
  for (const auto byte : bytes.first(used)) {
    fmt::format_to(std::back_inserter(text), "{}{:02x}", text.empty() ? "" : " ", std::to_integer<u8>(byte));
  }
  if (const auto zeros = bytes.size() - used; zeros > 0) {
    fmt::format_to(std::back_inserter(text), " (+{} zero bytes)", zeros);
  }
  if (record.detail > bytes.size()) {
    fmt::format_to(std::back_inserter(text), " (+{} bytes not recorded)", record.detail - bytes.size());
  }
  return text;
}

[[nodiscard]] std::string utcTime(const i64 microseconds, const std::string_view format) {
  const std::chrono::sys_time<std::chrono::microseconds> time{std::chrono::microseconds{microseconds}};
  return std::vformat(fmt::format("{{:{}}}", format), std::make_format_args(time));
}

}  // namespace

std::string_view HidTraceRecord::text() const {
  return {reinterpret_cast<const char*>(data.data()), size};
}

HidTrace::HidTrace(const usize capacity) : records_(std::make_unique<HidTraceRecord[]>(capacity)), capacity_(capacity) {}

HidTrace& HidTrace::global() {
  static HidTrace trace;
  return trace;
}

void HidTrace::record(const HidTraceKind kind, const std::span<const std::byte> bytes, const u16 detail) noexcept {
  const auto time = nowMicroseconds();
  const std::scoped_lock lock(mutex_);
  auto& slot = records_[written_ % capacity_];
  const auto size = std::min(bytes.size(), kHidTraceDataSize);
  slot.microseconds = time;
  slot.sequence = static_cast<u32>(written_ + 1);
  slot.kind = kind;
  slot.size = static_cast<u8>(size);
  slot.detail = detail;
  std::ranges::copy(bytes.first(size), slot.data.begin());
  std::ranges::fill(std::span{slot.data}.subspan(size), std::byte{});
  ++written_;
}

void HidTrace::note(const std::string_view text) noexcept {
  record(HidTraceKind::note, std::as_bytes(std::span{text}), static_cast<u16>(std::min<usize>(text.size(), 0xffff)));
}

HidTraceFile HidTrace::snapshot(const std::string_view reason) const {
  HidTraceFile trace{.reason = std::string(reason), .savedMicroseconds = nowMicroseconds()};
  const std::scoped_lock lock(mutex_);
  trace.program = program_;
  const auto kept = std::min<u64>(written_, capacity_);
  trace.dropped = written_ - kept;
  trace.records.reserve(kept);
  for (auto index = written_ - kept; index < written_; ++index) {
    trace.records.push_back(records_[index % capacity_]);
  }
  return trace;
}

void HidTrace::setOutput(fs::path directory, std::string program, const u64 processId) {
  const std::scoped_lock lock(mutex_);
  directory_ = std::move(directory);
  program_ = std::move(program);
  processId_ = processId;
}

std::optional<fs::path> HidTrace::save(const std::string_view reason) {
  fs::path path;
  {
    const std::scoped_lock lock(mutex_);
    if (directory_.empty()) {
      return std::nullopt;
    }
    ++savedCount_;
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    path = directory_ / std::format("{}-{:%Y-%m-%d_%H-%M-%S}Z-{}-{}{}", program_, now, processId_, savedCount_, kHidTraceExtension);
  }
  const auto bytes = encodeHidTrace(snapshot(reason));
  std::error_code error;
  fs::create_directories(path.parent_path(), error);
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!file.flush()) {
    throw HidTraceError("Could not save the HID trace to {}.", path.string());
  }
  pruneLogFiles(path.parent_path(), program_, kKeptHidTraceFiles, kHidTraceExtension);
  return path;
}

std::optional<fs::path> HidTrace::saveAfterFault(const std::string_view reason) {
  {
    const std::scoped_lock lock(mutex_);
    if (automaticSaves_ >= kMaxAutomaticHidTraces) {
      return std::nullopt;
    }
    ++automaticSaves_;
  }
  return save(reason);
}

std::vector<std::byte> encodeHidTrace(const HidTraceFile& trace) {
  Writer writer;
  writer.raw(std::as_bytes(std::span{kMagic}));
  writer.integer(kVersion);
  writer.integer(static_cast<u64>(trace.savedMicroseconds));
  writer.integer(trace.dropped);
  writer.text(trace.program);
  writer.text(trace.reason);
  writer.integer(static_cast<u32>(trace.records.size()));
  for (const auto& record : trace.records) {
    writer.integer(static_cast<u64>(record.microseconds));
    writer.integer(record.sequence);
    writer.integer(static_cast<u8>(record.kind));
    writer.integer(record.size);
    writer.integer(record.detail);
    writer.raw(record.data);
  }
  return writer.take();
}

HidTraceFile decodeHidTrace(const std::span<const std::byte> bytes) {
  Reader reader(bytes);
  if (!std::ranges::equal(reader.take(kMagic.size()), std::as_bytes(std::span{kMagic}))) {
    throw HidTraceError("The file is not a HID trace.");
  }
  if (const auto version = reader.integer<u16>(); version != kVersion) {
    throw HidTraceError("Unsupported HID trace version {}.", version);
  }
  HidTraceFile trace;
  trace.savedMicroseconds = static_cast<i64>(reader.integer<u64>());
  trace.dropped = reader.integer<u64>();
  trace.program = reader.text();
  trace.reason = reader.text();
  const auto count = reader.integer<u32>();
  trace.records.reserve(std::min<usize>(count, bytes.size() / kRecordBytes));
  for (u32 index = 0; index < count; ++index) {
    HidTraceRecord record;
    record.microseconds = static_cast<i64>(reader.integer<u64>());
    record.sequence = reader.integer<u32>();
    record.kind = static_cast<HidTraceKind>(reader.integer<u8>());
    record.size = std::min<u8>(reader.integer<u8>(), kHidTraceDataSize);
    record.detail = reader.integer<u16>();
    std::ranges::copy(reader.take(kHidTraceDataSize), record.data.begin());
    trace.records.push_back(record);
  }
  if (!reader.empty()) {
    throw HidTraceError("The HID trace has data after its records.");
  }
  return trace;
}

HidTraceFile readHidTraceFile(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw HidTraceError("Could not open {}.", path.string());
  }
  const std::vector<char> content{std::istreambuf_iterator<char>(file), {}};
  return decodeHidTrace(std::as_bytes(std::span{content}));
}

std::string formatHidTrace(const HidTraceFile& trace) {
  std::string text = fmt::format(
      "HID trace of {}, saved {} UTC: {}\n{} records",
      trace.program.empty() ? "an unnamed program" : trace.program,
      utcTime(trace.savedMicroseconds, "%Y-%m-%d %H:%M:%S"),
      trace.reason,
      trace.records.size());
  if (trace.dropped > 0) {
    fmt::format_to(std::back_inserter(text), "; {} earlier records were overwritten", trace.dropped);
  }
  text += "\n";
  if (trace.records.empty()) {
    return text;
  }
  fmt::format_to(std::back_inserter(text), "First record at {} UTC\n\n", utcTime(trace.records.front().microseconds, "%H:%M:%S"));
  const auto start = trace.records.front().microseconds;
  for (const auto& record : trace.records) {
    const auto offset = static_cast<double>(record.microseconds - start) / 1000.0;
    fmt::format_to(std::back_inserter(text), "{:>11.3f} ms  #{:<6} {:<8}  ", offset, record.sequence, kindName(record.kind));
    switch (record.kind) {
      case HidTraceKind::note:
      case HidTraceKind::failed:
        text += record.text();
        break;
      case HidTraceKind::inputTimedOut:
        fmt::format_to(std::back_inserter(text), "after {} ms", record.detail);
        break;
      default:
        text += hexBytes(record);
        if (const auto name = requestName(record); !name.empty()) {
          fmt::format_to(std::back_inserter(text), "  [{}]", name);
        }
    }
    text += "\n";
  }
  return text;
}

}  // namespace ob
