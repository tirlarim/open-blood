export module ob:core.device.HidDevice;

import std;
import foundation;
import :core.device.ButtonAssignments;
import :core.device.ButtonSlots;
import :core.device.ClickProgramming;
import :core.device.Config;
import :core.device.CpiProfile;
import :core.device.DeviceProfile;
import :core.device.FirmwareRecovery;
import :core.device.KeyResponse;
import :core.device.Lighting;
import :core.device.ProfileRecord;
import :core.device.SensorCalibration;
import :core.device.WheelColor;
import :platform.hidapi.HidConnection;

export namespace ob {

struct RecoveryWriteInterruption {
  usize reportIndex;
  std::string detail;
};

class HidDevice : private NonCopyable {
public:
  HidDevice(HidConnection connection, u16 usage);
  HidDevice(std::unique_ptr<HidReportTransport> connection, u16 usage);

  [[nodiscard]] HidIdentity readHidIdentity() const;
  [[nodiscard]] ButtonSlots readButtonSlots(const DeviceProfile& profile) const;
  [[nodiscard]] ClickProgramming readClickProgramming(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void saveClickProgramming(const DeviceProfile& profile, const ClickProgrammingChange& change, const std::function<bool()>& cancelled)
      const;
  [[nodiscard]] ButtonAssignments
  readButtonAssignments(const DeviceProfile& profile, std::optional<u8> tableIndex, const std::function<bool()>& cancelled) const;
  [[nodiscard]] ButtonProfileStatus readButtonProfileStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] u8 saveButtonProfileCount(const DeviceProfile& profile, u8 enabledCount, const std::function<bool()>& cancelled) const;
  [[nodiscard]] std::optional<ButtonInput> readButtonProfileTrigger(const DeviceProfile& profile, const std::function<bool()>& cancelled)
      const;
  void saveButtonProfileTrigger(const DeviceProfile& profile, ButtonInput input, const std::function<bool()>& cancelled) const;
  void selectButtonProfile(const DeviceProfile& profile, u8 tableIndex, const std::function<bool()>& cancelled) const;
  void saveButtonAssignment(const DeviceProfile& profile, ButtonInput input, ButtonAction action, const std::function<bool()>& cancelled)
      const;
  [[nodiscard]] std::vector<std::byte> readFlashBackup(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void resetSettings(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  // Replaces the sequences in the saved button record that stop key presses. Returns whether there were
  // any. The mouse then has to restart, which ends a lock that is already set.
  [[nodiscard]] bool replaceKeyLocks(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void restart() const;
  void requestBootloader() const;
  // Checks the bootloader hardware and returns the first word of the mouse ID that the loader reports,
  // or nothing for a mouse that WorkShop never gave an ID.
  std::optional<u16> verifyBootloader(const BootloaderProfile& profile) const;
  [[nodiscard]] std::optional<RecoveryWriteInterruption>
  writeRecoveryFirmware(const RecoveryImage& image, usize firstReport, const std::function<bool()>& cancelled) const;
  [[nodiscard]] KeyResponse readSavedKeyResponse(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void saveKeyResponse(const DeviceProfile& profile, u8 milliseconds, const std::function<bool()>& cancelled) const;
  [[nodiscard]] LightingStatus readLighting(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void saveBrightness(const DeviceProfile& profile, u8 level, const std::function<bool()>& cancelled) const;
  void saveLightingEffect(const DeviceProfile& profile, LightingEffect effect, const std::function<bool()>& cancelled) const;
  void saveLightingPalette(const DeviceProfile& profile, const LightingPalette& palette, const std::function<bool()>& cancelled) const;
  void saveLightingSpeed(const DeviceProfile& profile, u8 speed, const std::function<bool()>& cancelled) const;
  void saveLightingWave(const DeviceProfile& profile, LightingWave wave, const std::function<bool()>& cancelled) const;
  void saveLightingAnimation(const DeviceProfile& profile, const LightingAnimation& animation, const std::function<bool()>& cancelled) const;
  void saveLightingChannel(
      const DeviceProfile& profile, usize channel, const LightingChannelChange& change, const std::function<bool()>& cancelled) const;
  void applyLightingColor(const DeviceProfile& profile, LightingColor color, const std::function<bool()>& cancelled) const;
  void resetLightingColor(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] WheelColorStatus readWheelColors(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void saveWheelColor(const DeviceProfile& profile, usize slot, WheelColor color, const std::function<bool()>& cancelled) const;
  void saveWheelColors(const DeviceProfile& profile, const WheelColors& colors, const std::function<bool()>& cancelled) const;
  void resetWheelColors(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] SavedCpiProfile readSavedCpiProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] std::optional<LiveCpiStatus> readLiveCpiStatus() const;
  void selectCpiPreset(const DeviceProfile& profile, usize presetIndex, const std::function<bool()>& cancelled) const;
  void saveStartupCpiPreset(const DeviceProfile& profile, usize presetIndex, const std::function<bool()>& cancelled) const;
  void saveCpiPreset(const DeviceProfile& profile, usize presetIndex, CpiAxes cpi, const std::function<bool()>& cancelled) const;
  void setCpiPresetEnabled(const DeviceProfile& profile, usize presetIndex, bool enabled, const std::function<bool()>& cancelled) const;
  void setCustomCpiEnabled(const DeviceProfile& profile, bool enabled, const std::function<bool()>& cancelled) const;
  void saveReportingRate(const DeviceProfile& profile, u16 hertz, const std::function<bool()>& cancelled) const;
  [[nodiscard]] SensorCalibrationStatus readSensorCalibrationStatus(const DeviceProfile& profile, const std::function<bool()>& cancelled)
      const;
  void saveSensorCalibration(const DeviceProfile& profile, SensorCalibration calibration, const std::function<bool()>& cancelled) const;
  [[nodiscard]] u8 measureSensorCalibration(
      const DeviceProfile& profile,
      const std::function<void()>& waitForMovement,
      const std::function<bool()>& cancelled) const;
  void startSensorCalibrationMeasurement(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] u8 finishSensorCalibrationMeasurement(const std::function<bool()>& cancelled) const;
  void cancelSensorCalibrationMeasurement() const;

private:
  [[nodiscard]] u8 readSensorCalibrationSample() const;
  void stopSensorCalibrationMeasurement() const;

  struct FlashRange {
    u16 address;
    std::span<std::byte> bytes;
  };

  struct CpiRecords {
    CpiRecord factory;
    CpiRecord custom;
  };

  struct ButtonProfileRecord {
    bool custom;
    std::vector<std::byte> bytes;
  };

  // `original` holds the flash contents that `record` replaces when saved.
  struct EditableButtonProfile {
    std::vector<std::byte> original;
    std::vector<std::byte> record;
  };

  void sendFeature(const HidReport& request) const;
  [[nodiscard]] HidReport exchange(const HidReport& request) const;
  [[nodiscard]] HidReport readConfiguration(const DeviceProfile& profile) const;
  [[nodiscard]] u8 readActiveBrightness() const;
  [[nodiscard]] u8 activeButtonTable() const;
  void applyButtonTable(const HidReport& report, u8 tableIndex) const;
  void requireHostLightingColor(const DeviceProfile& profile) const;
  // Returns a mouse on its factory record to profile 1. The factory record has one table for all
  // profiles, but the mouse can still switch between them.
  void selectFirstFactoryProfile(const FlashLayout& layout, const std::function<bool()>& cancelled) const;
  [[nodiscard]] HidReport readFlashWindow(u16 address) const;
  void setFlashReadAccess(bool enabled) const;
  void verifyFlashReadAccess(bool enabled) const;
  void collectFlash(const FlashRange& range, bool verify, const std::function<bool()>& cancelled) const;
  // Resolves the layout of the connected firmware once per connection.
  // The catalog layout of the connected firmware, or for another firmware version the layout that
  // the mouse reports.
  [[nodiscard]] const FlashLayout& flashLayout(const DeviceProfile& profile) const;
  [[nodiscard]] RecordAddresses readRecordAddresses() const;
  // Checks before any flash access that the connected firmware runs in `format`.
  const FlashLayout& requireMode(const DeviceProfile& profile, FlashFormat format, std::string_view feature) const;
  // Compares the layout with the record addresses that the mouse reports, once per connection,
  // before the first write to its memory.
  void confirmRecordAddresses(const DeviceProfile& profile) const;
  void readFlash(const DeviceProfile& profile, std::span<const FlashRange> ranges, const std::function<bool()>& cancelled) const;
  void readFlashRanges(const FlashLayout& flash, std::span<const FlashRange> ranges, const std::function<bool()>& cancelled) const;
  // Makes the mouse use the lighting of a button record that was just saved.
  void reloadLighting(std::span<const std::byte> record) const;
  // Checks for the smooth-palette patch, then saves the updated button record and reloads the lighting.
  void saveSmoothPaletteRecord(
      const DeviceProfile& profile,
      const std::function<std::vector<std::byte>(std::span<const std::byte>)>& update,
      const std::function<bool()>& cancelled) const;
  // Throws unless every word of the named firmware patch holds its replacement.
  void requireFirmwarePatch(const FlashLayout& layout, std::string_view name, const std::function<bool()>& cancelled) const;
  [[nodiscard]] bool hasFirmwarePatch(const FlashLayout& layout, std::string_view name, const std::function<bool()>& cancelled) const;
  [[nodiscard]] ButtonProfileRecord readButtonProfile(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  [[nodiscard]] std::vector<std::byte> readCustomButtonProfile(
      const DeviceProfile& profile,
      const ButtonProfileHeader& header,
      const std::function<bool()>& cancelled) const;
  // Reads the enabled custom button record, or the default record of the layout when the mouse
  // uses its factory record.
  [[nodiscard]] EditableButtonProfile readEditableButtonProfile(
      const DeviceProfile& profile,
      const FlashLayout& layout,
      const std::function<bool()>& cancelled) const;
  void saveCustomButtonProfile(
      const DeviceProfile& profile,
      std::span<const std::byte> original,
      std::span<const std::byte> edited,
      const std::function<bool()>& cancelled) const;
  [[nodiscard]] CpiRecords readCpiRecords(const DeviceProfile& profile, const std::function<bool()>& cancelled) const;
  void setProfileWriteMode(bool enabled) const;
  void verifyProfileHeader(u16 address, std::span<const std::byte> expected) const;
  void writeProfile(std::span<const HidReport> reports) const;
  // Keeps the saved wheel colors unless keepWheel is false.
  void saveCustomCpiRecord(
      const DeviceProfile& profile,
      const CpiRecord& original,
      const CpiRecord& updated,
      const std::function<bool()>& cancelled,
      bool keepWheel = true) const;

  std::unique_ptr<HidReportTransport> connection_;
  u16 usage_;
  mutable std::optional<std::pair<std::string, FlashLayout>> layout_;
  mutable bool addressesConfirmed_ = false;
};

}  // namespace ob
