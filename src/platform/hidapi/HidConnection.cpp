module;

#include <fmt/format.h>
#include <hidapi/hidapi.h>
#if defined(__APPLE__)
#include <hidapi/hidapi_darwin.h>
#endif

module ob;

namespace ob {
namespace {

class HidApi {
public:
  HidApi() {
    if (hid_init() != 0) {
      throw HidError("Could not initialize HIDAPI.");
    }
#if defined(__APPLE__)
    hid_darwin_set_open_exclusive(0);
#endif
  }

  ~HidApi() { hid_exit(); }
};

HidError hidError(hid_device* device, const std::string_view operation, const wchar_t* detail) {
  if (!detail) {
    detail = hid_error(device);
  }
  if (!detail || *detail == L'\0') {
    return HidError("{} failed.", operation);
  }
  std::string message;
  std::ranges::transform(std::wstring_view{detail}, std::back_inserter(message), [](const wchar_t character) {
    return character >= L' ' && character <= L'~' ? static_cast<char>(character) : '?';
  });
  return HidError("{}: {}", operation, message);
}

hid_device* openHidPath(const std::string_view path) {
  initializeHidApi();
  auto* device = hid_open_path(std::string{path}.c_str());
  if (!device) {
    throw hidError(nullptr, "Opening the HID configuration interface", nullptr);
  }
  return device;
}

}  // namespace

void initializeHidApi() {
  static const HidApi api;
}

void HidConnection::Close::operator()(hid_device_* device) const noexcept {
  hid_close(device);
}

HidConnection::HidConnection(const std::string_view path) : device_(openHidPath(path)), path_(path) {
  HidTrace::global().note(fmt::format("Opened {}", path));
}

// Every report passes through here, so the HID trace records the traffic of all platforms.
void HidConnection::sendFeature(const std::span<const std::byte> report) const {
  auto& trace = HidTrace::global();
  trace.record(HidTraceKind::featureSent, report, static_cast<u16>(report.size()));
  const auto size = hid_send_feature_report(device_.get(), reinterpret_cast<const unsigned char*>(report.data()), report.size());
  if (size < 0) {
    const auto error = hidError(device_.get(), "Sending a HID feature report", nullptr);
    trace.record(HidTraceKind::failed, std::as_bytes(std::span{error.message()}));
    throw error;
  }
  if (std::cmp_not_equal(size, report.size())) {
    throw HidError("Sent {} of {} HID feature report bytes.", size, report.size());
  }
}

usize HidConnection::readFeature(const std::span<std::byte> report) const {
  const auto size = hid_get_feature_report(device_.get(), reinterpret_cast<unsigned char*>(report.data()), report.size());
  if (size < 0) {
    const auto error = hidError(device_.get(), "Reading a HID feature reply", nullptr);
    HidTrace::global().record(HidTraceKind::failed, std::as_bytes(std::span{error.message()}));
    throw error;
  }
  HidTrace::global().record(HidTraceKind::featureReceived, report.first(static_cast<usize>(size)), static_cast<u16>(size));
  return static_cast<usize>(size);
}

usize HidConnection::readInput(const std::span<std::byte> report, const std::chrono::milliseconds timeout) const {
  const auto size =
      hid_read_timeout(device_.get(), reinterpret_cast<unsigned char*>(report.data()), report.size(), static_cast<int>(timeout.count()));
  if (size < 0) {
    const auto error = hidError(device_.get(), "Reading a HID input report", hid_read_error(device_.get()));
    HidTrace::global().record(HidTraceKind::failed, std::as_bytes(std::span{error.message()}));
    throw error;
  }
  if (size == 0) {
    HidTrace::global().record(HidTraceKind::inputTimedOut, {}, static_cast<u16>(std::min<i64>(timeout.count(), 0xffff)));
  } else {
    HidTrace::global().record(HidTraceKind::inputReceived, report.first(static_cast<usize>(size)), static_cast<u16>(size));
  }
  return static_cast<usize>(size);
}

std::optional<u32> HidConnection::locationId() const {
#if defined(__APPLE__)
  u32 location = 0;
  if (hid_darwin_get_location_id(device_.get(), &location) == 0) {
    return location;
  }
  return std::nullopt;
#elif defined(__linux__)
  return hidrawLocationId(path_);
#elif defined(_WIN32)
  return hidLocationId(path_);
#else
  return std::nullopt;
#endif
}

}  // namespace ob
