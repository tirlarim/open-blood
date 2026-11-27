export module ob:core.diagnostics.HidTrace;

import std;
import foundation;

export namespace ob {

// The kind of a trace record. Trace files store these values, so keep them stable.
enum class HidTraceKind : u8 {
  featureSent = 1,
  featureReceived = 2,
  inputReceived = 3,
  // An input read that ended without a report. The detail holds the timeout in milliseconds.
  inputTimedOut = 4,
  // Text from the engine, such as the operation that starts.
  note = 5,
  // A HID call that failed. The data holds the message.
  failed = 6,
};

inline constexpr usize kHidTraceDataSize = 64;
inline constexpr usize kHidTraceCapacity = 16384;
inline constexpr usize kKeptHidTraceFiles = 20;
// A process saves at most this many traces on its own, so a repeating fault cannot fill the disk.
inline constexpr usize kMaxAutomaticHidTraces = 5;
inline constexpr std::string_view kHidTraceExtension = ".hidtrace";

struct HidTraceRecord {
  // System clock time since the Unix epoch.
  i64 microseconds{};
  u32 sequence{};
  HidTraceKind kind{};
  // The bytes used in data.
  u8 size{};
  // The full report size before truncation, or the read timeout.
  u16 detail{};
  std::array<std::byte, kHidTraceDataSize> data{};

  [[nodiscard]] std::span<const std::byte> bytes() const { return std::span{data}.first(size); }
  [[nodiscard]] std::string_view text() const;
};

struct HidTraceFile {
  std::string program;
  std::string reason;
  i64 savedMicroseconds{};
  // Records overwritten in the ring before the dump.
  u64 dropped{};
  std::vector<HidTraceRecord> records;
};

// The latest HID traffic of this process in a ring that is allocated once. Recording copies
// at most 64 bytes under a lock, so it can stay on in normal use and be saved after a fault.
class HidTrace {
public:
  explicit HidTrace(usize capacity = kHidTraceCapacity);

  // The trace that HidConnection and the engine record to.
  [[nodiscard]] static HidTrace& global();

  void record(HidTraceKind kind, std::span<const std::byte> bytes, u16 detail = 0) noexcept;
  void note(std::string_view text) noexcept;
  [[nodiscard]] HidTraceFile snapshot(std::string_view reason) const;

  // Saves traces as <directory>/<program>-<UTC time>Z-<process>-<count>.hidtrace and keeps
  // the newest kKeptHidTraceFiles of the program.
  void setOutput(fs::path directory, std::string program, u64 processId);
  // Saves the ring and returns the file. Without an output, returns nothing.
  std::optional<fs::path> save(std::string_view reason);
  // Saves after an unexpected device response, up to kMaxAutomaticHidTraces times per process.
  std::optional<fs::path> saveAfterFault(std::string_view reason);

private:
  mutable std::mutex mutex_;
  std::unique_ptr<HidTraceRecord[]> records_;
  usize capacity_;
  u64 written_{};
  fs::path directory_;
  std::string program_;
  u64 processId_{};
  usize savedCount_{};
  usize automaticSaves_{};
};

[[nodiscard]] std::vector<std::byte> encodeHidTrace(const HidTraceFile& trace);
[[nodiscard]] HidTraceFile decodeHidTrace(std::span<const std::byte> bytes);
[[nodiscard]] HidTraceFile readHidTraceFile(const fs::path& path);
// One line per record with times relative to the first record and known request names.
[[nodiscard]] std::string formatHidTrace(const HidTraceFile& trace);

}  // namespace ob
