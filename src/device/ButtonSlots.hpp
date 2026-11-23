#pragma once

#include "Config.hpp"
#include <array>
#include <cstddef>
#include <types/types.h>

namespace ob {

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
