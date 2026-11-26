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

inline constexpr usize kMaxLocationPorts = 6;
inline constexpr u32 kMaxLocationPort = 0xf;
inline constexpr std::wstring_view kPortPrefix = L"#USB(";

[[nodiscard]] u8 controllerByte(const std::wstring_view controller) {
  // FNV-1a folded to one byte: equal for the same host controller across reconnects.
  u32 hash = 2166136261u;
  for (const auto character : controller) {
    hash = (hash ^ static_cast<u32>(character)) * 16777619u;
  }
  return static_cast<u8>(hash ^ hash >> 8u ^ hash >> 16u ^ hash >> 24u);
}

[[nodiscard]] std::optional<std::wstring> deviceId(const DEVINST node) {
  std::array<wchar_t, MAX_DEVICE_ID_LEN + 1> id{};
  if (CM_Get_Device_IDW(node, id.data(), static_cast<ULONG>(id.size()), 0) != CR_SUCCESS) {
    return std::nullopt;
  }
  return std::wstring{id.data()};
}

}  // namespace

std::optional<u32> devNodeLocationId(const u32 node) {
  DEVPROPTYPE type{};
  ULONG size = 0;
  if (CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_LocationPaths, &type, nullptr, &size, 0) != CR_BUFFER_SMALL ||
      type != DEVPROP_TYPE_STRING_LIST) {
    return std::nullopt;
  }
  std::wstring paths(size / sizeof(wchar_t) + 1, L'\0');
  if (CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_LocationPaths, &type, reinterpret_cast<PBYTE>(paths.data()), &size, 0) !=
      CR_SUCCESS) {
    return std::nullopt;
  }
  // The property lists several equivalent paths; one of them names the USB ports.
  for (std::wstring_view rest{paths}; !rest.empty() && rest.front() != L'\0';) {
    const auto path = rest.substr(0, rest.find(L'\0'));
    if (const auto location = usbLocationId(path)) {
      return location;
    }
    rest.remove_prefix(std::min(rest.size(), path.size() + 1));
  }
  return std::nullopt;
}

std::optional<u32> usbLocationId(const std::wstring_view locationPath) {
  const auto firstPort = locationPath.find(kPortPrefix);
  if (firstPort == std::wstring_view::npos) {
    return std::nullopt;
  }
  u32 location = static_cast<u32>(controllerByte(locationPath.substr(0, firstPort))) << 24u;
  usize depth = 0;
  for (auto rest = locationPath.substr(firstPort); !rest.empty();) {
    if (!rest.starts_with(kPortPrefix)) {
      return std::nullopt;
    }
    rest.remove_prefix(kPortPrefix.size());
    const auto end = rest.find(L')');
    if (end == std::wstring_view::npos || end == 0) {
      return std::nullopt;
    }
    u32 port = 0;
    for (const auto digit : rest.substr(0, end)) {
      if (digit < L'0' || digit > L'9' || port > kMaxLocationPort) {
        return std::nullopt;
      }
      port = port * 10 + static_cast<u32>(digit - L'0');
    }
    if (port == 0 || port > kMaxLocationPort || depth == kMaxLocationPorts) {
      return std::nullopt;
    }
    location |= port << (20u - 4u * static_cast<u32>(depth));
    ++depth;
    rest.remove_prefix(end + 1);
  }
  return location;
}

std::optional<u32> hidLocationId(const std::string_view interfacePath) {
  const std::wstring path(interfacePath.begin(), interfacePath.end());
  std::array<wchar_t, MAX_DEVICE_ID_LEN + 1> instance{};
  DEVPROPTYPE type{};
  ULONG size = static_cast<ULONG>(instance.size() * sizeof(wchar_t));
  if (CM_Get_Device_Interface_PropertyW(
          path.c_str(), &DEVPKEY_Device_InstanceId, &type, reinterpret_cast<PBYTE>(instance.data()), &size, 0) != CR_SUCCESS ||
      type != DEVPROP_TYPE_STRING) {
    return std::nullopt;
  }
  DEVINST node{};
  if (CM_Locate_DevNodeW(&node, instance.data(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
    return std::nullopt;
  }
  // Walk from the HID collection through the USB interface to the USB device.
  for (;;) {
    if (const auto id = deviceId(node); id && id->starts_with(L"USB\\") && !id->contains(L"&MI_")) {
      return devNodeLocationId(node);
    }
    DEVINST parent{};
    if (CM_Get_Parent(&parent, node, 0) != CR_SUCCESS) {
      return std::nullopt;
    }
    node = parent;
  }
}

}  // namespace ob
