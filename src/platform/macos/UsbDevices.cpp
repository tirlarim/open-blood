module;

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach_error.h>

module ob;

namespace ob {
namespace {

[[nodiscard]] std::optional<u32> unsignedProperty(CFTypeRef value) {
  if (value == nullptr || CFGetTypeID(value) != CFNumberGetTypeID()) {
    return std::nullopt;
  }
  i64 number = 0;
  if (!CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &number) || number < 0 ||
      std::cmp_greater(number, std::numeric_limits<u32>::max())) {
    return std::nullopt;
  }
  return static_cast<u32>(number);
}

[[nodiscard]] CFPtr<CFTypeRef> registryProperty(io_registry_entry_t service, CFStringRef key) {
  return CFPtr<CFTypeRef>{IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, kNilOptions)};
}

[[nodiscard]] std::optional<u64> registryEntryId(const io_registry_entry_t service) {
  u64 id{};
  if (IORegistryEntryGetRegistryEntryID(service, &id) != KERN_SUCCESS) {
    return std::nullopt;
  }
  return id;
}

[[nodiscard]] std::string usbProductName(io_registry_entry_t service) {
  const auto name = registryProperty(service, CFSTR("USB Product Name"));
  if (!name || CFGetTypeID(name.get()) != CFStringGetTypeID()) {
    return {};
  }

  // USB string descriptors contain at most 126 UTF-16 code units.
  std::array<char, 512> utf8{};
  if (!CFStringGetCString(static_cast<CFStringRef>(name.get()), utf8.data(), utf8.size(), kCFStringEncodingUTF8)) {
    return {};
  }
  return utf8.data();
}

}  // namespace

std::vector<UsbDevice> enumerateUsbDevices() {
  const auto* matching = IOServiceMatching("IOUSBHostDevice");
  if (matching == nullptr) {
    throw DeviceError("Could not create a USB device filter.");
  }

  io_iterator_t iterator = IO_OBJECT_NULL;
  const auto result = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iterator);
  if (result != KERN_SUCCESS) {
    throw DeviceError("Enumerating USB devices: {} (0x{:08x})", mach_error_string(result), static_cast<u32>(result));
  }
  const RegistryObject devices(iterator);

  std::vector<UsbDevice> usbDevices;
  while (const auto entry = IOIteratorNext(devices.get())) {
    const RegistryObject service(entry);
    const auto vendor = unsignedProperty(registryProperty(entry, CFSTR("idVendor")).get());
    const auto product = unsignedProperty(registryProperty(entry, CFSTR("idProduct")).get());
    if (!vendor || !product || !std::in_range<u16>(*vendor) || !std::in_range<u16>(*product)) {
      continue;
    }
    usbDevices.push_back({
        .vendorId = static_cast<u16>(*vendor),
        .productId = static_cast<u16>(*product),
        .locationId = unsignedProperty(registryProperty(entry, CFSTR("locationID")).get()),
        .connectionId = registryEntryId(entry),
        .product = usbProductName(entry),
    });
  }
  return usbDevices;
}

}  // namespace ob
