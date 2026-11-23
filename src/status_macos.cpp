#include "bloody_a70/status.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDLib.h>
#include <mach/mach_error.h>

#include <algorithm>
#include <array>
#include <expected>
#include <memory>
#include <string>
#include <type_traits>

namespace bloody_a70 {
namespace {

constexpr std::uint16_t a4tech_vendor = 0x09da;
constexpr std::uint16_t normal_product = 0x5575;
constexpr std::uint16_t bootloader_product = 0xd022;
constexpr std::uint16_t config_page = 0xff32;
constexpr std::uint16_t a70_family = 0x04ec;
constexpr std::array<std::uint16_t, 3> known_config_usages{0x04ec, 0x04ed, 0x04ef};

constexpr std::uint8_t report_id = 0x07;
constexpr std::uint8_t read_device_info = 0x1f;
constexpr std::uint8_t read_family_info = 0x02;
using Report = std::array<std::uint8_t, 64>;

struct CFReleaseRef {
  void operator()(CFTypeRef ref) const noexcept { CFRelease(ref); }
};

template <typename Ref>
using CFPtr = std::unique_ptr<std::remove_pointer_t<Ref>, CFReleaseRef>;

class RegistryObject {
 public:
  explicit RegistryObject(io_object_t object) : object_(object) {}
  ~RegistryObject() {
    if (object_ != IO_OBJECT_NULL) {
      IOObjectRelease(object_);
    }
  }

  RegistryObject(const RegistryObject&) = delete;
  RegistryObject& operator=(const RegistryObject&) = delete;

  [[nodiscard]] io_object_t get() const { return object_; }

 private:
  io_object_t object_;
};

struct CloseHid {
  void operator()(IOHIDDeviceRef device) const noexcept {
    IOHIDDeviceClose(device, kIOHIDOptionsTypeNone);
  }
};

[[nodiscard]] std::optional<std::uint32_t> unsigned_property(CFTypeRef value) {
  if (value == nullptr || CFGetTypeID(value) != CFNumberGetTypeID()) {
    return std::nullopt;
  }
  std::int64_t number = 0;
  if (!CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &number) ||
      number < 0 || number > UINT32_MAX) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(number);
}

[[nodiscard]] CFPtr<CFTypeRef> registry_property(io_registry_entry_t service, CFStringRef key) {
  return CFPtr<CFTypeRef>{
      IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, kNilOptions)};
}

[[nodiscard]] std::string usb_product_name(io_registry_entry_t service) {
  const auto name = registry_property(service, CFSTR("USB Product Name"));
  if (!name || CFGetTypeID(name.get()) != CFStringGetTypeID()) {
    return {};
  }

  // USB string descriptors contain at most 126 UTF-16 code units.
  std::array<char, 512> utf8{};
  if (!CFStringGetCString(static_cast<CFStringRef>(name.get()), utf8.data(), utf8.size(),
                          kCFStringEncodingUTF8)) {
    return {};
  }
  return utf8.data();
}

[[nodiscard]] std::string iokit_error(const char* operation, IOReturn result) {
  const char* message = mach_error_string(result);
  return std::string{operation} + ": " + (message ? message : "IOKit error");
}

[[nodiscard]] std::expected<std::vector<DeviceStatus>, std::string> enumerate_usb_devices() {
  auto* matching = IOServiceMatching("IOUSBHostDevice");
  if (matching == nullptr) {
    return std::unexpected("Could not create a USB device filter.");
  }

  io_iterator_t iterator = IO_OBJECT_NULL;
  const auto result = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iterator);
  if (result != KERN_SUCCESS) {
    return std::unexpected(iokit_error("Enumerating USB devices", result));
  }
  const RegistryObject devices(iterator);

  std::vector<DeviceStatus> statuses;
  while (const auto entry = IOIteratorNext(devices.get())) {
    const RegistryObject service(entry);
    const auto vendor = unsigned_property(registry_property(entry, CFSTR("idVendor")).get());
    if (vendor != a4tech_vendor) {
      continue;
    }
    const auto product = unsigned_property(registry_property(entry, CFSTR("idProduct")).get());
    if (product != normal_product && product != bootloader_product) {
      continue;
    }

    const bool in_bootloader = product == bootloader_product;
    statuses.push_back(DeviceStatus{
        .vendor_id = a4tech_vendor,
        .product_id = static_cast<std::uint16_t>(*product),
        .location_id = unsigned_property(registry_property(entry, CFSTR("locationID")).get()),
        .usb_product = usb_product_name(entry),
        .state = in_bootloader ? ConnectionState::bootloader : ConnectionState::detected,
        .identity = std::nullopt,
        .detail = in_bootloader ? "Bootloader USB ID detected." : "HID configuration interface unavailable.",
    });
  }
  return statuses;
}

[[nodiscard]] constexpr std::uint16_t little_endian_word(const Report& report, std::size_t offset) {
  return static_cast<std::uint16_t>(report[offset] | (report[offset + 1] << 8));
}

[[nodiscard]] std::expected<Report, std::string> read_feature(IOHIDDeviceRef device, std::uint8_t opcode) {
  // The zero-padded request selects a read. The corresponding feature reply is a separate transfer.
  const Report request{report_id, opcode};
  auto result = IOHIDDeviceSetReport(device, kIOHIDReportTypeFeature, report_id,
                                     request.data(), request.size());
  if (result != kIOReturnSuccess) {
    return std::unexpected(iokit_error("Sending the HID identification request", result));
  }

  Report reply{};
  CFIndex size = reply.size();
  result = IOHIDDeviceGetReport(device, kIOHIDReportTypeFeature, report_id, reply.data(), &size);
  if (result != kIOReturnSuccess) {
    return std::unexpected(iokit_error("Reading the HID identification reply", result));
  }
  if (size != static_cast<CFIndex>(reply.size()) || reply[0] != report_id || reply[1] != opcode) {
    return std::unexpected("The HID identification reply has an unexpected length or header.");
  }
  return reply;
}

[[nodiscard]] std::expected<DeviceIdentity, std::string> read_identity(IOHIDDeviceRef device,
                                                                       std::uint16_t usage) {
  const auto result = IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone);
  if (result != kIOReturnSuccess) {
    return std::unexpected(iokit_error("Opening the HID configuration interface", result));
  }
  const std::unique_ptr<std::remove_pointer_t<IOHIDDeviceRef>, CloseHid> connection(device);

  const auto info = read_feature(connection.get(), read_device_info);
  if (!info) {
    return std::unexpected(info.error());
  }
  if (little_endian_word(*info, 10) != usage) {
    return std::unexpected("The device reported a different configuration usage.");
  }

  const auto family_info = read_feature(connection.get(), read_family_info);
  if (!family_info) {
    return std::unexpected(family_info.error());
  }
  const auto family = little_endian_word(*family_info, 20);
  if (family != a70_family) {
    return std::unexpected("The firmware family does not match the A70 protocol.");
  }

  return DeviceIdentity{usage, family, (*info)[12]};
}

void identify_device(DeviceStatus& status, const std::vector<const void*>& hid_devices) {
  if (!status.location_id || status.state == ConnectionState::bootloader) {
    return;
  }

  IOHIDDeviceRef configuration = nullptr;
  std::uint16_t configuration_usage = 0;
  for (const auto* entry : hid_devices) {
    auto* device = static_cast<IOHIDDeviceRef>(const_cast<void*>(entry));
    if (unsigned_property(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductIDKey))) != status.product_id ||
        unsigned_property(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDLocationIDKey))) != status.location_id) {
      continue;
    }

    for (const auto usage : known_config_usages) {
      if (IOHIDDeviceConformsTo(device, config_page, usage)) {
        if (configuration != nullptr) {
          status.detail = "Several HID configuration interfaces match this device.";
          return;
        }
        configuration = device;
        configuration_usage = usage;
        break;
      }
    }
  }
  if (configuration == nullptr) {
    return;
  }

  const auto identity = read_identity(configuration, configuration_usage);
  if (identity) {
    status.identity = *identity;
    status.state = ConnectionState::ready;
    status.detail.clear();
  } else {
    status.detail = identity.error();
  }
}

}  // namespace

std::expected<std::vector<DeviceStatus>, std::string> scan_devices() {
  auto statuses = enumerate_usb_devices();
  if (!statuses || std::ranges::none_of(*statuses, [](const DeviceStatus& status) {
        return status.state == ConnectionState::detected;
      })) {
    return statuses;
  }

  const CFPtr<IOHIDManagerRef> manager{IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone)};
  const int vendor_id = a4tech_vendor;
  const CFPtr<CFNumberRef> vendor{CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &vendor_id)};
  if (!manager || !vendor) {
    return std::unexpected("Could not initialize HID discovery.");
  }

  const void* keys[]{CFSTR(kIOHIDVendorIDKey)};
  const void* values[]{vendor.get()};
  const CFPtr<CFDictionaryRef> filter{
      CFDictionaryCreate(kCFAllocatorDefault, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
                         &kCFTypeDictionaryValueCallBacks)};
  if (!filter) {
    return std::unexpected("Could not create a HID device filter.");
  }
  IOHIDManagerSetDeviceMatching(manager.get(), filter.get());

  const CFPtr<CFSetRef> devices{IOHIDManagerCopyDevices(manager.get())};
  if (!devices || CFSetGetCount(devices.get()) == 0) {
    return statuses;
  }
  std::vector<const void*> hid_devices(static_cast<std::size_t>(CFSetGetCount(devices.get())));
  CFSetGetValues(devices.get(), hid_devices.data());
  for (auto& status : *statuses) {
    identify_device(status, hid_devices);
  }
  return statuses;
}

}  // namespace bloody_a70
