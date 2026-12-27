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
// The PID of the mouse in the WorkShop capture that the generated reports are checked against.
inline constexpr u16 kSn8RecoveryCapturedProductId = 0x5575;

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
inline constexpr std::byte kBootloaderWrite{0x01};
inline constexpr std::byte kBootloaderWriteBlock{0x78};
inline constexpr std::byte kBootloaderWriteMode{0x60};
inline constexpr std::byte kBootloaderEraseSector{0x80};
inline constexpr usize kRecoveryRetries = 3;
// The A70 loader makes the host reset its USB connection every few seconds, so
// an upload resumes from the interrupted sector as long as it keeps advancing.
inline constexpr usize kRecoveryStallLimit = 3;
inline constexpr usize kRecoveryAttemptLimit = 64;
// Windows installs the HID driver when the loader first appears, and a virtual
// machine attaches it only after the host releases it. The wait ends as soon as
// the loader opens.
inline constexpr auto kBootloaderReconnectTimeout = std::chrono::seconds{10};
inline constexpr auto kRecoveryReconnectTimeout = std::chrono::seconds{15};

// Decides whether an interrupted recovery upload reopens the loader and goes on.
class RecoveryRetries {
public:
  // Records an interruption of the attempt that started at `firstReport`, which
  // resumes at `resumeReport`. An attempt that completed a sector restores the
  // allowance of attempts without progress.
  [[nodiscard]] bool allowAfter(const usize firstReport, const usize resumeReport) {
    ++attempts_;
    stalls_ = resumeReport > firstReport ? 0 : stalls_ + 1;
    return stalls_ < kRecoveryStallLimit && attempts_ < kRecoveryAttemptLimit;
  }

private:
  usize attempts_{};
  usize stalls_{};
};

}  // namespace ob

namespace ob {

static_assert(kSn8RecoveryFirstWord % kSn8RecoverySectorWords == 0 && kSn8RecoveryEndWord % kSn8RecoverySectorWords == 0);

}  // namespace ob
