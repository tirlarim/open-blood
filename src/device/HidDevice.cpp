#include "pch.h"
#include "HidDevice.hpp"
#include "ButtonAssignments.hpp"
#include "ButtonSlots.hpp"
#include "ClickProgramming.hpp"
#include "CpiProfile.hpp"
#include "Error/DeviceError.hpp"
#include "FirmwareRecovery.hpp"
#include "KeyResponse.hpp"
#include "Lighting.hpp"
#include "ProfileRecord.hpp"
#include "SensorCalibration.hpp"
#include "Status.hpp"
#include "commons/LittleEndian.hpp"
#include <absl/cleanup/cleanup.h>
#include <mach/mach_error.h>
#include <thread>
#include <utility>

namespace ob {
namespace {

struct LiveStatusCapture {
  std::optional<LiveCpiStatus> status;
  std::byte statusFlagsMask;
};

void receiveLiveCpiStatus(
    void* context,
    const IOReturn result,
    void*,
    const IOHIDReportType type,
    const u32 reportId,
    u8* report,
    const CFIndex length) {
  if (result != kIOReturnSuccess || type != kIOHIDReportTypeInput || reportId != std::to_integer<u32>(kReportId) || report == nullptr ||
      length != static_cast<CFIndex>(kReportSize)) {
    return;
  }
  auto& capture = *static_cast<LiveStatusCapture*>(context);
  if (const auto status = decodeLiveCpiStatus(std::as_bytes(std::span{report, kReportSize}), capture.statusFlagsMask)) {
    capture.status = status;
    CFRunLoopStop(CFRunLoopGetCurrent());
  }
}

void checkCancellation(const std::function<bool()>& cancelled) {
  if (cancelled && cancelled()) {
    throw DeviceError("Flash read interrupted.");
  }
}

}  // namespace

IokitError iokitError(std::string_view operation, const IOReturn result) {
  const char* message = mach_error_string(result);
  return IokitError(result, fmt::format("{}: {} (0x{:08x})", operation, message ? message : "IOKit error", static_cast<u32>(result)));
}

bool isHidConnectionInterrupted(const IOReturn result) {
  return result == kIOReturnNotReady || result == kIOReturnNoDevice || result == kIOReturnOffline;
}

HidDevice::HidDevice(IOHIDDeviceRef device, const u16 usage) : device_(device), usage_(usage) {
  const auto result = IOHIDDeviceOpen(device_, kIOHIDOptionsTypeNone);
  if (result != kIOReturnSuccess) {
    throw iokitError("Opening the HID configuration interface", result);
  }
}

HidDevice::~HidDevice() {
  IOHIDDeviceClose(device_, kIOHIDOptionsTypeNone);
}

IOReturn HidDevice::setFeature(const HidReport& request) const {
  constexpr auto reportId = std::to_integer<CFIndex>(kReportId);
  return IOHIDDeviceSetReport(device_, kIOHIDReportTypeFeature, reportId, reinterpret_cast<const u8*>(request.data()), request.size());
}

void HidDevice::sendFeature(const HidReport& request) const {
  const auto result = setFeature(request);
  if (result != kIOReturnSuccess) {
    throw iokitError("Sending a HID feature report", result);
  }
}

HidReport HidDevice::exchange(const HidReport& request) const {
  sendFeature(request);
  constexpr auto reportId = std::to_integer<CFIndex>(kReportId);
  HidReport reply{};
  CFIndex size = reply.size();
  const auto result = IOHIDDeviceGetReport(device_, kIOHIDReportTypeFeature, reportId, reinterpret_cast<u8*>(reply.data()), &size);
  if (result != kIOReturnSuccess) {
    throw iokitError("Reading a HID feature reply", result);
  }
  if (std::cmp_not_equal(size, reply.size()) || reply[0] != kReportId || reply[1] != request[1]) {
    throw DeviceError("The HID reply to opcode 0x{:02x} has an unexpected length or header.", std::to_integer<u8>(request[1]));
  }
  return reply;
}

HidReport HidDevice::readConfiguration(const DeviceProfile& profile) const {
  const auto reply = exchange({kReportId, kReadConfiguration});
  const auto family = littleEndianWord(reply, kFirmwareFamilyOffset);
  if (family != profile.firmwareFamily) {
    throw DeviceError("Unexpected firmware family: 0x{:04x}.", family);
  }
  return reply;
}

DeviceIdentity HidDevice::readIdentity(const DeviceProfile& profile) const {
  const auto info = exchange({kReportId, kReadDeviceInfo});
  if (littleEndianWord(info, kConfigurationUsageOffset) != usage_) {
    throw DeviceError("The device reported a different configuration usage.");
  }

  const auto configuration = readConfiguration(profile);
  return DeviceIdentity{
      .modelName = std::string{profile.modelName},
      .configurationPage = profile.configurationPage,
      .configurationUsage = usage_,
      .firmwareFamily = littleEndianWord(configuration, kFirmwareFamilyOffset),
      .firmwareVersion = std::to_integer<u8>(info[kFirmwareVersionOffset]),
  };
}

ButtonSlots HidDevice::readButtonSlots(const DeviceProfile& profile) const {
  static_assert(kButtonSlotsOffset + kButtonSlotCount * kButtonSlotSize <= kReportSize);
  const auto configuration = readConfiguration(profile);
  ButtonSlots result{.firmwareFamily = littleEndianWord(configuration, kFirmwareFamilyOffset), .slots = {}};
  for (usize index = 0; index < result.slots.size(); ++index) {
    const usize offset = kButtonSlotsOffset + index * kButtonSlotSize;
    const auto id = std::to_integer<u8>(configuration[offset]);
    if (std::cmp_not_equal(id, kFirstButtonSlotId + index)) {
      throw DeviceError("Unexpected button slot ID 0x{:02x} at index {}.", id, index);
    }
    result.slots[index] = ButtonSlot{.id = id, .value = configuration[offset + 1]};
  }
  return result;
}

u8 HidDevice::activeButtonTable() const {
  const auto live = readLiveStatus(kLiveButtonTableStatusFlagsMask);
  if (!live || live->buttonTableIndex >= kButtonProfileLimit) {
    throw DeviceError("Could not read the active button profile. Release the mouse buttons and retry.");
  }
  return live->buttonTableIndex;
}

void HidDevice::applyButtonTable(const HidReport& report, const u8 tableIndex) const {
  sendFeature(report);
  if (activeButtonTable() != tableIndex) {
    throw DeviceError("The mouse did not report button profile {} as active after selection.", tableIndex + 1);
  }
}

ClickProgramming HidDevice::readClickProgramming(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::array<std::byte, kFactoryClickProfileWords * kFlashWordSize> factory{};
  std::array<std::byte, kMaxButtonProfileWords * kFlashWordSize> custom{};
  const std::array ranges{FlashRange{kFactoryClickProfileWord, factory}, FlashRange{kCustomButtonProfileWord, custom}};
  readFlash(profile, kA70ClickProgrammingFlash, ranges, cancelled);
  return decodeClickProgramming(factory, custom);
}

void HidDevice::saveClickProgramming(
    const DeviceProfile& profile,
    const ClickProgrammingChange& change,
    const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  const auto& flash = kA70ClickProgrammingFlash;
  readFlash(profile, flash, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, flash, header, cancelled);
  const auto updated = makeClickProgrammingRecord(original, change);
  saveCustomButtonProfile(profile, flash, original, updated, cancelled);

  auto apply = makeKeyResponseApplyReport(header);
  apply[kApplyButtonTableSelectOffset] = static_cast<std::byte>(kApplyButtonTableSelectFlag);
  try {
    sendFeature(apply);
  } catch (const DeviceError& error) {
    throw DeviceError("Click Programming was saved. Reconnect the mouse to apply it. {}", error.message());
  }
}

HidDevice::ButtonProfileRecord HidDevice::readButtonProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  if (std::to_integer<u8>(header.front()) == kCustomButtonProfileMarker) {
    return {.custom = true, .bytes = readCustomButtonProfile(profile, profile.flash, header, cancelled)};
  }
  std::vector<std::byte> factory(kFactoryButtonProfileReadWords * kFlashWordSize);
  readFlash(profile, std::array{FlashRange{kFactoryButtonProfileWord, factory}}, cancelled);
  return {.custom = false, .bytes = std::move(factory)};
}

ButtonAssignments HidDevice::readButtonAssignments(
    const DeviceProfile& profile,
    const std::optional<u8> tableIndex,
    const std::function<bool()>& cancelled) const {
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  const auto index = tableIndex ? *tableIndex : custom ? activeButtonTable() : u8{0};
  return decodeButtonAssignments(record, custom, index);
}

ButtonProfileStatus HidDevice::readButtonProfileStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  return decodeButtonProfileStatus(record, custom, activeButtonTable());
}

u8 HidDevice::saveButtonProfileCount(const DeviceProfile& profile, const u8 enabledCount, const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto updated = makeButtonProfileCountRecord(original, enabledCount);
  const auto currentIndex = activeButtonTable();
  const auto index = currentIndex < enabledCount ? currentIndex : u8{0};
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, profile.flash, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The enabled count is saved, but the live update could not be confirmed. {}", error.message());
  }
  return index;
}

std::optional<ButtonInput> HidDevice::readButtonProfileTrigger(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  return decodeButtonProfileTrigger(record, custom);
}

void HidDevice::saveButtonProfileTrigger(const DeviceProfile& profile, const ButtonInput input, const std::function<bool()>& cancelled)
    const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto updated = makeButtonProfileTriggerRecord(original, input);
  const auto index = activeButtonTable();
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, profile.flash, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The mouse trigger is saved, but the live update could not be confirmed. {}", error.message());
  }
}

void HidDevice::selectButtonProfile(const DeviceProfile& profile, const u8 tableIndex, const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  if (std::to_integer<u8>(header.front()) != kCustomButtonProfileMarker) {
    if (tableIndex != 0 || activeButtonTable() != 0) {
      throw DeviceError("Only button profile 1 is available with factory settings.");
    }
    return;
  }
  const auto record = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto report = makeButtonProfileSelectionReport(record, tableIndex);
  checkCancellation(cancelled);
  applyButtonTable(report, tableIndex);
}

void HidDevice::saveButtonAssignment(
    const DeviceProfile& profile,
    const ButtonInput input,
    const ButtonAction action,
    const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto index = activeButtonTable();
  const auto updated = makeButtonAssignmentRecord(original, index, input, action);
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, profile.flash, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The binding is saved, but the live update could not be confirmed. {}", error.message());
  }
}

HidReport HidDevice::readFlashWindow(const u16 address) const {
  const HidReport request{
      kReportId,
      kReadConfiguration,
      std::byte{},
      static_cast<std::byte>(address >> 8u),
      static_cast<std::byte>(address & 0xffu),
      kFlashWindowMode};
  const auto reply = exchange(request);
  if (!std::ranges::equal(std::span{request}.first(kFlashHeaderSize), std::span{reply}.first(kFlashHeaderSize))) {
    throw DeviceError("Unexpected flash reply header at word 0x{:04x}.", address);
  }
  return reply;
}

void HidDevice::setFlashReadAccess(const bool enabled) const {
  auto request = kFlashAccessRequest;
  request[kFlashHeaderSize] = static_cast<std::byte>(enabled);
  static_cast<void>(exchange(request));
}

void HidDevice::verifyFlashReadAccess(const bool enabled) const {
  const auto reply = readFlashWindow(kFlashAccessProbeAddress);
  const auto payload = std::span{reply}.subspan(kFlashHeaderSize);
  const bool readable = std::ranges::any_of(payload, [](const std::byte value) { return value != std::byte{}; });
  if (readable != enabled) {
    throw DeviceError("Flash read access was expected to be {}.", enabled ? "open" : "closed");
  }
}

void HidDevice::collectFlash(const FlashRange& range, const bool verify, const std::function<bool()>& cancelled) const {
  static_assert(kFlashWindowStride * kFlashWordSize <= kReportSize - kFlashHeaderSize);
  const auto image = range.bytes;
  usize covered = 0;
  for (usize start = 0; start < image.size(); start += kFlashWindowStride * kFlashWordSize) {
    checkCancellation(cancelled);
    const auto address = static_cast<u16>(range.address + start / kFlashWordSize);
    const auto reply = readFlashWindow(address);
    const auto length = std::min(kReportSize - kFlashHeaderSize, image.size() - start);
    const auto payload = std::span{reply}.subspan(kFlashHeaderSize, length);
    const auto window = image.subspan(start, length);
    // The first pass compares only the overlap. The second checks every byte.
    const auto compare = verify ? length : covered - start;
    if (!std::ranges::equal(window.first(compare), payload.first(compare))) {
      throw DeviceError("Flash reads disagree at word 0x{:04x}.", address);
    }
    if (!verify) {
      std::ranges::copy(payload.subspan(compare), window.subspan(compare).begin());
    }
    covered = start + length;
  }
}

void HidDevice::readFlash(const DeviceProfile& profile, const std::span<const FlashRange> ranges, const std::function<bool()>& cancelled)
    const {
  readFlash(profile, profile.flash, ranges, cancelled);
}

void HidDevice::readFlash(
    const DeviceProfile& profile,
    const FlashLayout& flash,
    const std::span<const FlashRange> ranges,
    const std::function<bool()>& cancelled) const {
  const auto identity = readIdentity(profile);
  if (identity.configurationUsage != flash.configurationUsage || identity.firmwareVersion != flash.firmwareVersion) {
    throw DeviceError(
        "Flash read requires usage 0x{:04x} and firmware 0x{:02x}. Found usage 0x{:04x} and firmware 0x{:02x}.",
        flash.configurationUsage,
        flash.firmwareVersion,
        identity.configurationUsage,
        identity.firmwareVersion);
  }

  for (const auto& range : ranges) {
    if (range.bytes.size() % kFlashWordSize != 0 || range.address + range.bytes.size() / kFlashWordSize > flash.wordCount) {
      throw DeviceError("Invalid flash range at word 0x{:04x}.", range.address);
    }
  }
  checkCancellation(cancelled);
  verifyFlashReadAccess(false);
  checkCancellation(cancelled);

  std::exception_ptr failure;
  try {
    setFlashReadAccess(true);
    verifyFlashReadAccess(true);
    for (const bool verify : {false, true}) {
      for (const auto& range : ranges) {
        collectFlash(range, verify, cancelled);
      }
    }
  } catch (...) {
    failure = std::current_exception();
  }

  // The device may have accepted the open request even if its reply failed.
  try {
    setFlashReadAccess(false);
    verifyFlashReadAccess(false);
  } catch (const DeviceError& error) {
    throw DeviceError("Could not confirm that flash read access closed. Reconnect the mouse. {}", error.message());
  }
  checkCancellation(cancelled);
  if (failure) {
    std::rethrow_exception(failure);
  }
}

std::vector<std::byte> HidDevice::readFlashBackup(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::vector<std::byte> image(profile.flash.wordCount * kFlashWordSize);
  const std::array ranges{FlashRange{0, image}};
  readFlash(profile, ranges, cancelled);
  return image;
}

void HidDevice::resetSettings(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::array<std::byte, kFlashWordSize> cpiMarker{};
  std::array<std::byte, kFlashWordSize> buttonMarker{};
  const std::array ranges{FlashRange{kCustomCpiWord, cpiMarker}, FlashRange{kCustomButtonProfileWord, buttonMarker}};
  readFlash(profile, ranges, cancelled);
  saveBrightness(profile, readActiveBrightness(), cancelled);
  checkCancellation(cancelled);

  // Finish both marker writes and the restart once the reset has started.
  for (const auto& range : ranges) {
    if (littleEndianWord(range.bytes, 0) != 0) {
      sendFeature(makeProfileMarkerReport(range.address, 0));
      std::this_thread::sleep_for(kProfileFlashSettleTime);
    }
  }
  readFlash(profile, ranges, {});
  if (littleEndianWord(cpiMarker, 0) != 0 || littleEndianWord(buttonMarker, 0) != 0) {
    throw DeviceError("Could not confirm that both custom profile markers cleared.");
  }
  restart();
}

void HidDevice::restart() const {
  const auto result = setFeature({kReportId, kRestartDevice});
  if (result != kIOReturnSuccess) {
    throw iokitError("Restarting the mouse", result);
  }
}

void HidDevice::requestA70Bootloader() const {
  sendFeature(kA70EnterBootloaderReport);
  std::this_thread::sleep_for(kA70EnterBootloaderSettleTime);
}

void HidDevice::verifyA70Bootloader() const {
  const auto hardware = exchange({kReportId, kBootloaderReadHardware});
  if (!std::ranges::equal(std::span{hardware}.subspan<kFlashHeaderSize, kA70BootloaderHardware.size()>(), kA70BootloaderHardware)) {
    throw DeviceError("The connected bootloader hardware does not match the verified A70.");
  }
  for (usize attempt = 0; attempt < kBootloaderSignatureReads; ++attempt) {
    const auto signature = exchange({kReportId, kBootloaderReadSignature});
    if (!std::ranges::equal(std::span{signature}.subspan<kFlashHeaderSize, kA70BootloaderSignature.size()>(), kA70BootloaderSignature)) {
      throw DeviceError("The connected bootloader signature does not match the verified A70.");
    }
  }
}

std::optional<RecoveryWriteInterruption>
HidDevice::writeRecoveryFirmware(const A70RecoveryImage& image, const usize firstReport, const std::function<bool()>& cancelled) const {
  verifyA70Bootloader();
  if (cancelled && cancelled()) {
    throw DeviceError("Recovery cancelled before the first flash write.");
  }

  // Complete the update once an erase has started. Never commit after a failed block.
  const auto reports = image.reports();
  for (usize index = firstReport; index + 1 < reports.size(); ++index) {
    const auto result = setFeature(reports[index]);
    if (isHidConnectionInterrupted(result)) {
      return RecoveryWriteInterruption{index, result};
    }
    if (result != kIOReturnSuccess) {
      throw iokitError(fmt::format("Recovery stopped at write report {} of {}", index + 1, reports.size() - 1), result);
    }
  }
  try {
    sendFeature(reports.back());
  } catch (const DeviceError& error) {
    // The bootloader may disconnect before the host receives the restart result.
    Logger::debug("{}", getExceptionChain(error));
  }
  return std::nullopt;
}

KeyResponse HidDevice::readSavedKeyResponse(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  KeyResponseHeader factory{};
  KeyResponseHeader custom{};
  const std::array ranges{FlashRange{kFactoryButtonProfileWord, factory}, FlashRange{kCustomButtonProfileWord, custom}};
  readFlash(profile, ranges, cancelled);
  return decodeKeyResponse(factory, custom);
}

std::vector<std::byte> HidDevice::readCustomButtonProfile(
    const DeviceProfile& profile,
    const FlashLayout& flash,
    const ButtonProfileHeader& header,
    const std::function<bool()>& cancelled) const {
  std::vector<std::byte> original(buttonProfileSize(header));
  readFlash(profile, flash, std::array{FlashRange{kCustomButtonProfileWord, original}}, cancelled);
  if (!std::ranges::equal(header, std::span{original}.first<kButtonProfileHeaderSize>())) {
    throw DeviceError("The custom button profile header changed while reading. Read the profile and retry.");
  }
  return original;
}

void HidDevice::saveCustomButtonProfile(
    const DeviceProfile& profile,
    const FlashLayout& flash,
    const std::span<const std::byte> original,
    const std::span<const std::byte> updated,
    const std::function<bool()>& cancelled) const {
  checkCancellation(cancelled);
  if (std::ranges::equal(original, updated)) {
    return;
  }
  std::vector<std::byte> image(buttonProfileWriteSize(std::max(original.size(), updated.size())));
  readFlash(profile, flash, std::array{FlashRange{kCustomButtonProfileWord, image}}, cancelled);
  if (!std::ranges::equal(original, std::span{image}.first(original.size()))) {
    throw DeviceError("The custom button profile changed before saving. Read the profile and retry.");
  }
  // The firmware erases a whole block on the first chunk written at its address.
  std::ranges::copy(updated, image.begin());
  verifyProfileHeader(kCustomButtonProfileWord, original);
  const auto reports = makeProfileWriteReports(kCustomButtonProfileWord, image, 2);
  std::vector<std::byte> readback(image.size());
  checkCancellation(cancelled);
  // Complete the flash transaction and verify the result before allowing interruption again.
  writeProfile(reports);
  readFlash(profile, flash, std::array{FlashRange{kCustomButtonProfileWord, readback}}, {});
  if (!std::ranges::equal(readback, image)) {
    throw DeviceError("The saved button profile or the rest of its flash block did not match the requested update.");
  }
}

void HidDevice::saveKeyResponse(const DeviceProfile& profile, const u8 milliseconds, const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto updated = makeKeyResponseRecord(original, milliseconds);
  saveCustomButtonProfile(profile, profile.flash, original, updated, cancelled);
  try {
    sendFeature(makeKeyResponseApplyReport(std::span{updated}.first<kButtonProfileHeaderSize>()));
  } catch (const DeviceError& error) {
    throw DeviceError("Key Response is saved, but the live update could not be sent. Reconnect the mouse. {}", error.message());
  }
}

u8 HidDevice::readActiveBrightness() const {
  return decodeBrightness(exchange({kReportId, kBrightness})[kBrightnessLevelOffset]);
}

LightingStatus HidDevice::readLighting(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::array<std::byte, kFlashWordSize> saved{};
  ButtonProfileHeader header{};
  const std::array ranges{FlashRange{kSavedBrightnessWord, saved}, FlashRange{kCustomButtonProfileWord, header}};
  readFlash(profile, ranges, cancelled);
  LightingStatus status{.activeBrightness = readActiveBrightness(), .savedBrightness = std::nullopt, .savedEffect = std::nullopt};
  if (const auto level = std::to_integer<u8>(saved.front()); level <= kMaxBrightness) {
    status.savedBrightness = level;
  }
  if (std::to_integer<u8>(header.front()) == kCustomButtonProfileMarker) {
    const auto record = readCustomButtonProfile(profile, profile.flash, header, cancelled);
    verifyCustomButtonProfile(record);
    status.savedEffect = decodeSavedLightingEffect(record);
  }
  return status;
}

void HidDevice::saveBrightness(const DeviceProfile& profile, const u8 level, const std::function<bool()>& cancelled) const {
  const auto request = makeBrightnessWriteReport(level);
  std::array<std::byte, kFlashWordSize> saved{};
  const std::array ranges{FlashRange{kSavedBrightnessWord, saved}};
  readFlash(profile, ranges, cancelled);
  const auto active = readActiveBrightness();
  checkCancellation(cancelled);
  if (active != level) {
    sendFeature(request);
    if (readActiveBrightness() != level) {
      throw DeviceError("The active brightness did not match the requested level {}.", level);
    }
  }
  if (saved.front() != static_cast<std::byte>(level)) {
    sendFeature({kReportId, kSaveSettings});
    readFlash(profile, ranges, {});
    if (saved.front() != static_cast<std::byte>(level)) {
      throw DeviceError("The saved brightness did not match level {} after applying it.", level);
    }
  }
}

void HidDevice::saveLightingEffect(const DeviceProfile& profile, const LightingEffect effect, const std::function<bool()>& cancelled)
    const {
  ButtonProfileHeader header{};
  readFlash(profile, std::array{FlashRange{kCustomButtonProfileWord, header}}, cancelled);
  const auto original = readCustomButtonProfile(profile, profile.flash, header, cancelled);
  const auto updated = makeLightingEffectRecord(original, effect);
  saveCustomButtonProfile(profile, profile.flash, original, updated, cancelled);
  try {
    sendFeature({kReportId, kReloadLightingEffect});
  } catch (const DeviceError& error) {
    throw DeviceError("The lighting effect is saved, but the live reload failed. Reconnect the mouse. {}", error.message());
  }
}

HidDevice::CpiRecords HidDevice::readCpiRecords(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::array<std::byte, kFlashWordSize> family{};
  std::array<std::byte, 2 * kFlashWordSize> signature{};
  CpiRecords records{};
  const std::array ranges{
      FlashRange{kFlashFamilyWord, family},
      FlashRange{kFlashSignatureWord, signature},
      FlashRange{kFactoryCpiWord, records.factory},
      FlashRange{kCustomCpiWord, records.custom}};
  readFlash(profile, ranges, cancelled);
  if (littleEndianWord(family, 0) != profile.firmwareFamily || littleEndianWord(signature, 0) != kFlashProfileMarker ||
      littleEndianWord(signature, kFlashWordSize) != profile.flash.firmwareVersion) {
    throw DeviceError("Unrecognized flash layout for the saved CPI profile.");
  }
  return records;
}

SavedCpiProfile HidDevice::readSavedCpiProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  return decodeSavedCpiProfile(records.factory, records.custom);
}

void HidDevice::selectCpiPreset(const DeviceProfile& profile, const usize presetIndex, const std::function<bool()>& cancelled) const {
  const auto report = makeCpiSelectionReport(readSavedCpiProfile(profile, cancelled), presetIndex);
  if (cancelled && cancelled()) {
    throw DeviceError("CPI preset selection interrupted.");
  }
  sendFeature(report);
  const auto live = readLiveCpiStatus();
  if (!live || live->presetIndex != presetIndex) {
    throw DeviceError("Could not confirm CPI preset {} after sending the selection.", presetIndex + 1);
  }
}

void HidDevice::setProfileWriteMode(const bool enabled) const {
  HidReport request{kReportId, kProfileWriteMode};
  request[kProfileWriteModeOffset] = static_cast<std::byte>(enabled);
  const auto reply = exchange(request);
  if (reply[kProfileWriteModeOffset] != request[kProfileWriteModeOffset]) {
    throw DeviceError("The mouse did not confirm {} profile write mode.", enabled ? "entering" : "leaving");
  }
}

void HidDevice::verifyProfileHeader(const u16 address, const std::span<const std::byte> expected) const {
  const HidReport request{kReportId, kProfileTransfer, {}, static_cast<std::byte>(address >> 8u), static_cast<std::byte>(address & 0xffu)};
  const auto reply = exchange(request);
  constexpr usize headerSize = kProfileDataWord * kFlashWordSize;
  if (!std::ranges::equal(std::span{reply}.first<kFlashHeaderSize>(), std::span{request}.first<kFlashHeaderSize>()) ||
      !std::ranges::equal(std::span{reply}.subspan<kFlashHeaderSize, headerSize>(), expected.first<headerSize>())) {
    throw DeviceError("The profile header at word 0x{:04x} changed before saving. Read the profile and retry.", address);
  }
}

void HidDevice::writeProfile(const std::span<const HidReport> reports) const {
  std::exception_ptr failure;
  try {
    setProfileWriteMode(true);
    std::this_thread::sleep_for(kProfileFlashSettleTime);
    for (const auto& report : reports) {
      sendFeature(report);
      std::this_thread::sleep_for(kProfileFlashSettleTime);
    }
  } catch (...) {
    failure = std::current_exception();
  }

  // The mouse may have entered write mode before an error reached the host.
  try {
    setProfileWriteMode(false);
  } catch (const DeviceError& error) {
    throw DeviceError("Could not confirm that profile write mode closed. Reconnect the mouse. {}", error.message());
  }
  if (failure) {
    std::rethrow_exception(failure);
  }
}

void HidDevice::saveStartupCpiPreset(const DeviceProfile& profile, const usize presetIndex, const std::function<bool()>& cancelled) const {
  const auto original = readCpiRecords(profile, cancelled).custom;
  saveCustomCpiRecord(profile, original, makeStartupCpiRecord(original, presetIndex), cancelled);
}

void HidDevice::saveCpiPreset(
    const DeviceProfile& profile,
    const usize presetIndex,
    const CpiAxes cpi,
    const std::function<bool()>& cancelled) const {
  const auto original = readCpiRecords(profile, cancelled).custom;
  saveCustomCpiRecord(profile, original, makeEditedCpiRecord(original, presetIndex, cpi), cancelled);
}

void HidDevice::setCpiPresetEnabled(
    const DeviceProfile& profile,
    const usize presetIndex,
    const bool enabled,
    const std::function<bool()>& cancelled) const {
  const auto original = readCpiRecords(profile, cancelled).custom;
  saveCustomCpiRecord(profile, original, makeCpiPresetAvailabilityRecord(original, presetIndex, enabled), cancelled);
}

void HidDevice::setCustomCpiEnabled(const DeviceProfile& profile, const bool enabled, const std::function<bool()>& cancelled) const {
  const auto original = readCpiRecords(profile, cancelled).custom;
  saveCustomCpiRecord(profile, original, makeCustomCpiStateRecord(original, enabled), cancelled);
}

void HidDevice::saveReportingRate(const DeviceProfile& profile, const u16 hertz, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  const auto updated = makeReportingRateRecord(records.custom, hertz);
  const auto saved = decodeSavedCpiProfile(records.factory, updated);
  const auto live = readLiveCpiStatus();
  if (!live || live->cpiOverride) {
    throw DeviceError("Could not confirm the current CPI preset. Release the mouse buttons and retry.");
  }
  const auto request = makeCpiSelectionReport(saved, live->presetIndex);
  if (cancelled && cancelled()) {
    throw DeviceError("Saving the reporting rate was interrupted before writing.");
  }
  saveCustomCpiRecord(profile, records.custom, updated, cancelled);
  if (live->reportRateCode == saved.custom->reportRateCode) {
    return;
  }

  try {
    sendFeature(request);
    const auto confirmed = readLiveCpiStatus();
    if (!confirmed || confirmed->reportRateCode != saved.custom->reportRateCode) {
      throw DeviceError("The active reporting rate could not be confirmed.");
    }
  } catch (const DeviceError& error) {
    throw DeviceError("The reporting rate was saved. Reconnect the mouse to apply it. {}", error.message());
  }
}

SensorCalibrationStatus HidDevice::readSensorCalibrationStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled)
    const {
  const auto saved = readSavedCpiProfile(profile, cancelled);
  const auto reply = exchange({kReportId, kSensorCalibration});
  checkCancellation(cancelled);
  SensorCalibrationStatus status{
      .active = decodeSensorCalibration(std::to_integer<u8>(reply[kSensorCalibrationCodeOffset])), .saved = std::nullopt};
  if (saved.source == CpiProfileSource::custom && saved.custom) {
    status.saved = decodeSensorCalibration(saved.custom->sensorCalibrationCode);
  } else if (saved.source == CpiProfileSource::factory) {
    status.saved = decodeSensorCalibration(saved.factory.sensorCalibrationCode);
  }
  return status;
}

void HidDevice::saveSensorCalibration(const DeviceProfile& profile, const u8 level, const std::function<bool()>& cancelled) const {
  const auto original = readCpiRecords(profile, cancelled).custom;
  const auto updated = makeSensorCalibrationRecord(original, level);
  const auto code = std::to_integer<u8>(updated[kCpiSensorCalibrationWord * kFlashWordSize]);
  const auto live = exchange({kReportId, kSensorCalibration});
  checkCancellation(cancelled);
  saveCustomCpiRecord(profile, original, updated, cancelled);
  const auto requested = decodeSensorCalibration(code);
  if (decodeSensorCalibration(std::to_integer<u8>(live[kSensorCalibrationCodeOffset])) == requested) {
    return;
  }

  try {
    sendFeature(makeSensorCalibrationWriteReport(code));
    const auto reply = exchange({kReportId, kSensorCalibration});
    if (decodeSensorCalibration(std::to_integer<u8>(reply[kSensorCalibrationCodeOffset])) != requested) {
      throw DeviceError("The active sensor calibration could not be confirmed.");
    }
  } catch (const DeviceError& error) {
    throw DeviceError("Sensor calibration was saved. Reconnect the mouse to apply it. {}", error.message());
  }
}

u8 HidDevice::measureSensorCalibration(
    const DeviceProfile& profile, const std::function<void()>& waitForMovement, const std::function<bool()>& cancelled) const {
  const auto identity = readIdentity(profile);
  if (identity.configurationUsage != profile.flash.configurationUsage || identity.firmwareVersion != profile.flash.firmwareVersion) {
    throw DeviceError("Automatic calibration requires the A70 configuration interface with firmware 0x13.");
  }

  const auto readSample = [&] {
    const auto reply = exchange({kReportId, kSensorCalibration});
    return std::to_integer<u8>(reply[kSensorCalibrationMeasurementOffset]);
  };
  const auto stopMeasurement = [&] {
    sendFeature(makeSensorCalibrationMeasurementReport(false));
    if (readSample() != kSensorCalibrationIdleSample) {
      throw DeviceError("The mouse did not report an idle calibration state.");
    }
  };
  if (cancelled && cancelled()) {
    throw DeviceError("Sensor calibration interrupted.");
  }
  stopMeasurement();

  std::exception_ptr failure;
  u8 sample{};
  try {
    sendFeature(makeSensorCalibrationMeasurementReport(true));
    waitForMovement();
    if (cancelled && cancelled()) {
      throw DeviceError("Sensor calibration interrupted.");
    }
    // Disabling measurement resets the sample, so read it first.
    sample = readSample();
  } catch (...) {
    failure = std::current_exception();
  }
  try {
    stopMeasurement();
  } catch (const DeviceError& error) {
    throw DeviceError("Could not confirm that sensor calibration stopped. Reconnect the mouse. {}", error.message());
  }
  if (failure) {
    std::rethrow_exception(failure);
  }
  if (cancelled && cancelled()) {
    throw DeviceError("Sensor calibration interrupted.");
  }
  return decodeSensorCalibrationMeasurement(sample);
}

void HidDevice::saveCustomCpiRecord(
    const DeviceProfile& profile,
    const CpiRecord& original,
    const CpiRecord& updated,
    const std::function<bool()>& cancelled) const {
  if (updated == original) {
    return;
  }

  verifyProfileHeader(kCustomCpiWord, original);
  const auto reports = makeProfileWriteReports(kCustomCpiWord, updated, 1);
  if (cancelled && cancelled()) {
    throw DeviceError("Saving the custom CPI profile was interrupted before writing.");
  }

  // Complete the flash transaction and verify the result before allowing interruption again.
  writeProfile(reports);
  CpiRecord readback{};
  const std::array ranges{FlashRange{kCustomCpiWord, readback}};
  readFlash(profile, ranges, {});
  if (readback != updated) {
    throw DeviceError("The saved CPI profile did not match the requested update.");
  }
}

std::optional<LiveCpiStatus> HidDevice::readLiveCpiStatus() const {
  return readLiveStatus(std::byte{0xff});
}

std::optional<LiveCpiStatus> HidDevice::readLiveStatus(const std::byte statusFlagsMask) const {
  const auto runLoop = CFRunLoopGetCurrent();
  const auto mode = CFSTR("open-blood.live-cpi");
  LiveStatusCapture capture{.status = std::nullopt, .statusFlagsMask = statusFlagsMask};
  std::array<u8, kReportSize> buffer{};
  IOHIDDeviceRegisterInputReportCallback(device_, buffer.data(), buffer.size(), receiveLiveCpiStatus, &capture);
  IOHIDDeviceScheduleWithRunLoop(device_, runLoop, mode);
  const auto unsubscribe = absl::Cleanup([&] {
    IOHIDDeviceUnscheduleFromRunLoop(device_, runLoop, mode);
    IOHIDDeviceRegisterInputReportCallback(device_, buffer.data(), buffer.size(), nullptr, &capture);
  });

  const auto requestStatus = [&] {
    sendFeature({kReportId, kRequestLiveStatus});
    CFRunLoopRunInMode(mode, kLiveStatusTimeoutSeconds, false);
  };
  requestStatus();
  if (capture.status) {
    return capture.status;
  }

  HidReport enableReporting{kReportId, kSetLiveStatusReporting};
  enableReporting[kLiveStatusEnableOffset] = std::byte{1};
  std::exception_ptr failure;
  try {
    sendFeature(enableReporting);
    // Give the device time to start reporting before requesting a fresh sample.
    CFRunLoopRunInMode(mode, kLiveStatusWarmupSeconds, false);
    capture.status.reset();
    requestStatus();
  } catch (...) {
    failure = std::current_exception();
  }
  try {
    sendFeature({kReportId, kSetLiveStatusReporting});
  } catch (const DeviceError& error) {
    throw DeviceError("Could not turn off temporary HID status reporting: {}", error.message());
  }
  if (failure) {
    std::rethrow_exception(failure);
  }
  return capture.status;
}

}  // namespace ob
