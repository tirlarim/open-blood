#include "SensorCalibration.hpp"
#include "Error/DeviceError.hpp"

namespace ob {

SensorCalibration decodeSensorCalibration(const u8 code) {
  const bool manual = (code & kSensorCalibrationManualFlag) != 0;
  const auto offset = manual ? code & kSensorCalibrationLevelMask : 0;
  return SensorCalibration{.level = static_cast<u8>(kMaxSensorCalibrationLevel - offset), .manual = manual};
}

u8 encodeManualSensorCalibration(const u8 level) {
  if (level < kMinSensorCalibrationLevel || level > kMaxSensorCalibrationLevel) {
    throw DeviceError("Sensor calibration level must be from {} to {}.", kMinSensorCalibrationLevel, kMaxSensorCalibrationLevel);
  }
  return static_cast<u8>(kSensorCalibrationManualFlag | (kMaxSensorCalibrationLevel - level));
}

HidReport makeSensorCalibrationWriteReport(const u8 code) {
  HidReport report{kReportId, kSensorCalibration};
  report[kSensorCalibrationWriteFlagOffset] = kSensorCalibrationWriteFlag;
  report[kSensorCalibrationCodeOffset] = static_cast<std::byte>(code | kSensorCalibrationLiveFlag);
  return report;
}

}  // namespace ob
