export module ob:core.device.Sn8RecoveryConfig;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

inline constexpr HidReport kEnterBootloaderReport{
    kReportId,
    std::byte{0x28},
    std::byte{0x01},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    std::byte{0x44},
    std::byte{0xf2},
};
inline constexpr auto kEnterBootloaderSettleTime = std::chrono::milliseconds{850};

inline constexpr std::array<u8, 16> kWorkShopFirmwareContainerKey{
    0x56,
    0x28,
    0xfa,
    0x96,
    0xcc,
    0xb5,
    0x19,
    0x8f,
    0x48,
    0x09,
    0x82,
    0x99,
    0xda,
    0x02,
    0xac,
    0x67,
};
inline constexpr usize kSn8RecoveryEncodedBodySize = 0x8100;
inline constexpr usize kWorkShopFirmwareSeedSize = 4;
inline constexpr usize kSn8RecoveryImageHeaderSize = 0x100;
inline constexpr u16 kSn8RecoveryFirstWord = 0x0100;
inline constexpr u16 kSn8RecoveryEndWord = 0x3e00;
inline constexpr u16 kSn8RecoverySectorWords = 128;
inline constexpr u16 kSn8RecoveryBlockWords = 16;
inline constexpr usize kSn8RecoveryBlockCount = (kSn8RecoveryEndWord - kSn8RecoveryFirstWord) / kSn8RecoveryBlockWords;
inline constexpr usize kSn8RecoveryBlocksPerSector = kSn8RecoverySectorWords / kSn8RecoveryBlockWords;
inline constexpr usize kSn8RecoveryLowProductIdWord = 0x0528;
inline constexpr usize kSn8RecoveryHighProductIdWord = 0x0529;
inline constexpr u16 kSn8RecoveryCommitMarker = 0xa4a4;
inline constexpr std::byte kBootloaderReadHardware{0x06};
// Reads the mouse ID that WorkShop keeps at flash word 0x3ff4, outside the uploaded range.
inline constexpr std::byte kBootloaderReadMouseId{0x04};
inline constexpr usize kBootloaderMouseIdReads = 2;
inline constexpr usize kBootloaderMouseIdSize = 4;
inline constexpr u16 kErasedMouseIdWord = 0xffff;

// WorkShop replaces these computed PIDs, in order, with the PIDs that follow them. The pairs come from
// [StrictControl] in WorkShop's encrypted ini/UsbID.txt. WorkShop applies only the pairs whose replacement
// starts with 1, 3, 4, 5, or 7, so 09da:f6e3 and 09da:131b are not listed.
struct UsbProductIdReplacement {
  u16 computed;
  u16 replacement;
};
inline constexpr std::array kUsbProductIdReplacements{
    UsbProductIdReplacement{0x5499, 0x549a},
    UsbProductIdReplacement{0x3e74, 0x3e75},
    UsbProductIdReplacement{0x737c, 0x737d},
    UsbProductIdReplacement{0x52e6, 0x52e7},
    UsbProductIdReplacement{0x3495, 0x3496},
    UsbProductIdReplacement{0x13d8, 0x13d9},
    UsbProductIdReplacement{0x71a4, 0x72a5},
    UsbProductIdReplacement{0x3697, 0x36b8},
    UsbProductIdReplacement{0x7513, 0x75a7},
    UsbProductIdReplacement{0x339a, 0x38d5},
};
// A change to firmware words. Applying it requires the original value, so it fits only the image it was made for.
struct FirmwareWordPatch {
  u16 word;
  u16 original;
  u16 replacement;
};

struct FirmwarePatch {
  std::string_view argument;
  std::string_view label;
  std::span<const FirmwareWordPatch> words;
};

// A70 firmware 0x13 steps Neon Glare through a 7-color ROM palette at 0x1937 (routine 18d4). These words make it
// read the same 14-word layout from the active button record's lighting section, which routines 0818 and 0820
// locate for 0ace. The new subroutine sits in the zero-filled words after the code in both mode images.
inline constexpr std::array kProfilePaletteWords{
    FirmwareWordPatch{0x18de, 0x3419, 0xde00},  // B0MOV Y, #0x19 -> CALL 0x1e00
    FirmwareWordPatch{0x18df, 0x3337, 0x98e5},  // B0MOV Z, #0x37 -> JMP 0x18e5 (MOVC)
    FirmwareWordPatch{0x18e0, 0x0383, 0x0000},
    FirmwareWordPatch{0x18e1, 0x7a86, 0x0000},
    FirmwareWordPatch{0x18e2, 0x98e5, 0x0000},
    FirmwareWordPatch{0x18e3, 0x2d01, 0x0000},
    FirmwareWordPatch{0x18e4, 0x0384, 0x0000},
    FirmwareWordPatch{0x1e00, 0x0000, 0xc818},  // CALL 0x0818: is the custom record present?
    FirmwareWordPatch{0x1e01, 0x0000, 0x2d0a},  // MOV A, #0x0a: header word of the lighting section pointer
    FirmwareWordPatch{0x1e02, 0x0000, 0xc820},  // CALL 0x0820: Y:Z = lighting section
    FirmwareWordPatch{0x1e03, 0x0000, 0x1e3b},  // MOV A, 0x3b: palette word index (RBANK 1)
    FirmwareWordPatch{0x1e04, 0x0000, 0xc23a},  // CALL 0x023a: Y:Z += A
    FirmwareWordPatch{0x1e05, 0x0000, 0x0e00},  // RET
};
inline constexpr std::array kFirmwarePatches{
    FirmwarePatch{"profile-palette", "Neon Glare uses the 7 profile colors", kProfilePaletteWords},
};

inline constexpr std::byte kBootloaderWrite{0x01};
inline constexpr std::byte kBootloaderWriteBlock{0x78};
inline constexpr std::byte kBootloaderWriteMode{0x60};
inline constexpr std::byte kBootloaderEraseSector{0x80};
inline constexpr usize kRecoveryRetries = 3;
inline constexpr auto kBootloaderReconnectTimeout = std::chrono::seconds{2};
inline constexpr auto kRecoveryReconnectTimeout = std::chrono::seconds{15};

}  // namespace ob

namespace ob {

static_assert(kSn8RecoveryFirstWord % kSn8RecoverySectorWords == 0 && kSn8RecoveryEndWord % kSn8RecoverySectorWords == 0);

}  // namespace ob
