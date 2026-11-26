module ob;

namespace ob {
namespace {

[[nodiscard]] std::optional<std::string> attribute(const fs::path& device, const std::string_view name) {
  std::ifstream file(device / name);
  std::string value;
  if (!file || !std::getline(file, value)) {
    return std::nullopt;
  }
  return value;
}

template <std::unsigned_integral T>
[[nodiscard]] std::optional<T> numericAttribute(const fs::path& device, const std::string_view name, const i32 base) {
  const auto text = attribute(device, name);
  if (!text) {
    return std::nullopt;
  }
  T value{};
  const auto* end = text->data() + text->size();
  const auto [parsed, error] = std::from_chars(text->data(), end, value, base);
  if (error != std::errc{} || parsed != end || text->empty()) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

std::vector<UsbDevice> enumerateUsbDevices() {
  std::error_code error;
  fs::directory_iterator entries(kSysfsUsbDevices, error);
  if (error) {
    throw DeviceError("Enumerating USB devices in {}: {}", kSysfsUsbDevices.string(), error.message());
  }

  std::vector<UsbDevice> usbDevices;
  for (const auto& entry : entries) {
    const auto& device = entry.path();
    // Interfaces such as `1-2:1.0` share the directory with the devices.
    if (device.filename().string().contains(':')) {
      continue;
    }
    const auto vendor = numericAttribute<u16>(device, "idVendor", 16);
    const auto product = numericAttribute<u16>(device, "idProduct", 16);
    if (!vendor || !product) {
      continue;
    }
    // The kernel assigns a new device number on the bus whenever a device enumerates.
    const auto bus = numericAttribute<u64>(device, "busnum", 10);
    const auto number = numericAttribute<u64>(device, "devnum", 10);
    usbDevices.push_back({
        .vendorId = *vendor,
        .productId = *product,
        .locationId = usbLocationId(device.filename().string()),
        .connectionId = bus && number ? std::optional{*bus << 32u | *number} : std::nullopt,
        .product = attribute(device, "product").value_or(""),
    });
  }
  return usbDevices;
}

}  // namespace ob
