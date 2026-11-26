// The version 1 JSON request protocol that local services expose to GUI clients.
export module ob:core.application.ServiceRequests;

import std;
import foundation;

export namespace ob {

inline constexpr u8 kServiceProtocolVersion = 1;
inline constexpr usize kMaxServiceRequestBytes = 64 * 1024;

// What the hosting service provides to request handling.
struct ServiceHost {
  // Returns true after the client disconnects. Device operations stop at their next check.
  std::function<bool()> cancelled;
  // Reports whether the system lets the service receive HID input. Only macOS gates this,
  // through Input Monitoring; without a check, devices.scan reports access as granted.
  std::function<bool()> inputAccessGranted;
};

// Handles one UTF-8 JSON request and returns the JSON response. Failures become error
// responses, so this never throws. Run requests one at a time on the thread that owns HID.
[[nodiscard]] std::string handleServiceRequest(std::string_view request, const ServiceHost& host);

}  // namespace ob
