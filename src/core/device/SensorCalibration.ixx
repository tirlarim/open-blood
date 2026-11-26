export module ob:core.device.SensorCalibration;

import std;
import foundation;
import :core.device.Config;

export namespace ob {

struct SensorCalibration {
  // The manual level. In default mode it is the level that manual mode returns to; the
  // firmware keeps it, but the sensor uses its own calibration meanwhile.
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
// The code for `calibration`. Default (WorkShop's Preset) mode clears the manual flag and
// keeps the level bits of `previous`, as WorkShop does, so manual mode can restore them.
[[nodiscard]] u8 encodeSensorCalibration(SensorCalibration calibration, u8 previous);
[[nodiscard]] HidReport makeSensorCalibrationWriteReport(u8 code);
[[nodiscard]] HidReport makeSensorCalibrationMeasurementReport(bool enabled);
[[nodiscard]] u8 decodeSensorCalibrationMeasurement(u8 sample);
[[nodiscard]] SensorCalibrationStatus readSensorCalibrationStatus(const std::function<bool()>& cancelled = {});
// Saves and applies a manual level.
void saveSensorCalibration(u8 level, const std::function<bool()>& cancelled = {});
// Saves and applies the sensor's default calibration.
void saveDefaultSensorCalibration(const std::function<bool()>& cancelled = {});
// Measures a level while the user moves the mouse in a Z on the tracking surface.
// `waitForMovement` returns when the movement is done.
[[nodiscard]] u8 measureSensorCalibration(
    const std::function<void()>& waitForMovement, bool save, const std::function<bool()>& cancelled = {});
// The same measurement in separate steps, for clients that cannot block during the
// movement. Other requests may run between the steps; starting again restarts it.
void startSensorCalibrationMeasurement(const std::function<bool()>& cancelled = {});
// Returns the measured level and ends the measurement.
[[nodiscard]] u8 finishSensorCalibrationMeasurement(const std::function<bool()>& cancelled = {});
// Ends a measurement without a result. It runs even after the client has left.
void cancelSensorCalibrationMeasurement();

}  // namespace ob
