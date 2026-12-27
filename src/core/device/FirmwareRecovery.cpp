module;

#include <absl/cleanup/cleanup.h>
#include <mbedtls/aes.h>
#include <mbedtls/sha256.h>

module ob;

namespace ob {
namespace {

inline constexpr usize kSha256DigestSize = 32;
inline constexpr usize kAesBlockSize = 16;

[[nodiscard]] std::array<u8, kSha256DigestSize> sha256(const std::span<const std::byte> bytes) {
  std::array<u8, kSha256DigestSize> digest{};
  if (mbedtls_sha256(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), digest.data(), 0) != 0) {
    throw DeviceError("Could not compute a SHA-256 digest.");
  }
  return digest;
}

// Decrypts whole AES-ECB blocks without padding.
[[nodiscard]] bool decryptAesEcb(const std::span<const u8> key, const std::span<const std::byte> input, const std::span<std::byte> output) {
  if (input.size() != output.size() || input.size() % kAesBlockSize != 0) {
    return false;
  }
  mbedtls_aes_context context;
  mbedtls_aes_init(&context);
  const auto release = absl::Cleanup([&] { mbedtls_aes_free(&context); });
  if (mbedtls_aes_setkey_dec(&context, key.data(), static_cast<unsigned>(key.size() * 8)) != 0) {
    return false;
  }
  for (usize offset = 0; offset < input.size(); offset += kAesBlockSize) {
    const auto* block = reinterpret_cast<const unsigned char*>(input.data() + offset);
    if (mbedtls_aes_crypt_ecb(&context, MBEDTLS_AES_DECRYPT, block, reinterpret_cast<unsigned char*>(output.data() + offset)) != 0) {
      return false;
    }
  }
  return true;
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

// Returns the block report and its byte that carry a flash word's low byte.
[[nodiscard]] std::pair<usize, usize> recoveryReportByte(const usize word) {
  const auto offset = word - kSn8RecoveryFirstWord;
  return {offset / kSn8RecoveryBlockWords, kFlashHeaderSize + offset % kSn8RecoveryBlockWords * kFlashWordSize};
}

}  // namespace

u16 usbProductIdForMouseId(const u16 mouseId) {
  // WorkShop 8 sub_44157C: the top two bits select 1, 3, 5, or 7 as the first digit.
  const u32 id = mouseId;
  auto productId = static_cast<u16>((0x1000u + ((id >> 14u) << 13u)) | ((id - 0x777eu) & 0x0fffu));
  for (const auto& [computed, replacement] : kUsbProductIdReplacements) {
    if (productId == computed) {
      productId = replacement;
    }
  }
  return productId;
}

std::vector<HidReport> RecoveryImage::reportsFor(const u16 productId) const {
  std::vector reports(reports_.begin(), reports_.end());
  const auto [lowReport, lowByte] = recoveryReportByte(kSn8RecoveryLowProductIdWord);
  const auto [highReport, highByte] = recoveryReportByte(kSn8RecoveryHighProductIdWord);
  reports[lowReport][lowByte] = static_cast<std::byte>(productId & 0xffu);
  reports[highReport][highByte] = static_cast<std::byte>(productId >> 8u);
  return reports;
}

RecoveryImage RecoveryImage::patched(const FirmwarePatch& patch) const {
  if (patch_) {
    throw DeviceError("The firmware image already has the {} patch.", patch_->argument);
  }
  auto image = *this;
  for (const auto& [word, original, replacement] : patch.words) {
    if (word <= kSn8RecoveryFirstWord || word >= kSn8RecoveryEndWord || word == kSn8RecoveryLowProductIdWord ||
        word == kSn8RecoveryHighProductIdWord) {
      throw DeviceError("The {} patch changes flash word 0x{:04x}, which recovery does not write.", patch.argument, word);
    }
    const auto [report, byte] = recoveryReportByte(word);
    const auto words = std::span{image.reports_[report]}.subspan(byte, kFlashWordSize);
    if (std::cmp_not_equal(littleEndianWord(words, 0), original)) {
      throw DeviceError(
          "The {} patch does not fit {} firmware: word 0x{:04x} is 0x{:04x}, not 0x{:04x}.",
          patch.argument,
          modeName(),
          word,
          littleEndianWord(words, 0),
          original);
    }
    storeLittleEndianWord(words, 0, replacement);
  }
  image.patch_ = &patch;
  return image;
}

std::vector<std::byte> decodeSn8Image(const std::span<const std::byte> contents, const std::string_view name) {
  if (contents.size() < kSn8RecoveryImageHeaderSize + kWorkShopFirmwareSeedSize ||
      (contents.size() - kWorkShopFirmwareSeedSize) % kAesBlockSize != 0) {
    throw DeviceError("Unexpected firmware image size for {}.", name);
  }
  // The WorkShop container is AES-128-ECB with an appended four-byte XOR seed.
  std::vector<std::byte> encrypted(contents.begin(), contents.end() - kWorkShopFirmwareSeedSize);
  const auto seed = contents.last<kWorkShopFirmwareSeedSize>();
  for (usize offset = 0; offset < encrypted.size(); ++offset) {
    encrypted[offset] ^= seed[offset % seed.size()];
  }
  std::vector<std::byte> decoded(encrypted.size());
  if (!decryptAesEcb(kWorkShopFirmwareContainerKey, encrypted, decoded) ||
      std::ranges::any_of(std::span{decoded}.first(kSn8RecoveryImageHeaderSize), [](const std::byte value) { return value != std::byte{}; })) {
    throw DeviceError("Could not decode the firmware image {}.", name);
  }
  decoded.erase(decoded.begin(), decoded.begin() + kSn8RecoveryImageHeaderSize);
  return decoded;
}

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

  auto image = decodeSn8Image(encoded, name);
  const std::span flash{image};
  // WorkShop stages the image with an erased validity marker and the normal USB PID. The reports are
  // checked against its capture with the captured mouse's PID; writeRecoveryFirmware uses the connected mouse's.
  storeLittleEndianWord(flash, kSn8RecoveryFirstWord * kFlashWordSize, 0xffff);
  // Each word of the descriptor holds one of its bytes.
  const auto factoryProductId = static_cast<u16>(
      std::to_integer<u16>(flash[kSn8RecoveryLowProductIdWord * kFlashWordSize]) |
      std::to_integer<u16>(flash[kSn8RecoveryHighProductIdWord * kFlashWordSize]) << 8u);
  flash[kSn8RecoveryLowProductIdWord * kFlashWordSize] = static_cast<std::byte>(kSn8RecoveryCapturedProductId & 0xffu);
  flash[kSn8RecoveryHighProductIdWord * kFlashWordSize] = static_cast<std::byte>(kSn8RecoveryCapturedProductId >> 8u);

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
  return RecoveryImage(std::move(reports), factoryProductId, *target, *layout);
}

}  // namespace ob
