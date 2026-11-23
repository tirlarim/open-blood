#include "pch.h"

#include "Status.hpp"
#include "Config.hpp"
#include "DeviceError.hpp"
#include "commons/CFPtr.hpp"
#include "commons/RegistryObject.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDLib.h>
#include <mach/mach_error.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace ob {
namespace {

using Report = std::array<u8, kReportSize>;

struct CloseHid {
  void operator()(IOHIDDeviceRef device) const noexcept { IOHIDDeviceClose(device, kIOHIDOptionsTypeNone); }
};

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

DeviceError iokitError(std::string_view operation, const IOReturn result) {
  const char* message = mach_error_string(result);
  return DeviceError("{}: {} (0x{:08x})", operation, message ? message : "IOKit error", static_cast<u32>(result));
}

std::vector<DeviceStatus> enumerateUsbDevices(const DeviceProfile& profile) {
  const auto* matching = IOServiceMatching("IOUSBHostDevice");
  if (matching == nullptr) {
    throw DeviceError("Could not create a USB device filter.");
  }

  io_iterator_t iterator = IO_OBJECT_NULL;
  const auto result = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iterator);
  if (result != KERN_SUCCESS) {
    throw iokitError("Enumerating USB devices", result);
  }
  const RegistryObject devices(iterator);

  std::vector<DeviceStatus> statuses;
  while (const auto entry = IOIteratorNext(devices.get())) {
    const RegistryObject service(entry);
    const auto vendor = unsignedProperty(registryProperty(entry, CFSTR("idVendor")).get());
    if (vendor != profile.vendorId) {
      continue;
    }
    const auto product = unsignedProperty(registryProperty(entry, CFSTR("idProduct")).get());
    if (product != profile.normalProductId && product != profile.bootloaderProductId) {
      continue;
    }

    const bool inBootloader = product == profile.bootloaderProductId;
    statuses.push_back(
        DeviceStatus{
            .vendorId = profile.vendorId,
            .productId = static_cast<u16>(*product),
            .locationId = unsignedProperty(registryProperty(entry, CFSTR("locationID")).get()),
            .usbProduct = usbProductName(entry),
            .state = inBootloader ? ConnectionState::bootloader : ConnectionState::detected,
            .identity = std::nullopt,
            .detail = inBootloader ? "Bootloader USB ID detected." : "HID configuration interface unavailable.",
        });
  }
  return statuses;
}

[[nodiscard]] constexpr u16 littleEndianWord(const Report& report, const usize offset) {
  return static_cast<u16>(static_cast<u32>(report[offset]) | (static_cast<u32>(report[offset + 1]) << 8u));
}

Report readFeature(IOHIDDeviceRef device, const u8 opcode) {
  // The zero-padded request selects a read. The corresponding feature reply is a separate transfer.
  const Report request{kReportId, opcode};
  auto result = IOHIDDeviceSetReport(device, kIOHIDReportTypeFeature, kReportId, request.data(), request.size());
  if (result != kIOReturnSuccess) {
    throw iokitError("Sending the HID identification request", result);
  }

  Report reply{};
  CFIndex size = reply.size();
  result = IOHIDDeviceGetReport(device, kIOHIDReportTypeFeature, kReportId, reply.data(), &size);
  if (result != kIOReturnSuccess) {
    throw iokitError("Reading the HID identification reply", result);
  }
  if (std::cmp_not_equal(size, reply.size()) || reply[0] != kReportId || reply[1] != opcode) {
    throw DeviceError("The HID identification reply has an unexpected length or header.");
  }
  return reply;
}

DeviceIdentity readIdentity(IOHIDDeviceRef device, const u16 usage, const DeviceProfile& profile) {
  const auto result = IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone);
  if (result != kIOReturnSuccess) {
    throw iokitError("Opening the HID configuration interface", result);
  }
  const std::unique_ptr<std::remove_pointer_t<IOHIDDeviceRef>, CloseHid> connection(device);

  const auto info = readFeature(connection.get(), kReadDeviceInfo);
  if (littleEndianWord(info, kConfigurationUsageOffset) != usage) {
    throw DeviceError("The device reported a different configuration usage.");
  }

  const auto familyInfo = readFeature(connection.get(), kReadFamilyInfo);
  const auto family = littleEndianWord(familyInfo, kFirmwareFamilyOffset);
  if (family != profile.firmwareFamily) {
    throw DeviceError("Unexpected firmware family: 0x{:04x}.", family);
  }

  return DeviceIdentity{
      .modelName = std::string{profile.modelName},
      .configurationPage = profile.configurationPage,
      .configurationUsage = usage,
      .firmwareFamily = family,
      .firmwareVersion = info[kFirmwareVersionOffset],
  };
}

void identifyDevice(DeviceStatus& status, const std::vector<const void*>& hidDevices, const DeviceProfile& profile) {
  if (!status.locationId || status.state == ConnectionState::bootloader) {
    return;
  }

  IOHIDDeviceRef configuration = nullptr;
  u16 configurationUsage = 0;
  for (const auto* entry : hidDevices) {
    auto* device = static_cast<IOHIDDeviceRef>(const_cast<void*>(entry));
    if (unsignedProperty(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductIDKey))) != status.productId ||
        unsignedProperty(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDLocationIDKey))) != status.locationId) {
      continue;
    }

    for (const auto usage : profile.configurationUsages) {
      if (IOHIDDeviceConformsTo(device, profile.configurationPage, usage)) {
        if (configuration != nullptr) {
          status.detail = "Several HID configuration interfaces match this device.";
          return;
        }
        configuration = device;
        configurationUsage = usage;
        break;
      }
    }
  }
  if (configuration == nullptr) {
    return;
  }

  try {
    status.identity = readIdentity(configuration, configurationUsage, profile);
    status.state = ConnectionState::ready;
    status.detail.clear();
  } catch (const DeviceError& error) {
    // A device can disconnect or reject identification after USB enumeration.
    status.detail = error.message();
    Logger::debug("{}", getExceptionChain(error));
  }
}

}  // namespace

void DeviceStatus::printStatus() const {
  std::string_view stateName;
  switch (state) {
    case ConnectionState::ready:
      stateName = "ready";
      break;
    case ConnectionState::detected:
      stateName = "detected";
      break;
    case ConnectionState::bootloader:
      stateName = "bootloader";
      break;
  }

  const std::string_view name = usbProduct.empty() ? "Bloody USB device" : std::string_view{usbProduct};
  fmt::println("{} [{:04x}:{:04x}]: {}", name, vendorId, productId, stateName);
  if (identity) {
    fmt::println(
        "  Protocol family: {} (0x{:04x})\n"
        "  Configuration usage: {:04x}:{:04x}\n"
        "  Firmware version: 0x{:02x}",
        identity->modelName,
        identity->firmwareFamily,
        identity->configurationPage,
        identity->configurationUsage,
        identity->firmwareVersion);
  }
  if (locationId) {
    fmt::println("  USB location: 0x{:08x}", *locationId);
  }
  if (!detail.empty()) {
    fmt::println("  {}", detail);
  }
}

std::vector<DeviceStatus> scanDevices() {
  const auto& profile = kDeviceProfile;
  auto statuses = enumerateUsbDevices(profile);
  if (std::ranges::none_of(statuses, [](const DeviceStatus& status) { return status.state == ConnectionState::detected; })) {
    return statuses;
  }

  const CFPtr<IOHIDManagerRef> manager{IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone)};
  const i32 vendorId = profile.vendorId;
  const CFPtr<CFNumberRef> vendor{CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &vendorId)};
  if (!manager || !vendor) {
    throw DeviceError("Could not initialize HID discovery.");
  }

  const void* key = CFSTR(kIOHIDVendorIDKey);
  const void* value = vendor.get();
  const CFPtr<CFDictionaryRef> filter{
      CFDictionaryCreate(kCFAllocatorDefault, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks)};
  if (!filter) {
    throw DeviceError("Could not create a HID device filter.");
  }
  IOHIDManagerSetDeviceMatching(manager.get(), filter.get());

  const CFPtr<CFSetRef> devices{IOHIDManagerCopyDevices(manager.get())};
  if (!devices || CFSetGetCount(devices.get()) == 0) {
    return statuses;
  }
  std::vector<const void*> hidDevices(static_cast<usize>(CFSetGetCount(devices.get())));
  CFSetGetValues(devices.get(), hidDevices.data());
  for (auto& status : statuses) {
    identifyDevice(status, hidDevices, profile);
  }
  return statuses;
}

}  // namespace ob
