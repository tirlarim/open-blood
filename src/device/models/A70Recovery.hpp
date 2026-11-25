#pragma once

#include "A70.hpp"
#include "device/Config.hpp"
#include <array>
#include <chrono>
#include <cstddef>
#include <string_view>
#include <utility>

namespace ob {

inline constexpr HidReport kA70EnterBootloaderReport{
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
inline constexpr auto kA70EnterBootloaderSettleTime = std::chrono::milliseconds{850};

enum class A70RecoveryMode : u8 {
  key,
  click,
};

struct A70RecoveryProfile {
  std::string_view argument;
  std::string_view name;
  std::string_view firmwareFile;
  std::string_view firmwareSha256;
  std::string_view reportsSha256;
  u16 configurationUsage;
  u8 firmwareVersion;
};

inline constexpr std::array kA70RecoveryProfiles{
    A70RecoveryProfile{
        .argument = "key",
        .name = "Key Programming",
        .firmwareFile = "A60cir_P3332A_4EC_0_13.sn8encode5",
        .firmwareSha256 = "0bf2967f6b9a268ce87dd3b1a9dad48f4c90fc953c6756932ff2ac2119656464",
        .reportsSha256 = "6c5466a3d666c3d4a9e9e82979569c9f38ff2ac278d05996698886a9fcd7e3ef",
        .configurationUsage = kA70KeyProgrammingFlash.configurationUsage,
        .firmwareVersion = kA70KeyProgrammingFlash.firmwareVersion,
    },
    A70RecoveryProfile{
        .argument = "click",
        .name = "Click Programming",
        .firmwareFile = "A60cir_P3332A_4EC_3_13.sn8encode5",
        .firmwareSha256 = "8bd024ac4184cd5ca33f221afbec24cc098dcda1569767467edb50978802db49",
        .reportsSha256 = "5690b12e0e9b1564b9f98fc5a7add6cac654d1c802e2bb48e937f92532fc2524",
        .configurationUsage = kA70ClickProgrammingFlash.configurationUsage,
        .firmwareVersion = kA70ClickProgrammingFlash.firmwareVersion,
    },
};

[[nodiscard]] constexpr const A70RecoveryProfile& recoveryProfile(const A70RecoveryMode mode) {
  return kA70RecoveryProfiles.at(std::to_underlying(mode));
}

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
inline constexpr usize kA70RecoveryEncodedBodySize = 0x8100;
inline constexpr usize kWorkShopFirmwareSeedSize = 4;
inline constexpr usize kA70RecoveryImageHeaderSize = 0x100;
inline constexpr u16 kA70RecoveryFirstWord = 0x0100;
inline constexpr u16 kA70RecoveryEndWord = 0x3e00;
inline constexpr u16 kA70RecoverySectorWords = 128;
inline constexpr u16 kA70RecoveryBlockWords = 16;
inline constexpr usize kA70RecoveryBlockCount = (kA70RecoveryEndWord - kA70RecoveryFirstWord) / kA70RecoveryBlockWords;
inline constexpr usize kA70RecoveryBlocksPerSector = kA70RecoverySectorWords / kA70RecoveryBlockWords;
static_assert(kA70RecoveryFirstWord % kA70RecoverySectorWords == 0 && kA70RecoveryEndWord % kA70RecoverySectorWords == 0);
inline constexpr usize kA70RecoveryLowProductIdWord = 0x0528;
inline constexpr usize kA70RecoveryHighProductIdWord = 0x0529;
inline constexpr u16 kA70RecoveryCommitMarker = 0xa4a4;
inline constexpr std::byte kBootloaderReadHardware{0x06};
inline constexpr std::byte kBootloaderReadSignature{0x04};
inline constexpr std::array kA70BootloaderHardware{std::byte{0x0f}, std::byte{0x4a}};
inline constexpr std::array kA70BootloaderSignature{std::byte{0xf3}, std::byte{0x8c}, std::byte{0x6a}, std::byte{0x50}};
inline constexpr usize kBootloaderSignatureReads = 2;
inline constexpr std::byte kBootloaderWrite{0x01};
inline constexpr std::byte kBootloaderWriteBlock{0x78};
inline constexpr std::byte kBootloaderWriteMode{0x60};
inline constexpr std::byte kBootloaderEraseSector{0x80};
inline constexpr usize kRecoveryRetries = 3;
inline constexpr auto kBootloaderReconnectTimeout = std::chrono::seconds{2};
inline constexpr auto kRecoveryReconnectTimeout = std::chrono::seconds{15};

}  // namespace ob
