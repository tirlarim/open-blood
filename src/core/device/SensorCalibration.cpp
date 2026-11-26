module ob;

namespace ob {

SensorCalibration decodeSensorCalibration(const u8 code) {
  const bool manual = (code & kSensorCalibrationManualFlag) != 0;
  const auto offset = code & kSensorCalibrationLevelMask;
  return SensorCalibration{.level = static_cast<u8>(kMaxSensorCalibrationLevel - offset), .manual = manual};
}

u8 encodeManualSensorCalibration(const u8 level) {
  if (level < kMinSensorCalibrationLevel || level > kMaxSensorCalibrationLevel) {
    throw DeviceError("Sensor calibration level must be from {} to {}.", kMinSensorCalibrationLevel, kMaxSensorCalibrationLevel);
  }
  return static_cast<u8>(kSensorCalibrationManualFlag | (kMaxSensorCalibrationLevel - level));
}

u8 encodeSensorCalibration(const SensorCalibration calibration, const u8 previous) {
  if (calibration.manual) {
    return encodeManualSensorCalibration(calibration.level);
  }
  return static_cast<u8>(previous & kSensorCalibrationLevelMask);
}

HidReport makeSensorCalibrationWriteReport(const u8 code) {
  HidReport report{kReportId, kSensorCalibration};
  report[kSensorCalibrationWriteFlagOffset] = kSensorCalibrationWriteFlag;
  report[kSensorCalibrationCodeOffset] = static_cast<std::byte>(code | kSensorCalibrationLiveFlag);
  return report;
}

HidReport makeSensorCalibrationMeasurementReport(const bool enabled) {
  HidReport report{kReportId, kSensorCalibrationMeasurement};
  if (enabled) {
    report[kSensorCalibrationCodeOffset] = kSensorCalibrationMeasureFlag;
  }
  return report;
}

u8 decodeSensorCalibrationMeasurement(const u8 sample) {
  if ((sample & kSensorCalibrationSampleFlag) == 0) {
    throw DeviceError("The mouse did not record a calibration sample. Repeat the movement on the tracking surface.");
  }
  const auto offset = sample & kSensorCalibrationSampleMask;
  if (offset > kMaxSensorCalibrationLevel - kMinSensorCalibrationLevel) {
    throw DeviceError("Calibration sample 0x{:02x} is outside the supported level range. Repeat the movement on the tracking surface.", sample);
  }
  return static_cast<u8>(kMaxSensorCalibrationLevel - offset);
}

}  // namespace ob
