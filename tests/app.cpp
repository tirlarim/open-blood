#include <gtest/gtest.h>

import std;
import foundation;
import ob;
import ob.cli;

namespace ob {

TEST(CommandLine, RequiresTheExplicitResetCommand) {
  const std::array defaultArgs{"bloody"};
  EXPECT_TRUE(std::holds_alternative<StatusCommand>(parseCommandLine(static_cast<i32>(defaultArgs.size()), defaultArgs.data())));
  const std::array resetArgs{"bloody", "reset"};
  EXPECT_TRUE(std::holds_alternative<ResetCommand>(parseCommandLine(static_cast<i32>(resetArgs.size()), resetArgs.data())));
}

TEST(CommandLine, ParsesDeviceRestartCommands) {
  const std::array restartArgs{"bloody", "restart"};
  const std::array bootloaderArgs{"bloody", "enter-bootloader"};
  EXPECT_TRUE(std::holds_alternative<RestartCommand>(parseCommandLine(static_cast<i32>(restartArgs.size()), restartArgs.data())));
  EXPECT_TRUE(
      std::holds_alternative<EnterBootloaderCommand>(parseCommandLine(static_cast<i32>(bootloaderArgs.size()), bootloaderArgs.data())));
}

TEST(CommandLine, RecoveryOnlyWritesWhenExplicitlyRequested) {
  const std::array previewArgs{"bloody", "recover", __FILE__};
  const auto preview = parseCommandLine(static_cast<i32>(previewArgs.size()), previewArgs.data());
  ASSERT_TRUE(std::holds_alternative<RecoverCommand>(preview));
  EXPECT_EQ(std::get<RecoverCommand>(preview).path, __FILE__);
  EXPECT_EQ(std::get<RecoverCommand>(preview).mode, FlashFormat::keyProgramming);
  EXPECT_FALSE(std::get<RecoverCommand>(preview).apply);
  const std::array applyArgs{"bloody", "recover", __FILE__, "--apply"};
  const auto apply = parseCommandLine(static_cast<i32>(applyArgs.size()), applyArgs.data());
  ASSERT_TRUE(std::holds_alternative<RecoverCommand>(apply));
  EXPECT_TRUE(std::get<RecoverCommand>(apply).apply);
}

TEST(CommandLine, FirmwareFilesAreOptional) {
  const std::array recoverArgs{"bloody", "recover", "--mode", "click"};
  const auto recover = parseCommandLine(static_cast<i32>(recoverArgs.size()), recoverArgs.data());
  ASSERT_TRUE(std::holds_alternative<RecoverCommand>(recover));
  EXPECT_TRUE(std::get<RecoverCommand>(recover).path.empty());
  EXPECT_EQ(std::get<RecoverCommand>(recover).mode, FlashFormat::clickProgramming);

  const std::array switchArgs{"bloody", "switch-mode", "key"};
  const auto switchMode = parseCommandLine(static_cast<i32>(switchArgs.size()), switchArgs.data());
  ASSERT_TRUE(std::holds_alternative<SwitchModeCommand>(switchMode));
  EXPECT_TRUE(std::get<SwitchModeCommand>(switchMode).path.empty());
}

TEST(CommandLine, ParsesRecoveryMode) {
  const std::array clickArgs{"bloody", "recover", __FILE__, "--mode", "click"};
  const auto parsed = parseCommandLine(static_cast<i32>(clickArgs.size()), clickArgs.data());
  ASSERT_TRUE(std::holds_alternative<RecoverCommand>(parsed));
  EXPECT_EQ(std::get<RecoverCommand>(parsed).mode, FlashFormat::clickProgramming);

  const std::array invalidArgs{"bloody", "recover", __FILE__, "--mode", "automatic"};
  const auto invalid = parseCommandLine(static_cast<i32>(invalidArgs.size()), invalidArgs.data());
  ASSERT_TRUE(std::holds_alternative<CommandLineExit>(invalid));
  EXPECT_EQ(std::get<CommandLineExit>(invalid).code, 2);
}

TEST(CommandLine, SwitchModeRequiresExplicitModeAndApply) {
  const std::array previewArgs{"bloody", "switch-mode", "key", __FILE__};
  const auto preview = parseCommandLine(static_cast<i32>(previewArgs.size()), previewArgs.data());
  ASSERT_TRUE(std::holds_alternative<SwitchModeCommand>(preview));
  EXPECT_EQ(std::get<SwitchModeCommand>(preview).mode, FlashFormat::keyProgramming);
  EXPECT_EQ(std::get<SwitchModeCommand>(preview).path, __FILE__);
  EXPECT_FALSE(std::get<SwitchModeCommand>(preview).apply);

  const std::array applyArgs{"bloody", "switch-mode", "click", __FILE__, "--apply"};
  const auto apply = parseCommandLine(static_cast<i32>(applyArgs.size()), applyArgs.data());
  ASSERT_TRUE(std::holds_alternative<SwitchModeCommand>(apply));
  EXPECT_EQ(std::get<SwitchModeCommand>(apply).mode, FlashFormat::clickProgramming);
  EXPECT_TRUE(std::get<SwitchModeCommand>(apply).apply);

  const std::array invalidArgs{"bloody", "switch-mode", "profile", __FILE__, "--apply"};
  const auto invalid = parseCommandLine(static_cast<i32>(invalidArgs.size()), invalidArgs.data());
  ASSERT_TRUE(std::holds_alternative<CommandLineExit>(invalid));
  EXPECT_EQ(std::get<CommandLineExit>(invalid).code, 2);
}

namespace {

TEST(App, ShowsHelp) {
  const std::array argv{"bloody", "--help"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

TEST(App, ShowsVersion) {
  const std::array argv{"bloody", "--version"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

TEST(App, PreviewsBundledRecoveryFirmwareWithoutADevice) {
  // The catalog bundles one model, so the preview selects it without opening a device.
  const std::array argv{"bloody", "recover", "--mode", "click"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

TEST(App, RejectsUnknownCommand) {
  const std::array argv{"bloody", "unknown"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, ScansDeviceStatus) {
  const std::array argv{"bloody", "status"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 0);
}

TEST(CommandLine, ParsesButtonSlots) {
  const std::array argv{"bloody", "button-slots"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  EXPECT_TRUE(std::holds_alternative<ButtonSlotsCommand>(command));
}

TEST(CommandLine, ParsesClickProgramming) {
  const std::array argv{"bloody", "click-programming"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  EXPECT_TRUE(std::holds_alternative<ClickProgrammingCommand>(command));
}

TEST(CommandLine, ParsesClickProgrammingWrites) {
  const std::array presetArgs{"bloody", "click-programming-set", "n", "four-combos"};
  const auto preset = parseCommandLine(static_cast<i32>(presetArgs.size()), presetArgs.data());
  ASSERT_TRUE(std::holds_alternative<ClickProgrammingSetCommand>(preset));
  const auto change = std::get<ClickPresetChange>(std::get<ClickProgrammingSetCommand>(preset).change);
  EXPECT_EQ(change.modeIndex, 0u);
  EXPECT_EQ(change.preset, ClickPreset::fourCombos);

  const std::array swapArgs{"bloody", "click-programming-swap", "off"};
  const auto swap = parseCommandLine(static_cast<i32>(swapArgs.size()), swapArgs.data());
  ASSERT_TRUE(std::holds_alternative<ClickProgrammingSetCommand>(swap));
  EXPECT_FALSE(std::get<ClickSwapChange>(std::get<ClickProgrammingSetCommand>(swap).change).enabled);
}

TEST(CommandLine, ParsesKeyResponse) {
  const std::array argv{"bloody", "key-response"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  EXPECT_TRUE(std::holds_alternative<KeyResponseCommand>(command));
}

TEST(CommandLine, ParsesReportingRateReadAndWrite) {
  const std::array readArgv{"bloody", "report-rate"};
  EXPECT_TRUE(std::holds_alternative<ReportingRateCommand>(parseCommandLine(static_cast<i32>(readArgv.size()), readArgv.data())));
  for (const auto& [value, hertz] : {std::pair{"125", u16{125}}, std::pair{"500", u16{500}}, std::pair{"2000", u16{2000}}}) {
    const std::array argv{"bloody", "report-rate-set", value};
    const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
    ASSERT_TRUE(std::holds_alternative<ReportingRateSetCommand>(command));
    EXPECT_EQ(std::get<ReportingRateSetCommand>(command).hertz, hertz);
  }
}

TEST(CommandLine, RejectsUnsupportedReportingRate) {
  const std::array argv{"bloody", "report-rate-set", "750"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(CommandLine, ParsesSensorCalibrationReadAndWrite) {
  const std::array readArgv{"bloody", "calibration"};
  EXPECT_TRUE(std::holds_alternative<SensorCalibrationCommand>(parseCommandLine(static_cast<i32>(readArgv.size()), readArgv.data())));
  const std::array writeArgv{"bloody", "calibration-set", "16"};
  const auto command = parseCommandLine(static_cast<i32>(writeArgv.size()), writeArgv.data());
  ASSERT_TRUE(std::holds_alternative<SensorCalibrationSetCommand>(command));
  EXPECT_EQ(std::get<SensorCalibrationSetCommand>(command).level, 16);
  const std::array defaultArgv{"bloody", "calibration-default"};
  EXPECT_TRUE(std::holds_alternative<SensorCalibrationDefaultCommand>(
      parseCommandLine(static_cast<i32>(defaultArgv.size()), defaultArgv.data())));
}

TEST(CommandLine, RejectsOutOfRangeSensorCalibration) {
  for (const auto* value : {"0", "17"}) {
    const std::array argv{"bloody", "calibration-set", value};
    EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
  }
}

TEST(CommandLine, AutomaticCalibrationSavesOnlyWhenRequested) {
  const std::array measureArgs{"bloody", "calibration-auto"};
  const std::array saveArgs{"bloody", "calibration-auto", "--save"};
  EXPECT_FALSE(std::get<SensorCalibrationAutoCommand>(parseCommandLine(static_cast<i32>(measureArgs.size()), measureArgs.data())).save);
  EXPECT_TRUE(std::get<SensorCalibrationAutoCommand>(parseCommandLine(static_cast<i32>(saveArgs.size()), saveArgs.data())).save);
}

TEST(CommandLine, ParsesKeyResponseSetAtBothEndpoints) {
  for (const auto& [value, milliseconds] : {std::pair{"0", u8{0}}, std::pair{"16", u8{16}}}) {
    const std::array argv{"bloody", "key-response-set", value};
    const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
    ASSERT_TRUE(std::holds_alternative<KeyResponseSetCommand>(command));
    EXPECT_EQ(std::get<KeyResponseSetCommand>(command).milliseconds, milliseconds);
  }
}

TEST(CommandLine, RejectsInvalidKeyResponseDelays) {
  for (const auto* value : {"-1", "17", "1.5"}) {
    const std::array argv{"bloody", "key-response-set", value};
    EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
  }
}

TEST(CommandLine, ParsesCpiProfile) {
  const std::array argv{"bloody", "cpi-profile"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiProfileCommand>(command));
  EXPECT_FALSE(std::get<CpiProfileCommand>(command).showRaw);
}

TEST(CommandLine, ParsesRawCpiProfile) {
  const std::array argv{"bloody", "raw", "cpi-profile"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiProfileCommand>(command));
  EXPECT_TRUE(std::get<CpiProfileCommand>(command).showRaw);
}

TEST(CommandLine, ParsesCpiSelectionAsAZeroBasedIndex) {
  const std::array argv{"bloody", "cpi-select", "4"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiSelectCommand>(command));
  EXPECT_EQ(std::get<CpiSelectCommand>(command).presetIndex, 3u);
}

TEST(CommandLine, RejectsCpiSelectionOutsideProtocolRange) {
  for (const auto* number : {"0", "9"}) {
    const std::array argv{"bloody", "cpi-select", number};
    EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
  }
}

TEST(CommandLine, ParsesCpiStartupAsAZeroBasedIndex) {
  const std::array argv{"bloody", "cpi-startup", "4"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiStartupCommand>(command));
  EXPECT_EQ(std::get<CpiStartupCommand>(command).presetIndex, 3u);
}

TEST(CommandLine, UsesTheSameCpiForBothAxesWhenYIsOmitted) {
  const std::array argv{"bloody", "cpi-set", "2", "1300"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiSetCommand>(command));
  const auto& edit = std::get<CpiSetCommand>(command);
  EXPECT_EQ(edit.presetIndex, 1u);
  EXPECT_EQ(edit.xCpi, 1300u);
  EXPECT_EQ(edit.yCpi, 1300u);
}

TEST(CommandLine, ParsesCustomCpiProfileSelection) {
  const std::array argv{"bloody", "cpi-custom", "disable"};
  const auto command = parseCommandLine(static_cast<i32>(argv.size()), argv.data());
  ASSERT_TRUE(std::holds_alternative<CpiCustomCommand>(command));
  EXPECT_FALSE(std::get<CpiCustomCommand>(command).enabled);
}

TEST(CommandLine, RawRequiresSubcommand) {
  const std::array argv{"bloody", "raw"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRequiresDestination) {
  const std::array argv{"bloody", "backup"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRejectsExistingDestination) {
  const std::array argv{"bloody", "backup", "."};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

TEST(App, BackupRequiresParentDirectory) {
  const std::array argv{"bloody", "backup", "/dev/null/backup.bin"};
  EXPECT_EQ(App{}.run(static_cast<i32>(argv.size()), argv.data()), 2);
}

}  // namespace
}  // namespace ob
