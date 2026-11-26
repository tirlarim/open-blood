module;

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cfgmgr32.h>
#include <initguid.h>
#include <devpkey.h>

module ob;

namespace ob {
namespace {

[[nodiscard]] std::optional<u16> hexField(const std::wstring_view id, const std::wstring_view key) {
  const auto start = id.find(key);
  if (start == std::wstring_view::npos || id.size() < start + key.size() + 4) {
    return std::nullopt;
  }
  u16 value = 0;
  for (const auto digit : id.substr(start + key.size(), 4)) {
    value = static_cast<u16>(value << 4u);
    if (digit >= L'0' && digit <= L'9') {
      value |= static_cast<u16>(digit - L'0');
    } else if (digit >= L'A' && digit <= L'F') {
      value |= static_cast<u16>(digit - L'A' + 10);
    } else if (digit >= L'a' && digit <= L'f') {
      value |= static_cast<u16>(digit - L'a' + 10);
    } else {
      return std::nullopt;
    }
  }
  return value;
}

[[nodiscard]] std::string utf8(const std::wstring_view text) {
  if (text.empty()) {
    return {};
  }
  const auto length = static_cast<int>(text.size());
  const auto size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
  std::string result(static_cast<usize>(std::max(size, 0)), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), size, nullptr, nullptr);
  return result;
}

[[nodiscard]] std::string productName(const DEVINST node) {
  DEVPROPTYPE type{};
  std::array<wchar_t, 256> name{};
  ULONG size = static_cast<ULONG>(name.size() * sizeof(wchar_t));
  if (CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_BusReportedDeviceDesc, &type, reinterpret_cast<PBYTE>(name.data()), &size, 0) !=
          CR_SUCCESS ||
      type != DEVPROP_TYPE_STRING) {
    return {};
  }
  return utf8(name.data());
}

// Windows records when the device node last arrived, so a re-enumerated device gets a new value.
[[nodiscard]] std::optional<u64> lastArrival(const DEVINST node) {
  DEVPROPTYPE type{};
  FILETIME arrival{};
  ULONG size = sizeof(arrival);
  if (CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_LastArrivalDate, &type, reinterpret_cast<PBYTE>(&arrival), &size, 0) !=
          CR_SUCCESS ||
      type != DEVPROP_TYPE_FILETIME) {
    return std::nullopt;
  }
  return static_cast<u64>(arrival.dwHighDateTime) << 32u | arrival.dwLowDateTime;
}

}  // namespace

std::vector<UsbDevice> enumerateUsbDevices() {
  constexpr ULONG flags = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
  std::wstring ids;
  for (;;) {
    ULONG length = 0;
    if (const auto result = CM_Get_Device_ID_List_SizeW(&length, L"USB", flags); result != CR_SUCCESS) {
      throw DeviceError("Enumerating USB devices failed with configuration manager error {}.", result);
    }
    ids.assign(length, L'\0');
    const auto result = CM_Get_Device_ID_ListW(L"USB", ids.data(), length, flags);
    if (result == CR_SUCCESS) {
      break;
    }
    // A device arrived between the two calls.
    if (result != CR_BUFFER_SMALL) {
      throw DeviceError("Enumerating USB devices failed with configuration manager error {}.", result);
    }
  }

  std::vector<UsbDevice> usbDevices;
  for (std::wstring_view rest{ids}; !rest.empty() && rest.front() != L'\0';) {
    const auto id = rest.substr(0, rest.find(L'\0'));
    rest.remove_prefix(std::min(rest.size(), id.size() + 1));
    // Interfaces of composite devices, such as `USB\VID_09DA&PID_5575&MI_02\...`, are not devices.
    if (id.contains(L"&MI_")) {
      continue;
    }
    const auto vendor = hexField(id, L"VID_");
    const auto product = hexField(id, L"PID_");
    if (!vendor || !product) {
      continue;
    }
    const std::wstring instance{id};
    DEVINST node{};
    if (CM_Locate_DevNodeW(&node, const_cast<DEVINSTID_W>(instance.c_str()), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
      continue;
    }
    usbDevices.push_back({
        .vendorId = *vendor,
        .productId = *product,
        .locationId = devNodeLocationId(node),
        .connectionId = lastArrival(node),
        .product = productName(node),
    });
  }
  return usbDevices;
}

}  // namespace ob
