export module ob:core.device.CpiProfile;

import std;
import foundation;
import :core.device.Config;
import :core.device.SensorCalibration;

export namespace ob {

// WorkShop's sensor number selects its CPI encoder. The catalog gives it with the highest CPI
// that WorkShop offers for the family.
struct CpiSensor {
  u16 workshopId;
  u16 maxCpi;

  bool operator==(const CpiSensor&) const = default;
};

// The A70's BC3332-A, verified on the mouse up to 12000 CPI.
inline constexpr CpiSensor kBc3332aCpiSensor{.workshopId = 3327, .maxCpi = 12000};

[[nodiscard]] bool supportsCpiSensor(u16 workshopId);

struct CpiAxes {
  u16 x;
  u16 y;

  bool operator==(const CpiAxes&) const = default;
};

struct CpiPreset {
  u16 xWord;
  u16 yWord;
  u16 code;
  std::optional<CpiAxes> cpi;
};

struct CpiTable {
  usize initialPresetIndex;
  std::optional<usize> enabledPresetCount;
  u16 reportRateCode;
  u8 sensorCalibrationCode;
  std::vector<CpiPreset> presets;
};

enum class CpiProfileSource {
  unknown,
  factory,
  custom,
};

struct SavedCpiProfile {
  CpiTable factory;
  std::optional<CpiTable> custom;
  CpiProfileSource source;
  // The highest CPI an edit accepts: the sensor's limit, or a higher factory preset. WorkShop's
  // family limit is below the factory presets of some families.
  u16 maxCpi{};
};

struct CpiProfileStatus {
  SavedCpiProfile saved;
  std::optional<u8> activePresetIndex;
  bool cpiOverride{};
};

struct LiveCpiStatus {
  u8 presetIndex;
  u8 reportRateCode;
  bool cpiOverride;
  u8 buttonTableIndex{};
};

// Why an input report is not a usable live status report.
enum class LiveStatusRejection : u8 {
  none,
  // Another report, or a report of the wrong size.
  otherReport,
  // A status report with flags in bits 0-3 of byte 2, which no usable report has shown.
  statusFlags,
  // A status report while a mouse button is down.
  buttonHeld,
  // A status report while the CPI button is down.
  cpiButtonHeld,
};

[[nodiscard]] LiveStatusRejection classifyLiveStatusReport(std::span<const std::byte> report);
[[nodiscard]] std::optional<LiveCpiStatus> decodeLiveCpiStatus(std::span<const std::byte> report);
[[nodiscard]] HidReport makeCpiSelectionReport(const SavedCpiProfile& profile, usize presetIndex);
[[nodiscard]] CpiRecord makeCustomCpiRecordFromFactory(std::span<const std::byte, kCpiRecordSize> factory, const CpiSensor& sensor);
[[nodiscard]] CpiRecord editableCustomCpiRecord(const CpiRecord& factory, const CpiRecord& custom, const CpiSensor& sensor);
// The saved custom record, enabled or disabled. Without a valid one it creates a disabled record from the
// factory record, so settings stored in it do not change the CPI source.
[[nodiscard]] CpiRecord customCpiRecordKeepingSource(const CpiRecord& factory, const CpiRecord& custom, const CpiSensor& sensor);
[[nodiscard]] CpiRecord makeStartupCpiRecord(const CpiRecord& record, usize presetIndex);
[[nodiscard]] CpiRecord makeEditedCpiRecord(const CpiRecord& record, usize presetIndex, CpiAxes cpi, const CpiSensor& sensor);
[[nodiscard]] CpiRecord makeCpiPresetAvailabilityRecord(const CpiRecord& record, usize presetIndex, bool enabled);
[[nodiscard]] CpiRecord makeCustomCpiStateRecord(CpiRecord record, bool enabled);
[[nodiscard]] CpiRecord makeCustomCpiSourceRecord(const CpiRecord& factory, const CpiRecord& custom, bool enabled, const CpiSensor& sensor);
[[nodiscard]] CpiRecord makeReportingRateRecord(CpiRecord record, u16 hertz);
[[nodiscard]] CpiRecord makeSensorCalibrationRecord(CpiRecord record, SensorCalibration calibration);
[[nodiscard]] SavedCpiProfile decodeSavedCpiProfile(
    std::span<const std::byte, kCpiRecordSize> factory,
    std::span<const std::byte, kCpiRecordSize> custom,
    const CpiSensor& sensor);
[[nodiscard]] SavedCpiProfile readSavedCpiProfile(const std::function<bool()>& cancelled = {});
[[nodiscard]] CpiProfileStatus readCpiProfileStatus(const std::function<bool()>& cancelled = {});
void selectCpiPreset(usize presetIndex, const std::function<bool()>& cancelled = {});
void saveStartupCpiPreset(usize presetIndex, const std::function<bool()>& cancelled = {});
void saveCpiPreset(usize presetIndex, CpiAxes cpi, const std::function<bool()>& cancelled = {});
void setCpiPresetEnabled(usize presetIndex, bool enabled, const std::function<bool()>& cancelled = {});
void setCustomCpiEnabled(bool enabled, const std::function<bool()>& cancelled = {});

}  // namespace ob
