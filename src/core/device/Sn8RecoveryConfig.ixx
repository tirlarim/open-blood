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
inline constexpr std::byte kBootloaderReadSignature{0x04};
inline constexpr usize kBootloaderSignatureReads = 2;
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
