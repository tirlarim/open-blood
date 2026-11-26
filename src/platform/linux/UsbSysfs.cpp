module ob;

namespace ob {
namespace {

inline constexpr usize kMaxLocationPorts = 6;
inline constexpr u32 kMaxLocationPort = 0xf;

[[nodiscard]] std::optional<u32> decimal(const std::string_view text) {
  u32 value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || text.empty()) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

std::optional<u32> usbLocationId(const std::string_view deviceName) {
  const auto dash = deviceName.find('-');
  if (dash == std::string_view::npos || deviceName.contains(':')) {
    return std::nullopt;
  }
  const auto bus = decimal(deviceName.substr(0, dash));
  if (!bus || *bus > std::numeric_limits<u8>::max()) {
    return std::nullopt;
  }

  u32 location = *bus << 24u;
  usize depth = 0;
  for (const auto part : std::views::split(deviceName.substr(dash + 1), '.')) {
    const auto port = decimal(std::string_view{part});
    if (!port || *port == 0 || *port > kMaxLocationPort || depth == kMaxLocationPorts) {
      return std::nullopt;
    }
    location |= *port << (20u - 4u * static_cast<u32>(depth));
    ++depth;
  }
  if (depth == 0) {
    return std::nullopt;
  }
  return location;
}

std::optional<u32> hidrawLocationId(const std::string_view devicePath) {
  const auto node = fs::path{devicePath}.filename();
  std::error_code error;
  // The hidraw device links to the HID device below its USB interface and device.
  auto directory = fs::canonical(fs::path{"/sys/class/hidraw"} / node / "device", error);
  if (error) {
    return std::nullopt;
  }
  for (; !directory.empty() && directory != directory.root_path(); directory = directory.parent_path()) {
    if (fs::exists(directory / "busnum", error)) {
      return usbLocationId(directory.filename().string());
    }
  }
  return std::nullopt;
}

}  // namespace ob
