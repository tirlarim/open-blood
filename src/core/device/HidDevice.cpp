module;

#include <absl/cleanup/cleanup.h>
// MSVC does not let importers of tlr reach the ExceptionChain formatter from its
// global module fragment, so units that log exception chains include it.
#include <backtrace/errors/formatter.hpp>

module ob;

namespace ob {
namespace {

void checkCancellation(const std::function<bool()>& cancelled) {
  if (cancelled && cancelled()) {
    throw DeviceError("Flash read interrupted.");
  }
}

// The form in which an edited button record is saved. Sequences that the edit no longer references leave
// the record, as in WorkShop's uploads. WorkShop's sequences that stop key presses leave it as well, also
// when the edit starts from the default record.
std::vector<std::byte> savedButtonProfile(const std::span<const std::byte> edited, const std::span<const std::byte> original) {
  return normalizeButtonProfile(withoutExternalKeyLocks(edited, original), withoutKeyLock);
}

}  // namespace

HidDevice::HidDevice(HidConnection connection, const u16 usage)
    : HidDevice(std::make_unique<HidConnection>(std::move(connection)), usage) {}

HidDevice::HidDevice(std::unique_ptr<HidReportTransport> connection, const u16 usage)
    : connection_(std::move(connection)), usage_(usage) {
  if (!connection_) {
    throw DeviceError("A HID report transport is required.");
  }
  if (connection_->featureReportSize() < kReportSize) {
    throw DeviceError("The mouse uses feature reports of {} bytes. OpenBlood needs at least {}.", connection_->featureReportSize(), kReportSize);
  }
}

void HidDevice::sendFeature(const HidReport& request) const {
  std::vector<std::byte> report(request.begin(), request.end());
  report.resize(connection_->featureReportSize());
  connection_->sendFeature(report);
}

HidReport HidDevice::exchange(const HidReport& request) const {
  sendFeature(request);
  std::vector<std::byte> report(connection_->featureReportSize());
  report[0] = kReportId;
  if (connection_->readFeature(report) != report.size() || report[0] != kReportId || report[1] != request[1]) {
    throw DeviceError("The HID reply to opcode 0x{:02x} has an unexpected length or header.", std::to_integer<u8>(request[1]));
  }
  HidReport reply{};
  std::ranges::copy(std::span{report}.first<kReportSize>(), reply.begin());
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

HidIdentity HidDevice::readHidIdentity() const {
  const auto info = exchange({kReportId, kReadDeviceInfo});
  const auto configuration = exchange({kReportId, kReadConfiguration});
  return {
      .configurationUsage = littleEndianWord(info, kConfigurationUsageOffset),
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
  const auto live = readLiveCpiStatus();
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

void HidDevice::selectFirstFactoryProfile(const FlashLayout& layout, const std::function<bool()>& cancelled) const {
  if (activeButtonTable() == 0) {
    return;
  }
  ButtonProfileHeader factory{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.factory, factory}}, cancelled);
  auto report = makeKeyResponseApplyReport(factory);
  report[kApplyButtonTableSelectOffset] = static_cast<std::byte>(kApplyButtonTableSelectFlag);
  applyButtonTable(report, 0);
}

ClickProgramming HidDevice::readClickProgramming(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto& layout = requireMode(profile, FlashFormat::clickProgramming, "Click Programming");
  std::array<std::byte, kFactoryClickProfileWords * kFlashWordSize> factory{};
  ButtonProfileHeader header{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.factory, factory}, FlashRange{layout.buttons.custom, header}}, cancelled);
  const auto marker = littleEndianWord(header, 0);
  if (marker != kFlashProfileMarker && (marker != 0 || littleEndianWord(header, kFlashWordSize) != kFlashProfileMarker)) {
    return decodeClickProgramming(factory, header);
  }
  // A disabled record keeps its assignments, so it is read as well.
  std::vector<std::byte> custom(buttonProfileSize(header, true));
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, custom}}, cancelled);
  return decodeClickProgramming(factory, custom);
}

void HidDevice::saveClickProgramming(
    const DeviceProfile& profile,
    const ClickProgrammingChange& change,
    const std::function<bool()>& cancelled) const {
  const auto& layout = requireMode(profile, FlashFormat::clickProgramming, "Click Programming");
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = makeClickProgrammingRecord(base, change);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    sendFeature(makeClickTableApplyReport(updated));
  } catch (const DeviceError& error) {
    throw DeviceError("Click Programming was saved. Reconnect the mouse to apply it. {}", error.message());
  }
}

HidDevice::ButtonProfileRecord HidDevice::readButtonProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  ButtonProfileHeader header{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, header}}, cancelled);
  if (std::to_integer<u8>(header.front()) == kCustomButtonProfileMarker) {
    return {.custom = true, .bytes = readCustomButtonProfile(profile, header, cancelled)};
  }
  std::vector<std::byte> factory(kFactoryButtonProfileReadWords * kFlashWordSize);
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.factory, factory}}, cancelled);
  return {.custom = false, .bytes = std::move(factory)};
}

ButtonAssignments HidDevice::readButtonAssignments(
    const DeviceProfile& profile,
    const std::optional<u8> tableIndex,
    const std::function<bool()>& cancelled) const {
  const bool click = flashLayout(profile).format == FlashFormat::clickProgramming;
  if (click && tableIndex.value_or(0) != 0) {
    throw DeviceError("Left Click Programming uses button profile 1 only.");
  }
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  const auto index = tableIndex ? *tableIndex : custom && !click ? activeButtonTable() : u8{0};
  return decodeButtonAssignments(record, custom, index);
}

ButtonProfileStatus HidDevice::readButtonProfileStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  requireMode(profile, FlashFormat::keyProgramming, "Button profile");
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  return decodeButtonProfileStatus(record, custom, activeButtonTable());
}

u8 HidDevice::saveButtonProfileCount(const DeviceProfile& profile, const u8 enabledCount, const std::function<bool()>& cancelled) const {
  const auto& layout = requireMode(profile, FlashFormat::keyProgramming, "Button profile");
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = makeButtonProfileCountRecord(base, enabledCount);
  const auto currentIndex = activeButtonTable();
  const auto index = currentIndex < enabledCount ? currentIndex : u8{0};
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The enabled count is saved, but the live update could not be confirmed. {}", error.message());
  }
  return index;
}

std::optional<ButtonInput> HidDevice::readButtonProfileTrigger(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  requireMode(profile, FlashFormat::keyProgramming, "Button profile");
  const auto [custom, record] = readButtonProfile(profile, cancelled);
  return decodeButtonProfileTrigger(record, custom);
}

void HidDevice::saveButtonProfileTrigger(const DeviceProfile& profile, const ButtonInput input, const std::function<bool()>& cancelled)
    const {
  const auto& layout = requireMode(profile, FlashFormat::keyProgramming, "Button profile");
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = makeButtonProfileTriggerRecord(base, input);
  const auto index = activeButtonTable();
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The mouse trigger is saved, but the live update could not be confirmed. {}", error.message());
  }
}

void HidDevice::selectButtonProfile(const DeviceProfile& profile, const u8 tableIndex, const std::function<bool()>& cancelled) const {
  const auto& layout = requireMode(profile, FlashFormat::keyProgramming, "Button profile");
  ButtonProfileHeader header{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, header}}, cancelled);
  if (std::to_integer<u8>(header.front()) != kCustomButtonProfileMarker) {
    if (tableIndex != 0) {
      throw DeviceError("Only button profile 1 is available with factory settings.");
    }
    selectFirstFactoryProfile(layout, cancelled);
    return;
  }
  const auto record = readCustomButtonProfile(profile, header, cancelled);
  const auto report = makeButtonProfileSelectionReport(record, tableIndex);
  checkCancellation(cancelled);
  applyButtonTable(report, tableIndex);
}

void HidDevice::saveButtonAssignment(
    const DeviceProfile& profile,
    const ButtonInput input,
    const ButtonAction action,
    const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  if (layout.format == FlashFormat::clickProgramming) {
    // WorkShop edits the shared table and selects table 1, as for a Click Programming change.
    const auto updated = makeButtonAssignmentRecord(base, 0, input, action, layout.format);
    saveCustomButtonProfile(profile, original, updated, cancelled);
    try {
      sendFeature(makeClickTableApplyReport(updated));
    } catch (const DeviceError& error) {
      throw DeviceError("The binding is saved, but the live update could not be sent. Reconnect the mouse. {}", error.message());
    }
    return;
  }
  const auto index = activeButtonTable();
  const auto updated = makeButtonAssignmentRecord(base, index, input, action, layout.format);
  const auto apply = makeButtonProfileSelectionReport(updated, index);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    applyButtonTable(apply, index);
  } catch (const DeviceError& error) {
    throw DeviceError("The binding is saved, but the live update could not be confirmed. {}", error.message());
  }
}

HidReport HidDevice::readFlashWindow(const u16 address) const {
  const auto makeRequest = [](const u16 word) {
    return HidReport{
        kReportId,
        kReadConfiguration,
        std::byte{},
        static_cast<std::byte>(word >> 8u),
        static_cast<std::byte>(word & 0xffu),
        kFlashWindowMode};
  };
  const auto reply = exchange(makeRequest(address));
  const auto echoes = [&](const u16 word) {
    const auto header = makeRequest(word);
    return std::ranges::equal(std::span{header}.first(kFlashHeaderSize), std::span{reply}.first(kFlashHeaderSize));
  };
  // The firmware of the 10K-word and 12K-word chips counts the address up while it fills the reply.
  const auto windowWords = (connection_->featureReportSize() - kFlashHeaderSize) / kFlashWordSize;
  if (!echoes(address) && !echoes(static_cast<u16>(address + windowWords))) {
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

const FlashLayout& HidDevice::flashLayout(const DeviceProfile& profile) const {
  // A connection keeps its firmware: a mode change or update re-enumerates the mouse.
  if (layout_ && layout_->first == profile.id) {
    return layout_->second;
  }
  const auto identity = readHidIdentity();
  if (identity.configurationUsage != usage_) {
    throw DeviceError("The device reported a different configuration usage.");
  }
  if (identity.firmwareFamily != profile.firmwareFamily) {
    throw DeviceError("Unexpected firmware family: 0x{:04x}.", identity.firmwareFamily);
  }
  addressesConfirmed_ = false;
  if (const auto* layout = profile.findFlashLayout(identity.firmwareFamily, usage_, identity.firmwareVersion)) {
    return layout_.emplace(profile.id, *layout).second;
  }
  const auto known = std::ranges::find(profile.flashLayouts, usage_, &FlashLayout::configurationUsage);
  auto layout = known == profile.flashLayouts.end() ? std::nullopt : layoutForVersion(*known, identity.firmwareVersion, readRecordAddresses());
  if (!layout) {
    throw DeviceError(
        "OpenBlood does not know where the {} with HID usage 0x{:04x} and firmware 0x{:02x} keeps its settings.",
        profile.modelName,
        usage_,
        identity.firmwareVersion);
  }
  return layout_.emplace(profile.id, std::move(*layout)).second;
}

RecordAddresses HidDevice::readRecordAddresses() const {
  const auto reply = exchange({kReportId, kReadRecordAddresses});
  const auto word = [&](const usize index) { return littleEndianWord(reply, kRecordAddressesOffset + index * kFlashWordSize); };
  return {
      .cpi = {.factory = word(3), .custom = word(0)},
      .buttons = {.factory = word(5), .custom = word(1)},
      .settings = word(2),
  };
}

void HidDevice::confirmRecordAddresses(const DeviceProfile& profile) const {
  const auto& layout = flashLayout(profile);
  if (addressesConfirmed_) {
    return;
  }
  if (const auto reported = readRecordAddresses(); reported != recordAddresses(layout)) {
    throw DeviceError(
        "{} reports record addresses {:04x} {:04x} {:04x} {:04x} {:04x} that differ from the catalog, so OpenBlood does not write "
        "its memory.",
        profile.modelName,
        reported.cpi.custom,
        reported.buttons.custom,
        reported.settings,
        reported.cpi.factory,
        reported.buttons.factory);
  }
  addressesConfirmed_ = true;
}

const FlashLayout& HidDevice::requireMode(const DeviceProfile& profile, const FlashFormat format, const std::string_view feature) const {
  const auto& layout = flashLayout(profile);
  if (layout.format != format) {
    throw DeviceError("{} is not supported in {}.", feature, programmingModeTitle(layout.format));
  }
  return layout;
}

void HidDevice::readFlash(const DeviceProfile& profile, const std::span<const FlashRange> ranges, const std::function<bool()>& cancelled)
    const {
  readFlashRanges(flashLayout(profile), ranges, cancelled);
}

void HidDevice::readFlashRanges(const FlashLayout& flash, const std::span<const FlashRange> ranges, const std::function<bool()>& cancelled)
    const {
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
  const auto& flash = flashLayout(profile);
  std::vector<std::byte> image(flash.wordCount * kFlashWordSize);
  const std::array ranges{FlashRange{0, image}};
  readFlashRanges(flash, ranges, cancelled);
  return image;
}

void HidDevice::resetSettings(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  confirmRecordAddresses(profile);
  std::array<std::byte, kFlashWordSize> cpiMarker{};
  std::array<std::byte, kFlashWordSize> buttonMarker{};
  std::array<std::byte, kFlashWordSize> secondButtonMarker{};
  const std::array ranges{FlashRange{layout.cpi.custom, cpiMarker}, FlashRange{layout.buttons.custom, buttonMarker}};
  readFlashRanges(layout, std::array{FlashRange{static_cast<u16>(layout.buttons.custom + 1), secondButtonMarker}}, cancelled);
  readFlashRanges(layout, ranges, cancelled);
  const auto defaults = bundledDefaultButtonProfile(layout);
  // Before the first save, the factory firmware has code at both addresses, which must stay as it is. A
  // record starts with its marker, or with erased words if the save stopped.
  const auto startsRecord = [](const std::span<const std::byte> word) {
    return std::to_integer<u8>(word.front()) == kCustomButtonProfileMarker || littleEndianWord(word, 0) == kDeferredProfileMarker;
  };
  const bool recordWasSaved = startsRecord(buttonMarker) || littleEndianWord(secondButtonMarker, 0) == kFlashProfileMarker;
  if (recordWasSaved && defaults.empty()) {
    throw DeviceError("A reset would turn off the LEDs of the {}. Reset it in Bloody WorkShop.", profile.modelName);
  }
  saveBrightness(profile, readActiveBrightness(), cancelled);
  checkCancellation(cancelled);

  // On some mice with separate LEDs, the first custom button record overwrites the factory LED effects.
  // The LEDs stay dark without a custom record then, so these mice get WorkShop's default record, as
  // WorkShop writes after its own reset. An earlier reset clears only the first marker, so the second one
  // still tells that a record was saved.
  const bool restoreDefaults = recordWasSaved && hasLedEffects(defaults);
  if (restoreDefaults) {
    std::vector<std::byte> original(defaults.size());
    readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, original}}, cancelled);
    saveCustomButtonProfile(profile, original, defaults, cancelled);
  }
  const auto cleared = std::span{ranges}.first(restoreDefaults ? 1 : ranges.size());

  // Finish the marker writes and the restart once the reset has started.
  for (const auto& range : cleared) {
    if (startsRecord(range.bytes)) {
      sendFeature(makeProfileMarkerReport(range.address, 0));
      connection_->settle(kProfileFlashSettleTime);
    }
  }
  readFlash(profile, cleared, {});
  if (std::ranges::any_of(cleared, startsRecord, &FlashRange::bytes)) {
    throw DeviceError("Could not confirm that the custom profile markers cleared.");
  }
  restart();
}

void HidDevice::restart() const {
  sendFeature({kReportId, kRestartDevice});
}

void HidDevice::requestBootloader() const {
  sendFeature(kEnterBootloaderReport);
  connection_->settle(kEnterBootloaderSettleTime);
}

std::optional<u16> HidDevice::verifyBootloader(const BootloaderProfile& profile) const {
  // The loader reads this value from flash word 0x0104, in the first sector of the firmware. An upload
  // that stopped right after it erased that sector leaves the value erased.
  constexpr std::array kErased{std::byte{0xff}, std::byte{0xff}};
  const auto hardwareReply = exchange({kReportId, kBootloaderReadHardware});
  const auto hardware = std::span{hardwareReply}.subspan(kFlashHeaderSize, profile.hardware.size());
  if (!std::ranges::equal(hardware, profile.hardware) && !std::ranges::equal(hardware, kErased)) {
    throw DeviceError("The connected bootloader hardware does not match the catalog.");
  }
  // WorkShop creates this ID for each mouse and derives the normal-mode USB PID from its first word.
  std::optional<std::array<std::byte, kBootloaderMouseIdSize>> mouseId;
  for (usize attempt = 0; attempt < kBootloaderMouseIdReads; ++attempt) {
    const auto reply = exchange({kReportId, kBootloaderReadMouseId});
    std::array<std::byte, kBootloaderMouseIdSize> read{};
    std::ranges::copy(std::span{reply}.subspan(kFlashHeaderSize, read.size()), read.begin());
    if (mouseId && *mouseId != read) {
      throw DeviceError("The bootloader reported two different mouse IDs.");
    }
    mouseId = read;
  }
  const auto firstWord = littleEndianWord(*mouseId, 0);
  if (firstWord == kErasedMouseIdWord && littleEndianWord(*mouseId, kFlashWordSize) == kErasedMouseIdWord) {
    return std::nullopt;
  }
  return firstWord;
}

std::optional<RecoveryWriteInterruption>
HidDevice::writeRecoveryFirmware(const RecoveryImage& image, const usize firstReport, const std::function<bool()>& cancelled) const {
  // A mouse without an ID gets the image's own PID back, as it left the factory. WorkShop creates the
  // ID when it first finds the mouse.
  const auto mouseId = verifyBootloader(*image.device().bootloader);
  const auto productId = mouseId ? usbProductIdForMouseId(*mouseId) : image.factoryProductId();
  if (cancelled && cancelled()) {
    throw DeviceError("Recovery cancelled before the first flash write.");
  }

  // Complete the update once an erase has started. Never commit after a failed block.
  const auto reports = image.reportsFor(productId);
  for (usize index = firstReport; index + 1 < reports.size(); ++index) {
    try {
      sendFeature(reports[index]);
    } catch (const HidError& error) {
      return RecoveryWriteInterruption{index, error.message()};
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
  const auto& layout = flashLayout(profile);
  const std::array ranges{FlashRange{layout.buttons.factory, factory}, FlashRange{layout.buttons.custom, custom}};
  readFlashRanges(layout, ranges, cancelled);
  return decodeKeyResponse(factory, custom);
}

HidDevice::EditableButtonProfile HidDevice::readEditableButtonProfile(
    const DeviceProfile& profile,
    const FlashLayout& layout,
    const std::function<bool()>& cancelled) const {
  ButtonProfileHeader header{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, header}}, cancelled);
  // The mouse uses the record as soon as its first marker is written. A save that stopped before the
  // second marker leaves a complete record, so it is edited like any other.
  if (littleEndianWord(header, 0) == kFlashProfileMarker) {
    auto record = readCustomButtonProfile(profile, header, cancelled);
    requireButtonProfileMode(record, layout.format);
    return {.original = record, .record = std::move(record)};
  }
  // The mouse uses its factory record. WorkShop saves its default record at this point, and the
  // edit applies to that record.
  const auto defaults = bundledDefaultButtonProfile(layout);
  if (defaults.empty()) {
    throw DeviceError(
        "The {} uses its factory button profile. Connect it once with Bloody WorkShop running, which creates the profile that OpenBlood can edit.",
        profile.modelName);
  }
  // The default record can store fewer profiles than the factory record lets the mouse select, and the
  // buttons would then read a table that does not exist.
  selectFirstFactoryProfile(layout, cancelled);
  std::vector<std::byte> original(defaults.size());
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, original}}, cancelled);
  return {.original = std::move(original), .record = {defaults.begin(), defaults.end()}};
}

std::vector<std::byte> HidDevice::readCustomButtonProfile(
    const DeviceProfile& profile,
    const ButtonProfileHeader& header,
    const std::function<bool()>& cancelled) const {
  std::vector<std::byte> original(buttonProfileSize(header));
  readFlash(profile, std::array{FlashRange{flashLayout(profile).buttons.custom, original}}, cancelled);
  if (!std::ranges::equal(header, std::span{original}.first<kButtonProfileHeaderSize>())) {
    throw DeviceError("The custom button profile header changed while reading. Read the profile and retry.");
  }
  return original;
}

void HidDevice::saveCustomButtonProfile(
    const DeviceProfile& profile,
    const std::span<const std::byte> original,
    const std::span<const std::byte> edited,
    const std::function<bool()>& cancelled) const {
  checkCancellation(cancelled);
  auto updated = savedButtonProfile(edited, original);
  storeLittleEndianWord(updated, kFlashWordSize, kFlashProfileMarker);
  // A reset compares as many words as the default record has, which can be more than the rebuilt record.
  if (original.size() >= updated.size() && std::ranges::equal(original.first(updated.size()), updated) &&
      std::ranges::all_of(original.subspan(updated.size()), [](const std::byte value) { return value == std::byte{0xff}; })) {
    return;
  }
  confirmRecordAddresses(profile);
  const auto& layout = flashLayout(profile);
  const auto address = layout.buttons.custom;
  std::vector<std::byte> image(buttonProfileWriteSize(std::max(original.size(), updated.size())));
  if (image.size() > buttonProfileCapacityWords(layout) * kFlashWordSize) {
    throw DeviceError("The button profile does not fit into the memory of the {}.", profile.modelName);
  }
  readFlash(profile, std::array{FlashRange{address, image}}, cancelled);
  if (!std::ranges::equal(original, std::span{image}.first(original.size()))) {
    throw DeviceError("The custom button profile changed before saving. Read the profile and retry.");
  }
  // The firmware erases a whole block on the first chunk written at its address. As after a
  // WorkShop upload, the words after the record stay erased, so a shorter record leaves no
  // remains of the longer one.
  std::ranges::copy(updated, image.begin());
  std::fill(image.begin() + static_cast<isize>(updated.size()), image.end(), std::byte{0xff});
  verifyProfileHeader(address, original);
  const auto reports = makeProfileWriteReports(address, image, 2);
  std::vector<std::byte> readback(image.size());
  checkCancellation(cancelled);
  // Complete the flash transaction and verify the result before allowing interruption again. The mouse
  // uses its factory record until the first marker is written, so a failed save is repeated. The memory is
  // read first then, because writing again would erase a record that is already complete.
  const auto readBack = [&] {
    readFlash(profile, std::array{FlashRange{address, readback}}, {});
    return std::ranges::equal(readback, image);
  };
  bool written = false;
  for (usize attempt = 1;; ++attempt) {
    try {
      if (attempt > 1) {
        // The failed attempt can have left both open.
        setProfileWriteMode(false);
        setFlashReadAccess(false);
        if (readBack()) {
          return;
        }
      }
      written = false;
      writeProfile(reports);
      written = true;
      if (readBack()) {
        return;
      }
      written = false;
      throw DeviceError("The saved button profile or the rest of its flash block did not match the requested update.");
    } catch (const DeviceError& error) {
      if (attempt == kProfileWriteAttempts) {
        throw DeviceError(
            "{} Reconnect the mouse and check its settings. {}",
            written ? "The button profile was written, but it could not be verified."
                    : "The button profile was not saved completely, so the mouse can be back on its factory buttons and lighting.",
            error.message());
      }
      Logger::warning("Saving the button profile failed at attempt {}: {}", attempt, error.message());
    }
  }
}

bool HidDevice::replaceKeyLocks(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  ButtonProfileHeader header{};
  readFlashRanges(layout, std::array{FlashRange{layout.buttons.custom, header}}, cancelled);
  // The factory records have no such sequences.
  if (littleEndianWord(header, 0) != kFlashProfileMarker) {
    return false;
  }
  const auto record = readCustomButtonProfile(profile, header, cancelled);
  verifyCustomButtonProfile(record);
  // A record without them stays as it is, also if a save would store it in another layout.
  const auto updated = savedButtonProfile(record, record);
  if (updated == normalizeButtonProfile(record) || updated == record) {
    return false;
  }
  saveCustomButtonProfile(profile, record, record, cancelled);
  return true;
}

void HidDevice::saveKeyResponse(const DeviceProfile& profile, const u8 milliseconds, const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = makeKeyResponseRecord(base, milliseconds);
  saveCustomButtonProfile(profile, original, updated, cancelled);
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
  const auto& layout = flashLayout(profile);
  const std::array ranges{FlashRange{savedBrightnessWord(layout), saved}, FlashRange{layout.buttons.custom, header}};
  readFlashRanges(layout, ranges, cancelled);
  LightingStatus status{.activeBrightness = readActiveBrightness(), .savedBrightness = std::nullopt, .savedEffect = std::nullopt};
  if (const auto level = std::to_integer<u8>(saved.front()); level <= kMaxBrightness) {
    status.savedBrightness = level;
  }
  if (std::to_integer<u8>(header.front()) == kCustomButtonProfileMarker) {
    const auto record = readCustomButtonProfile(profile, header, cancelled);
    verifyCustomButtonProfile(record);
    status.savedEffect = decodeSavedLightingEffect(record);
    status.savedPalette = decodeSavedLightingPalette(record);
    status.savedSpeed = decodeSavedLightingSpeed(record);
    status.savedWave = decodeSavedLightingWave(record);
  } else {
    // The mouse uses the effect of its factory record.
    std::vector<std::byte> factory(kFactoryButtonProfileReadWords * kFlashWordSize);
    readFlashRanges(layout, std::array{FlashRange{layout.buttons.factory, factory}}, cancelled);
    status.savedEffect = decodeSavedLightingEffect(factory);
    status.savedPalette = decodeSavedLightingPalette(factory);
    status.savedSpeed = decodeSavedLightingSpeed(factory);
    status.savedWave = decodeSavedLightingWave(factory);
  }
  // wheel-color contains every smooth-palette word.
  status.smoothPalettePatch = hasFirmwarePatch(layout, kSmoothPalettePatch, cancelled);
  status.wheelColorPatch = status.smoothPalettePatch && hasFirmwarePatch(layout, kWheelColorPatch, cancelled);
  if (status.wheelColorPatch) {
    status.wheelColors = decodeWheelColors(readCpiRecords(profile, cancelled).custom).value_or(kStockWheelColors);
  }
  if (status.savedWave == LightingWave::channels && status.savedPalette) {
    status.savedChannels = decodeLightingChannels(*status.savedPalette);
  }
  return status;
}

void HidDevice::saveBrightness(const DeviceProfile& profile, const u8 level, const std::function<bool()>& cancelled) const {
  const auto request = makeBrightnessWriteReport(level);
  std::array<std::byte, kFlashWordSize> saved{};
  const std::array ranges{FlashRange{savedBrightnessWord(flashLayout(profile)), saved}};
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
    confirmRecordAddresses(profile);
    sendFeature({kReportId, kSaveSettings});
    readFlash(profile, ranges, {});
    if (saved.front() != static_cast<std::byte>(level)) {
      throw DeviceError("The saved brightness did not match level {} after applying it.", level);
    }
  }
}

void HidDevice::reloadLighting(const std::span<const std::byte> record) const {
  // WorkShop sends this report after every upload. Without it, a mouse that used its factory record still
  // lets the profile button reach that record's last profile, which the new record may not have.
  sendFeature(makeKeyResponseApplyReport(record.first<kButtonProfileHeaderSize>()));
  sendFeature({kReportId, kReloadLightingEffect});
}

void HidDevice::saveLightingEffect(const DeviceProfile& profile, const LightingEffect effect, const std::function<bool()>& cancelled)
    const {
  const auto& layout = flashLayout(profile);
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  if (effect == LightingEffect::breathing && !decodeSavedLightingPalette(base) && hasFirmwarePatch(layout, kSmoothPalettePatch, cancelled)) {
    throw DeviceError(
        "With the {} firmware patch, Breathing fades through {} saved colors, but the button profile holds fewer.",
        kSmoothPalettePatch,
        kLightingPaletteSize);
  }
  const auto updated = makeLightingEffectRecord(base, effect);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    reloadLighting(updated);
  } catch (const DeviceError& error) {
    throw DeviceError("The lighting effect is saved, but the live reload failed. Reconnect the mouse. {}", error.message());
  }
}

void HidDevice::saveLightingPalette(const DeviceProfile& profile, const LightingPalette& palette, const std::function<bool()>& cancelled)
    const {
  const auto& layout = flashLayout(profile);
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = makeLightingPaletteRecord(base, palette);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    reloadLighting(updated);
  } catch (const DeviceError& error) {
    throw DeviceError("The lighting colors are saved, but the live reload failed. Reconnect the mouse. {}", error.message());
  }
}

void HidDevice::requireFirmwarePatch(const FlashLayout& layout, const std::string_view name, const std::function<bool()>& cancelled)
    const {
  if (!hasFirmwarePatch(layout, name, cancelled)) {
    throw DeviceError("The mouse does not run the {0} firmware patch. Install it with bloody switch-mode MODE --patch {0} --apply.", name);
  }
}

bool HidDevice::hasFirmwarePatch(const FlashLayout& layout, const std::string_view name, const std::function<bool()>& cancelled) const {
  const auto patch = std::ranges::find(kFirmwarePatches, name, &FirmwarePatch::argument);
  if (patch == kFirmwarePatches.end()) {
    throw DeviceError("Unknown firmware patch {}.", name);
  }
  // Read each run of consecutive patched words and compare it with the replacements.
  std::vector<std::pair<u16, std::vector<std::byte>>> runs;
  for (const auto& [word, original, replacement] : patch->words) {
    if (runs.empty() || runs.back().first + runs.back().second.size() / kFlashWordSize != word) {
      runs.emplace_back(word, std::vector<std::byte>{});
    }
    runs.back().second.resize(runs.back().second.size() + kFlashWordSize);
  }
  std::vector<FlashRange> ranges;
  for (auto& [address, bytes] : runs) {
    ranges.push_back({address, bytes});
  }
  readFlashRanges(layout, ranges, cancelled);
  usize run = 0;
  for (const auto& [word, original, replacement] : patch->words) {
    while (word >= runs[run].first + runs[run].second.size() / kFlashWordSize) {
      ++run;
    }
    if (std::cmp_not_equal(littleEndianWord(runs[run].second, (word - runs[run].first) * kFlashWordSize), replacement)) {
      return false;
    }
  }
  return true;
}

void HidDevice::saveSmoothPaletteRecord(
    const DeviceProfile& profile,
    const std::function<std::vector<std::byte>(std::span<const std::byte>)>& update,
    const std::function<bool()>& cancelled) const {
  const auto& layout = flashLayout(profile);
  requireFirmwarePatch(layout, kSmoothPalettePatch, cancelled);
  const auto [original, base] = readEditableButtonProfile(profile, layout, cancelled);
  const auto updated = update(base);
  saveCustomButtonProfile(profile, original, updated, cancelled);
  try {
    reloadLighting(updated);
  } catch (const DeviceError& error) {
    throw DeviceError("The lighting is saved, but the live reload failed. Reconnect the mouse. {}", error.message());
  }
}

void HidDevice::saveLightingSpeed(const DeviceProfile& profile, const u8 speed, const std::function<bool()>& cancelled) const {
  saveSmoothPaletteRecord(
      profile, [&](const std::span<const std::byte> record) { return makeLightingSpeedRecord(record, speed); }, cancelled);
}

void HidDevice::saveLightingWave(const DeviceProfile& profile, const LightingWave wave, const std::function<bool()>& cancelled) const {
  saveSmoothPaletteRecord(
      profile, [&](const std::span<const std::byte> record) { return makeLightingWaveRecord(record, wave); }, cancelled);
}

void HidDevice::saveLightingAnimation(
    const DeviceProfile& profile,
    const LightingAnimation& animation,
    const std::function<bool()>& cancelled) const {
  saveSmoothPaletteRecord(
      profile, [&](const std::span<const std::byte> record) { return makeLightingAnimationRecord(record, animation); }, cancelled);
}

void HidDevice::saveLightingChannel(
    const DeviceProfile& profile,
    const usize channel,
    const LightingChannelChange& change,
    const std::function<bool()>& cancelled) const {
  saveSmoothPaletteRecord(
      profile, [&](const std::span<const std::byte> record) { return makeLightingChannelRecord(record, channel, change); }, cancelled);
}

void HidDevice::applyLightingColor(const DeviceProfile& profile, const LightingColor color, const std::function<bool()>& cancelled)
    const {
  requireHostLightingColor(profile);
  checkCancellation(cancelled);
  sendFeature(makeLightingColorSourceReport(true));
  // Neon Glare keeps its palette, so the host color uses Constant Light.
  sendFeature(makeLiveLightingReport(LightingEffect::constant, color));
}

void HidDevice::requireHostLightingColor(const DeviceProfile& profile) const {
  // On the mice with separate LEDs, 07 04 also makes the firmware erase and rewrite a block of its memory.
  const auto defaults = bundledDefaultButtonProfile(flashLayout(profile));
  if (defaults.empty() || hasLedEffects(defaults)) {
    throw DeviceError("The {} cannot show a color from the computer without writing its memory.", profile.modelName);
  }
}

void HidDevice::resetLightingColor(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  requireHostLightingColor(profile);
  checkCancellation(cancelled);
  sendFeature(makeLightingColorSourceReport(false));
  sendFeature({kReportId, kReloadLightingEffect});
}

WheelColorStatus HidDevice::readWheelColors(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  return {.patch = hasFirmwarePatch(flashLayout(profile), kWheelColorPatch, cancelled), .saved = decodeWheelColors(records.custom)};
}

void HidDevice::saveWheelColor(
    const DeviceProfile& profile,
    const usize slot,
    const WheelColor color,
    const std::function<bool()>& cancelled) const {
  if (slot >= kWheelColorSlots) {
    throw DeviceError("The scroll wheel has color slots 1 to {}.", kWheelColorSlots);
  }
  requireFirmwarePatch(flashLayout(profile), kWheelColorPatch, cancelled);
  const auto records = readCpiRecords(profile, cancelled);
  // The colors share the custom CPI record but must not switch the mouse to custom CPI presets.
  const auto base = customCpiRecordKeepingSource(records.factory, records.custom, profile.cpiSensor);
  auto colors = decodeWheelColors(base).value_or(kStockWheelColors);
  colors[slot] = color;
  saveCustomCpiRecord(profile, records.custom, makeWheelColorRecord(base, colors), cancelled);
}

void HidDevice::saveWheelColors(
    const DeviceProfile& profile,
    const WheelColors& colors,
    const std::function<bool()>& cancelled) const {
  requireFirmwarePatch(flashLayout(profile), kWheelColorPatch, cancelled);
  const auto records = readCpiRecords(profile, cancelled);
  const auto base = customCpiRecordKeepingSource(records.factory, records.custom, profile.cpiSensor);
  if (decodeWheelColors(base) == colors) {
    return;
  }
  saveCustomCpiRecord(profile, records.custom, makeWheelColorRecord(base, colors), cancelled);
}

void HidDevice::resetWheelColors(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  if (!decodeWheelColors(records.custom)) {
    return;
  }
  const auto base = customCpiRecordKeepingSource(records.factory, records.custom, profile.cpiSensor);
  saveCustomCpiRecord(profile, records.custom, makeWheelColorRecord(base, std::nullopt), cancelled, false);
}

HidDevice::CpiRecords HidDevice::readCpiRecords(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  std::array<std::byte, kFlashWordSize> signature{};
  CpiRecords records{};
  const auto& flash = flashLayout(profile);
  const std::array ranges{
      FlashRange{kFlashSignatureWord, signature},
      FlashRange{flash.cpi.factory, records.factory},
      FlashRange{flash.cpi.custom, records.custom}};
  readFlashRanges(flash, ranges, cancelled);
  // Every catalog image starts its firmware with the marker. The record addresses are checked
  // against the mouse's own report before a write.
  if (littleEndianWord(signature, 0) != kFlashProfileMarker) {
    throw DeviceError("Unrecognized flash layout for the saved CPI profile.");
  }
  return records;
}

SavedCpiProfile HidDevice::readSavedCpiProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  return decodeSavedCpiProfile(records.factory, records.custom, profile.cpiSensor);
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
    connection_->settle(kProfileFlashSettleTime);
    for (const auto& report : reports) {
      sendFeature(report);
      connection_->settle(kProfileFlashSettleTime);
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
  const auto records = readCpiRecords(profile, cancelled);
  const auto base = editableCustomCpiRecord(records.factory, records.custom, profile.cpiSensor);
  saveCustomCpiRecord(profile, records.custom, makeStartupCpiRecord(base, presetIndex), cancelled);
}

void HidDevice::saveCpiPreset(
    const DeviceProfile& profile,
    const usize presetIndex,
    const CpiAxes cpi,
    const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  const auto base = editableCustomCpiRecord(records.factory, records.custom, profile.cpiSensor);
  const CpiSensor sensor{.workshopId = profile.cpiSensor.workshopId, .maxCpi = decodeSavedCpiProfile(records.factory, records.custom, profile.cpiSensor).maxCpi};
  const auto updated = makeEditedCpiRecord(base, presetIndex, cpi, sensor);
  const auto live = readLiveCpiStatus();
  if (!live || live->cpiOverride) {
    throw DeviceError("Could not confirm the current CPI preset. Release the mouse buttons and retry.");
  }
  // The mouse keeps the CPI it loaded until a selection arrives, so the edited table is applied
  // again at the current preset, as WorkShop sends 07 0d with each CPI upload.
  const auto request = makeCpiSelectionReport(decodeSavedCpiProfile(records.factory, updated, profile.cpiSensor), live->presetIndex);
  if (cancelled && cancelled()) {
    throw DeviceError("Saving the CPI preset was interrupted before writing.");
  }
  saveCustomCpiRecord(profile, records.custom, updated, cancelled);

  try {
    sendFeature(request);
    const auto confirmed = readLiveCpiStatus();
    if (!confirmed || confirmed->presetIndex != live->presetIndex) {
      throw DeviceError("The active CPI preset could not be confirmed.");
    }
  } catch (const DeviceError& error) {
    throw DeviceError("The CPI preset was saved. Reconnect the mouse to apply it. {}", error.message());
  }
}

void HidDevice::setCpiPresetEnabled(
    const DeviceProfile& profile,
    const usize presetIndex,
    const bool enabled,
    const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  const auto base = editableCustomCpiRecord(records.factory, records.custom, profile.cpiSensor);
  saveCustomCpiRecord(profile, records.custom, makeCpiPresetAvailabilityRecord(base, presetIndex, enabled), cancelled);
}

void HidDevice::setCustomCpiEnabled(const DeviceProfile& profile, const bool enabled, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  saveCustomCpiRecord(profile, records.custom, makeCustomCpiSourceRecord(records.factory, records.custom, enabled, profile.cpiSensor), cancelled);
}

void HidDevice::saveReportingRate(const DeviceProfile& profile, const u16 hertz, const std::function<bool()>& cancelled) const {
  if (hertz > profile.maxReportRateHz) {
    throw DeviceError("{} reports at up to {} Hz.", profile.modelName, profile.maxReportRateHz);
  }
  const auto records = readCpiRecords(profile, cancelled);
  const auto updated = makeReportingRateRecord(editableCustomCpiRecord(records.factory, records.custom, profile.cpiSensor), hertz);
  const auto saved = decodeSavedCpiProfile(records.factory, updated, profile.cpiSensor);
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

SensorCalibrationStatus HidDevice::readSensorCalibrationStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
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

void HidDevice::saveSensorCalibration(
    const DeviceProfile& profile, const SensorCalibration calibration, const std::function<bool()>& cancelled) const {
  const auto records = readCpiRecords(profile, cancelled);
  const auto updated = makeSensorCalibrationRecord(editableCustomCpiRecord(records.factory, records.custom, profile.cpiSensor), calibration);
  const auto code = std::to_integer<u8>(updated[kCpiSensorCalibrationWord * kFlashWordSize]);
  const auto live = exchange({kReportId, kSensorCalibration});
  checkCancellation(cancelled);
  saveCustomCpiRecord(profile, records.custom, updated, cancelled);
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
    const DeviceProfile& profile,
    const std::function<void()>& waitForMovement,
    const std::function<bool()>& cancelled) const {
  startSensorCalibrationMeasurement(profile, cancelled);
  std::exception_ptr failure;
  try {
    waitForMovement();
    if (cancelled && cancelled()) {
      throw DeviceError("Sensor calibration interrupted.");
    }
    return finishSensorCalibrationMeasurement(cancelled);
  } catch (...) {
    failure = std::current_exception();
  }
  cancelSensorCalibrationMeasurement();
  std::rethrow_exception(failure);
}

void HidDevice::startSensorCalibrationMeasurement(const DeviceProfile& profile, const std::function<bool()>& cancelled) const {
  static_cast<void>(flashLayout(profile));
  if (cancelled && cancelled()) {
    throw DeviceError("Sensor calibration interrupted.");
  }
  // Stopping first discards a measurement that an earlier client left running.
  stopSensorCalibrationMeasurement();
  sendFeature(makeSensorCalibrationMeasurementReport(true));
}

u8 HidDevice::finishSensorCalibrationMeasurement(const std::function<bool()>& cancelled) const {
  // Disabling measurement resets the sample, so read it first.
  const auto sample = readSensorCalibrationSample();
  cancelSensorCalibrationMeasurement();
  if (cancelled && cancelled()) {
    throw DeviceError("Sensor calibration interrupted.");
  }
  return decodeSensorCalibrationMeasurement(sample);
}

void HidDevice::cancelSensorCalibrationMeasurement() const {
  try {
    stopSensorCalibrationMeasurement();
  } catch (const DeviceError& error) {
    throw DeviceError("Could not confirm that sensor calibration stopped. Reconnect the mouse. {}", error.message());
  }
}

u8 HidDevice::readSensorCalibrationSample() const {
  const auto reply = exchange({kReportId, kSensorCalibration});
  return std::to_integer<u8>(reply[kSensorCalibrationMeasurementOffset]);
}

void HidDevice::stopSensorCalibrationMeasurement() const {
  sendFeature(makeSensorCalibrationMeasurementReport(false));
  if (readSensorCalibrationSample() != kSensorCalibrationIdleSample) {
    throw DeviceError("The mouse did not report an idle calibration state.");
  }
}

void HidDevice::saveCustomCpiRecord(
    const DeviceProfile& profile,
    const CpiRecord& original,
    const CpiRecord& edited,
    const std::function<bool()>& cancelled,
    const bool keepWheel) const {
  // An edit that starts from the factory record would drop the wheel colors stored in the custom record.
  const auto updated = keepWheel ? keepWheelColors(original, edited) : edited;
  if (updated == original) {
    return;
  }
  confirmRecordAddresses(profile);

  const auto address = flashLayout(profile).cpi.custom;
  verifyProfileHeader(address, original);
  const auto reports = makeProfileWriteReports(address, updated, 1);
  if (cancelled && cancelled()) {
    throw DeviceError("Saving the custom CPI profile was interrupted before writing.");
  }

  // Complete the flash transaction and verify the result before allowing interruption again.
  writeProfile(reports);
  CpiRecord readback{};
  const std::array ranges{FlashRange{address, readback}};
  readFlash(profile, ranges, {});
  if (readback != updated) {
    throw DeviceError("The saved CPI profile did not match the requested update.");
  }
}

std::optional<LiveCpiStatus> HidDevice::readLiveCpiStatus() const {
  using namespace std::chrono;
  HidReport input{};
  // Counts the reports that were not usable, for the warning when no status arrives.
  std::array<usize, std::to_underlying(LiveStatusRejection::cpiButtonHeld) + 1> rejected{};
  usize emptyReads = 0;
  const auto waitForStatus = [&](const milliseconds timeout) -> std::optional<LiveCpiStatus> {
    const auto deadline = steady_clock::now() + timeout;
    for (auto now = steady_clock::now(); now < deadline; now = steady_clock::now()) {
      const auto size = connection_->readInput(input, ceil<milliseconds>(deadline - now));
      if (size == 0) {
        ++emptyReads;
        break;
      }
      const auto report = std::span{input}.first(size);
      if (const auto rejection = classifyLiveStatusReport(report); rejection != LiveStatusRejection::none) {
        ++rejected[std::to_underlying(rejection)];
        continue;
      }
      return decodeLiveCpiStatus(report);
    }
    return std::nullopt;
  };
  // The A70 answers 07 06 only while status reporting is on, on macOS and Windows alike, so
  // the read turns reporting on first instead of waiting 500 ms for a request that gets no answer.
  HidReport enableReporting{kReportId, kSetLiveStatusReporting};
  enableReporting[kLiveStatusEnableOffset] = std::byte{1};
  std::optional<LiveCpiStatus> status;
  std::exception_ptr failure;
  try {
    for (usize index = 0; index < kLiveStatusDrainLimit && connection_->readInput(input, milliseconds{0}) != 0; ++index) {
      // Discard reports that arrived before this read.
    }
    sendFeature(enableReporting);
    // Give the device time to start reporting. A status report it sends meanwhile is current.
    status = waitForStatus(kLiveStatusWarmup);
    if (!status) {
      sendFeature({kReportId, kRequestLiveStatus});
      status = waitForStatus(kLiveStatusTimeout);
    }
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
  if (!status) {
    using enum LiveStatusRejection;
    Logger::warning(
        "No live status report from the mouse: {} other reports, {} with status flags, {} with a button down, "
        "{} with the CPI button down, {} reads without a report.",
        rejected[std::to_underlying(otherReport)],
        rejected[std::to_underlying(statusFlags)],
        rejected[std::to_underlying(buttonHeld)],
        rejected[std::to_underlying(cpiButtonHeld)],
        emptyReads);
    try {
      if (const auto path = HidTrace::global().saveAfterFault("no live status report")) {
        Logger::warning("Saved the HID trace to {}.", path->string());
      }
    } catch (const HidTraceError& error) {
      Logger::warning("{}", getExceptionChain(error));
    }
  }
  return status;
}

}  // namespace ob
