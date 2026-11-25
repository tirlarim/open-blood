#include "FirmwareRecovery.hpp"
#include "Error/DeviceError.hpp"
#include "commons/LittleEndian.hpp"
#include "models/A70.hpp"
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <fstream>

namespace ob {
namespace {

[[nodiscard]] std::string sha256(const std::span<const std::byte> bytes) {
  std::array<u8, CC_SHA256_DIGEST_LENGTH> digest{};
  CC_SHA256(bytes.data(), static_cast<CC_LONG>(bytes.size()), digest.data());
  std::string result;
  result.reserve(digest.size() * 2);
  for (const auto value : digest) {
    fmt::format_to(std::back_inserter(result), "{:02x}", value);
  }
  return result;
}

[[nodiscard]] HidReport bootloaderWriteHeader(const std::byte opcode, const u16 word, const std::byte flags) {
  return {
      kReportId,
      kBootloaderWrite,
      opcode,
      static_cast<std::byte>(word >> 8u),
      static_cast<std::byte>(word & 0xffu),
      flags,
  };
}

}  // namespace

A70RecoveryImage A70RecoveryImage::load(const std::filesystem::path& path, const A70RecoveryMode mode) {
  const auto& profile = recoveryProfile(mode);
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw DeviceError("Could not open recovery firmware {}.", path.string());
  }

  std::array<std::byte, kA70RecoveryEncodedBodySize + kWorkShopFirmwareSeedSize> encoded{};
  if (!file.read(reinterpret_cast<char*>(encoded.data()), encoded.size()) || file.peek() != std::char_traits<char>::eof() ||
      sha256(encoded) != profile.firmwareSha256) {
    throw DeviceError("Unsupported recovery firmware for {}. Expected the verified {} image.", profile.name, profile.firmwareFile);
  }

  // The WorkShop container is AES-128-ECB with an appended four-byte XOR seed.
  auto encrypted = std::span{encoded}.first<kA70RecoveryEncodedBodySize>();
  const auto seed = std::span{encoded}.last<kWorkShopFirmwareSeedSize>();
  for (usize offset = 0; offset < encrypted.size(); ++offset) {
    encrypted[offset] ^= seed[offset % seed.size()];
  }
  std::array<std::byte, kA70RecoveryEncodedBodySize> decoded{};
  usize written = 0;
  const auto result = CCCrypt(
      kCCDecrypt,
      kCCAlgorithmAES,
      kCCOptionECBMode,
      kWorkShopFirmwareContainerKey.data(),
      kWorkShopFirmwareContainerKey.size(),
      nullptr,
      encrypted.data(),
      encrypted.size(),
      decoded.data(),
      decoded.size(),
      &written);
  if (result != kCCSuccess || written != decoded.size()) {
    throw DeviceError("Could not decode the verified A70 recovery firmware.");
  }

  std::span flash = std::span{decoded}.subspan<kA70RecoveryImageHeaderSize>();
  // WorkShop stages the image with an erased validity marker and the normal USB PID.
  storeLittleEndianWord(flash, kA70RecoveryFirstWord * kFlashWordSize, 0xffff);
  flash[kA70RecoveryLowProductIdWord * kFlashWordSize] = static_cast<std::byte>(kA70Profile.normalProductId & 0xffu);
  flash[kA70RecoveryHighProductIdWord * kFlashWordSize] = static_cast<std::byte>(kA70Profile.normalProductId >> 8u);

  std::vector<HidReport> reports;
  reports.reserve(kA70RecoveryBlockCount + 2);
  for (u16 word = kA70RecoveryFirstWord; word < kA70RecoveryEndWord; word += kA70RecoveryBlockWords) {
    const auto flags = word % kA70RecoverySectorWords == 0 ? kBootloaderWriteMode | kBootloaderEraseSector : kBootloaderWriteMode;
    auto report = bootloaderWriteHeader(kBootloaderWriteBlock, word, flags);
    const auto block = flash.subspan(word * kFlashWordSize, kA70RecoveryBlockWords * kFlashWordSize);
    std::ranges::copy(block, report.begin() + kFlashHeaderSize);
    reports.push_back(report);
  }
  auto commit = bootloaderWriteHeader(std::byte{}, kA70RecoveryFirstWord, kBootloaderWriteMode);
  storeLittleEndianWord(commit, kFlashHeaderSize, kA70RecoveryCommitMarker);
  reports.push_back(commit);
  reports.push_back({kReportId, kRestartDevice});

  if (sha256(std::as_bytes(std::span{reports})) != profile.reportsSha256) {
    throw DeviceError("The generated recovery reports do not match the verified WorkShop capture.");
  }
  return A70RecoveryImage(std::move(reports), mode);
}

}  // namespace ob
