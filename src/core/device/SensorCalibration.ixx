export module ob:core.device.SensorCalibration;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

struct SensorCalibration {
  u8 level;
  bool manual;

  bool operator==(const SensorCalibration&) const = default;
};

struct SensorCalibrationStatus {
  SensorCalibration active;
  std::optional<SensorCalibration> saved;
};

[[nodiscard]] SensorCalibration decodeSensorCalibration(u8 code);
[[nodiscard]] u8 encodeManualSensorCalibration(u8 level);
[[nodiscard]] HidReport makeSensorCalibrationWriteReport(u8 code);
[[nodiscard]] HidReport makeSensorCalibrationMeasurementReport(bool enabled);
[[nodiscard]] u8 decodeSensorCalibrationMeasurement(u8 sample);
[[nodiscard]] SensorCalibrationStatus readSensorCalibrationStatus(const std::function<bool()>& cancelled = {});
void saveSensorCalibration(u8 level, const std::function<bool()>& cancelled = {});
[[nodiscard]] u8 measureSensorCalibration(
    const std::function<void()>& waitForMovement, bool save, const std::function<bool()>& cancelled = {});

}  // namespace ob
