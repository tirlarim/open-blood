#include "FirmwareRecovery.hpp"
#include "DeviceCatalog.hpp"
#include "Sn8RecoveryConfig.hpp"
#include "core/commons/LittleEndian.hpp"
#include "error/DeviceError.hpp"
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <fstream>

namespace ob {
namespace {

[[nodiscard]] std::array<u8, CC_SHA256_DIGEST_LENGTH> sha256(const std::span<const std::byte> bytes) {
  std::array<u8, CC_SHA256_DIGEST_LENGTH> digest{};
  CC_SHA256(bytes.data(), static_cast<CC_LONG>(bytes.size()), digest.data());
  return digest;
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

RecoveryImage RecoveryImage::load(const DeviceCatalog& catalog, const fs::path& path, const FlashFormat mode) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw DeviceError("Could not open recovery firmware {}.", path.string());
  }
  std::vector<std::byte> contents(kSn8RecoveryEncodedBodySize + kWorkShopFirmwareSeedSize + 1);
  file.read(reinterpret_cast<char*>(contents.data()), static_cast<std::streamsize>(contents.size()));
  contents.resize(static_cast<usize>(file.gcount()));
  return decode(catalog, contents, mode, path.string());
}

RecoveryImage RecoveryImage::decode(
    const DeviceCatalog& catalog,
    const std::span<const std::byte> contents,
    const FlashFormat mode,
    const std::string_view name) {
  std::array<std::byte, kSn8RecoveryEncodedBodySize + kWorkShopFirmwareSeedSize> encoded{};
  if (contents.size() != encoded.size()) {
    throw DeviceError("Unexpected recovery image size for {}.", name);
  }
  std::ranges::copy(contents, encoded.begin());
  const auto digest = sha256(encoded);
  const DeviceProfile* target = nullptr;
  const FlashLayout* layout = nullptr;
  for (const auto& profile : catalog.profiles()) {
    for (const auto& candidate : profile.flashLayouts) {
      if (candidate.format != mode || !candidate.recoveryImage || candidate.recoveryImage->sha256 != digest) {
        continue;
      }
      if (target) {
        throw DeviceError("The recovery image matches multiple catalog targets.");
      }
      target = &profile;
      layout = &candidate;
    }
  }
  if (!target || layout->wordCount < kSn8RecoveryEndWord) {
    throw DeviceError("No verified recovery layout matches {} for the selected programming mode.", name);
  }

  // The WorkShop container is AES-128-ECB with an appended four-byte XOR seed.
  auto encrypted = std::span{encoded}.first<kSn8RecoveryEncodedBodySize>();
  const auto seed = std::span{encoded}.last<kWorkShopFirmwareSeedSize>();
  for (usize offset = 0; offset < encrypted.size(); ++offset) {
    encrypted[offset] ^= seed[offset % seed.size()];
  }
  std::array<std::byte, kSn8RecoveryEncodedBodySize> decoded{};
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
    throw DeviceError("Could not decode the verified {} recovery firmware.", target->modelName);
  }

  std::span flash = std::span{decoded}.subspan<kSn8RecoveryImageHeaderSize>();
  // WorkShop stages the image with an erased validity marker and the normal USB PID.
  storeLittleEndianWord(flash, kSn8RecoveryFirstWord * kFlashWordSize, 0xffff);
  flash[kSn8RecoveryLowProductIdWord * kFlashWordSize] = static_cast<std::byte>(target->normalProductId & 0xffu);
  flash[kSn8RecoveryHighProductIdWord * kFlashWordSize] = static_cast<std::byte>(target->normalProductId >> 8u);

  std::vector<HidReport> reports;
  reports.reserve(kSn8RecoveryBlockCount + 2);
  for (u16 word = kSn8RecoveryFirstWord; word < kSn8RecoveryEndWord; word += kSn8RecoveryBlockWords) {
    const auto flags = word % kSn8RecoverySectorWords == 0 ? kBootloaderWriteMode | kBootloaderEraseSector : kBootloaderWriteMode;
    auto report = bootloaderWriteHeader(kBootloaderWriteBlock, word, flags);
    const auto block = flash.subspan(word * kFlashWordSize, kSn8RecoveryBlockWords * kFlashWordSize);
    std::ranges::copy(block, report.begin() + kFlashHeaderSize);
    reports.push_back(report);
  }
  auto commit = bootloaderWriteHeader(std::byte{}, kSn8RecoveryFirstWord, kBootloaderWriteMode);
  storeLittleEndianWord(commit, kFlashHeaderSize, kSn8RecoveryCommitMarker);
  reports.push_back(commit);
  reports.push_back({kReportId, kRestartDevice});

  if (sha256(std::as_bytes(std::span{reports})) != layout->recoveryImage->reportsSha256) {
    throw DeviceError("The generated recovery reports for {} do not match the verified WorkShop capture.", layout->recoveryImage->file);
  }
  return RecoveryImage(std::move(reports), *target, *layout);
}

}  // namespace ob
