export module ob:core.device.ButtonSlots;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

struct ButtonSlot {
  u8 id;
  std::byte value;
};

struct ButtonSlots {
  u16 firmwareFamily;
  std::array<ButtonSlot, kButtonSlotCount> slots;
};

[[nodiscard]] ButtonSlots readButtonSlots();

}  // namespace ob
