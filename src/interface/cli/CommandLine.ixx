export module ob.cli:CommandLine;

import std;
import foundation;
import ob;

export namespace ob {

struct StatusCommand {};

struct ButtonSlotsCommand {};

struct ClickProgrammingCommand {};

struct ClickProgrammingSetCommand {
  ClickProgrammingChange change;
};

struct ButtonsCommand {
  std::optional<u8> profile;
};

struct ButtonProfileSelectCommand {
  u8 profile;
};

struct ButtonProfilesCommand {};

struct ButtonProfileCountSetCommand {
  u8 enabledCount;
};

struct ButtonProfileTriggerCommand {};

struct ButtonProfileTriggerSetCommand {
  ButtonInput input;
};

struct ButtonSetCommand {
  ButtonInput input;
  ButtonAction action;
};

struct KeyResponseCommand {};

struct BrightnessSetCommand {
  u8 level;
};

struct LightingCommand {};

struct LightingEffectSetCommand {
  LightingEffect effect;
};

struct LightingColorSetCommand {
  LightingColor color;
};

struct LightingColorResetCommand {};

struct WheelColorCommand {};

struct WheelColorSetCommand {
  usize slot;
  WheelColor color;
};

struct WheelColorResetCommand {};

struct LightingPaletteSetCommand {
  LightingPalette palette;
};

struct LightingSpeedSetCommand {
  u8 speed;
};

struct LightingWaveSetCommand {
  LightingWave wave;
};

struct LightingChannelSetCommand {
  usize channel;
  LightingChannelChange change;
};

struct ReportingRateCommand {};

struct ReportingRateSetCommand {
  u16 hertz;
};

struct SensorCalibrationCommand {};

struct SensorCalibrationSetCommand {
  u8 level;
};

struct SensorCalibrationDefaultCommand {};

struct SensorCalibrationAutoCommand {
  bool save;
};

struct KeyResponseSetCommand {
  u8 milliseconds;
};

struct CpiProfileCommand {
  bool showRaw{};
};

struct CpiSelectCommand {
  usize presetIndex;
};

struct CpiStartupCommand {
  usize presetIndex;
};

struct CpiSetCommand {
  usize presetIndex;
  u16 xCpi;
  u16 yCpi;
};

struct BackupCommand {
  std::string path;
};

struct ResetCommand {};

struct RestartCommand {};

struct EnterBootloaderCommand {};

struct RecoverCommand {
  // Empty selects the firmware bundled in the executable.
  std::string path;
  FlashFormat mode;
  bool apply;
  const FirmwarePatch* patch = nullptr;
};

struct SwitchModeCommand {
  // Empty selects the firmware bundled in the executable.
  std::string path;
  FlashFormat mode;
  bool apply;
  const FirmwarePatch* patch = nullptr;
};

struct CpiPresetAvailabilityCommand {
  usize presetIndex;
  bool enabled;
};

struct CpiCustomCommand {
  bool enabled;
};

struct TraceShowCommand {
  std::string path;
};

struct CommandLineExit {
  i32 code;
};

using ParsedCommandLine = std::variant<
    StatusCommand,
    ButtonSlotsCommand,
    ClickProgrammingCommand,
    ClickProgrammingSetCommand,
    ButtonsCommand,
    ButtonProfileSelectCommand,
    ButtonProfilesCommand,
    ButtonProfileCountSetCommand,
    ButtonProfileTriggerCommand,
    ButtonProfileTriggerSetCommand,
    ButtonSetCommand,
    KeyResponseCommand,
    KeyResponseSetCommand,
    BrightnessSetCommand,
    LightingCommand,
    LightingEffectSetCommand,
    LightingColorSetCommand,
    LightingColorResetCommand,
    WheelColorCommand,
    WheelColorSetCommand,
    WheelColorResetCommand,
    LightingPaletteSetCommand,
    LightingSpeedSetCommand,
    LightingWaveSetCommand,
    LightingChannelSetCommand,
    ReportingRateCommand,
    ReportingRateSetCommand,
    SensorCalibrationCommand,
    SensorCalibrationSetCommand,
    SensorCalibrationDefaultCommand,
    SensorCalibrationAutoCommand,
    CpiProfileCommand,
    CpiSelectCommand,
    CpiStartupCommand,
    CpiSetCommand,
    CpiPresetAvailabilityCommand,
    CpiCustomCommand,
    BackupCommand,
    ResetCommand,
    RestartCommand,
    EnterBootloaderCommand,
    RecoverCommand,
    SwitchModeCommand,
    TraceShowCommand,
    CommandLineExit>;

[[nodiscard]] ParsedCommandLine parseCommandLine(i32 argc, const char* const* argv);

}  // namespace ob
