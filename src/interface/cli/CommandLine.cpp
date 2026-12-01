module;

#include <CLI/CLI.hpp>

module ob.cli;

import ob;

namespace ob {
namespace {

std::string validateBackupParent(const std::string& value) {
  const fs::path path{value};
  if (!path.has_filename()) {
    return "Expected a file name.";
  }
  const auto parent = path.parent_path();
  return CLI::ExistingDirectory(parent.empty() ? "." : parent.string());
}

}  // namespace

ParsedCommandLine parseCommandLine(const i32 argc, const char* const* argv) {
  std::string backupPath;
  std::string tracePath;
  std::string firmwarePath;
  std::string switchFirmwarePath;
  std::string switchMode;
  std::string clickMode;
  std::string clickPreset;
  std::string clickSwap;
  std::string recoveryMode{kProgrammingModes.front()};
  std::string recoveryPatch;
  std::string switchPatch;
  i32 presetNumber{};
  i32 keyResponseMilliseconds{};
  u16 xCpi{};
  u16 yCpi{};
  u16 reportRateHertz{};
  i32 sensorCalibrationLevel{};
  i32 brightnessLevel{};
  std::string effectName;
  std::string colorText;
  i32 wheelSlot{};
  std::string wheelColorText;
  std::vector<std::string> paletteTexts;
  i32 lightingSpeed{};
  std::string lightingWave;
  std::string channelName;
  std::string channelCurve;
  std::array<i32, 4> channelValues{};
  i32 buttonProfile{};
  std::string buttonInput;
  std::string buttonKey;
  std::vector<std::string> buttonModifiers;
  std::string mouseAction;
  std::string scrollDirection;
  std::string cpiDirection;
  std::string officeAction;
  std::string mediaAction;
  u8 sniperPreset{};
  bool noButtonAction{};
  bool saveSensorCalibration{};
  bool applyRecovery{};
  bool applySwitchMode{};
  CLI::App cli{"Inspect and configure supported Bloody mice", "bloody"};
  cli.set_version_flag("--version", "bloody " OPEN_BLOOD_VERSION);
  cli.require_subcommand(0, 1);
  cli.add_subcommand("status", "Show USB presence and read the device identity");
  const auto* buttonSlots = cli.add_subcommand("button-slots", "Read raw button slot data");
  const auto* clickProgramming = cli.add_subcommand("click-programming", "Read the saved N and 3 assignments in Click Programming");
  auto* clickProgrammingSet = cli.add_subcommand("click-programming-set", "Save and apply a bundled preset for N or 3");
  clickProgrammingSet->add_option("SELECTOR", clickMode, "Physical click mode selector")
      ->required()
      ->transform(CLI::IsMember(kProgrammableClickModes, CLI::ignore_case));
  clickProgrammingSet->add_option("PRESET", clickPreset, "Bundled Click Programming preset")
      ->required()
      ->check(CLI::IsMember(kClickPresetArguments));
  auto* clickProgrammingSwap = cli.add_subcommand("click-programming-swap", "Save and apply the left/right button swap");
  constexpr std::array clickSwapStates{"on", "off"};
  clickProgrammingSwap->add_option("STATE", clickSwap, "Left/right button swap")->required()->check(CLI::IsMember(clickSwapStates));
  auto* buttons = cli.add_subcommand("buttons", "Read button and wheel assignments");
  const auto* profileOption = buttons->add_option("--profile", buttonProfile, "Profile number (defaults to active)")
                                  ->check(CLI::Range(1, static_cast<i32>(kButtonProfileLimit)));
  const auto* buttonProfiles = cli.add_subcommand("button-profiles", "Show which Full Key Programming profiles are enabled");
  auto* buttonProfileCountSet = cli.add_subcommand("button-profile-count-set", "Set how many stored button profiles are enabled");
  buttonProfileCountSet->add_option("COUNT", buttonProfile, "Number of enabled profiles, starting from profile 1")
      ->required()
      ->check(CLI::Range(1, static_cast<i32>(kButtonProfileLimit)));
  auto* buttonProfileSelect = cli.add_subcommand("button-profile-select", "Select a saved Full Key Programming button profile");
  buttonProfileSelect->add_option("PROFILE", buttonProfile, "Profile number")
      ->required()
      ->check(CLI::Range(1, static_cast<i32>(kButtonProfileLimit)));
  const auto* buttonProfileTrigger = cli.add_subcommand("button-profile-trigger", "Read the saved mouse button that cycles profiles");
  auto* buttonProfileTriggerSet =
      cli.add_subcommand("button-profile-trigger-set", "Set the mouse button that cycles profiles, replacing its existing assignments");
  constexpr auto triggerNames = [] {
    std::array<const char*, kButtonProfileTriggerInputs.size()> names{};
    std::ranges::transform(kButtonProfileTriggerInputs, names.begin(), [](const ButtonInput input) {
      return kButtonInputNames[std::to_underlying(input)].data();
    });
    return names;
  }();
  buttonProfileTriggerSet->add_option("BUTTON", buttonInput, "Physical mouse button")
      ->required()
      ->transform(CLI::IsMember(triggerNames, CLI::ignore_case));
  auto* buttonSet = cli.add_subcommand("button-set", "Save and apply an assignment in the active custom button profile");
  buttonSet->add_option("INPUT", buttonInput, "Physical input")->required()->check(CLI::IsMember(kButtonInputNames));
  auto* actionOptions = buttonSet->add_option_group("Action");
  actionOptions->require_option(1, 1);
  const auto& buttonCatalog = bundledButtonCatalog();
  std::vector<std::string> keyNames;
  std::ranges::transform(buttonCatalog.keyboardKeys(), std::back_inserter(keyNames), &KeyboardKey::name);
  auto* keyOption = actionOptions->add_option("--key", buttonKey, "Keyboard key")->check(CLI::IsMember(keyNames));
  buttonSet->add_option("--modifier", buttonModifiers, "Modifier held with --key: ctrl, shift, alt, or gui; repeat for more")
      ->check(CLI::IsMember(kKeyboardModifierNames))
      ->needs(keyOption);
  actionOptions->add_option("--mouse", mouseAction, "Mouse button action")->check(CLI::IsMember(kMouseActionNames));
  actionOptions->add_option("--scroll", scrollDirection, "Vertical scroll action")->check(CLI::IsMember(kButtonDirectionNames));
  actionOptions->add_option("--cpi", cpiDirection, "Change CPI preset or hold the temporary override (Sniper Rifle 1)")
      ->check(CLI::IsMember(kButtonCpiActionNames));
  actionOptions->add_option("--office", officeAction, "Built-in Office Hot Keys action")->check(CLI::IsMember(kOfficeActionNames));
  std::vector<std::string> mediaNames;
  std::ranges::transform(buttonCatalog.mediaActions(), std::back_inserter(mediaNames), &MediaAction::name);
  actionOptions->add_option("--media", mediaAction, "Built-in Multi-Media Hot Keys action")->check(CLI::IsMember(mediaNames));
  actionOptions->add_option("--sniper", sniperPreset, "Captured WorkShop Sniper Rifle preset")
      ->check(CLI::Range(1, static_cast<i32>(kSniperPresetCount)));
  actionOptions->add_flag("--none", noButtonAction, "Use No Setting");
  const auto* keyResponse = cli.add_subcommand("key-response", "Read the Key Response delay saved in the mouse");
  auto* brightnessSet = cli.add_subcommand("brightness-set", "Save and apply the lighting brightness");
  brightnessSet->add_option("LEVEL", brightnessLevel, "Lighting brightness (0 turns off all lighting)")
      ->required()
      ->check(CLI::Range(0, static_cast<i32>(kMaxBrightness)));
  const auto* lighting = cli.add_subcommand("lighting", "Show lighting brightness and the saved effect");
  auto* effectSet = cli.add_subcommand("lighting-effect-set", "Save and apply a lighting effect");
  constexpr auto effectArguments = [] {
    std::array<std::string_view, kLightingEffects.size()> names{};
    std::ranges::transform(kLightingEffects, names.begin(), &LightingEffectOption::argument);
    return names;
  }();
  effectSet->add_option("EFFECT", effectName, "Lighting effect preset")->required()->check(CLI::IsMember(effectArguments));
  auto* colorSet = cli.add_subcommand("lighting-color-set", "Show a constant body color until the mouse reconnects");
  colorSet->add_option("COLOR", colorText, "Color as RRGGBB, for example ff0000")
      ->required()
      ->check(
          CLI::Validator(
              [](const std::string& text) {
                return parseLightingColor(text) ? std::string{} : std::string{"expected RRGGBB, for example ff0000"};
              },
              "RRGGBB"));
  const auto* colorReset = cli.add_subcommand("lighting-color-reset", "Return to the saved lighting effect and colors");
  const auto* wheelColor = cli.add_subcommand("wheel-color", "Show the scroll wheel colors and whether the wheel-color patch is installed");
  auto* wheelColorSet = cli.add_subcommand("wheel-color-set", "Save a scroll wheel color (requires the wheel-color patch)");
  wheelColorSet->add_option("SLOT", wheelSlot, "1, 2, or 3: click mode 1, N, or 3 in Click Programming; Key Programming shows slot 1")
      ->required()
      ->check(CLI::Range(1, static_cast<i32>(kWheelColorSlots)));
  wheelColorSet->add_option("COLOR", wheelColorText, "Red and green as RRGG00, for example ff8000; the LED has no blue")
      ->required()
      ->check(
          CLI::Validator(
              [](const std::string& text) {
                return parseWheelColor(text) ? std::string{} : std::string{"expected RRGG00, for example ff8000"};
              },
              "RRGG00"));
  const auto* wheelColorReset = cli.add_subcommand("wheel-color-reset", "Return the scroll wheel to its stock colors");
  const auto colorValidator = CLI::Validator(
      [](const std::string& text) { return parseLightingColor(text) ? std::string{} : std::string{"expected RRGGBB, for example ff0000"}; },
      "RRGGBB");
  auto* paletteSet = cli.add_subcommand("lighting-palette-set", "Save the 7 profile colors that patched Neon Glare cycles through");
  paletteSet->add_option("COLORS", paletteTexts, "Seven colors as RRGGBB")
      ->required()
      ->expected(static_cast<int>(kLightingPaletteSize))
      ->check(colorValidator);
  auto* speedSet = cli.add_subcommand("lighting-speed-set", "Save the Breathing fade speed (requires the smooth-palette patch)");
  speedSet->add_option("SPEED", lightingSpeed, "1 is slowest, 7 is fastest, 0 restores the stock speed")
      ->required()
      ->check(CLI::Range(0, static_cast<i32>(kMaxLightingSpeed)));
  auto* waveSet = cli.add_subcommand("lighting-wave-set", "Select Breathing with a fade or brightness wave (requires smooth-palette)");
  constexpr auto waveArguments = [] {
    std::array<std::string_view, kLightingWaves.size()> names{};
    std::ranges::transform(kLightingWaves, names.begin(), &LightingWaveOption::argument);
    return names;
  }();
  waveSet->add_option("WAVE", lightingWave, "fade between colors, or one color per breath shaped by sine, log, steps, or sawtooth")
      ->required()
      ->check(CLI::IsMember(waveArguments));
  auto* channelSet =
      cli.add_subcommand("lighting-channel-set", "Select Breathing with separate red, green, and blue curves (requires smooth-palette)");
  channelSet->add_option("CHANNEL", channelName, "red, green, or blue")->required()->check(CLI::IsMember(kLightingChannelNames));
  constexpr auto curveArguments = [] {
    std::array<std::string_view, kLightingCurves.size()> names{};
    std::ranges::transform(kLightingCurves, names.begin(), &LightingCurveOption::argument);
    return names;
  }();
  const auto* curveOption = channelSet->add_option("--curve", channelCurve, "triangle, sine, log, steps, sawtooth, or constant")
                                ->check(CLI::IsMember(curveArguments));
  constexpr std::array<std::pair<std::string_view, std::string_view>, 4> channelFields{{
      {"--speed", "phase added per Breathing level step; one cycle takes 128/SPEED breaths, 0 holds the phase"},
      {"--phase", "phase offset, 256 is one cycle"},
      {"--low", "channel value at the bottom of the curve"},
      {"--high", "channel value at the top of the curve"},
  }};
  std::array<const CLI::Option*, 4> channelOptions{};
  for (usize index = 0; index < channelFields.size(); ++index) {
    channelOptions[index] =
        channelSet->add_option(std::string{channelFields[index].first}, channelValues[index], std::string{channelFields[index].second})
            ->check(CLI::Range(0, 255));
  }
  const auto* reportingRate = cli.add_subcommand("report-rate", "Show the active and saved reporting rates");
  auto* reportingRateSet = cli.add_subcommand("report-rate-set", "Save and apply the reporting rate");
  reportingRateSet->add_option("HZ", reportRateHertz, "Reporting rate in hertz")->required()->check(CLI::IsMember(kReportingRates));
  const auto* sensorCalibration = cli.add_subcommand("calibration", "Show the active and saved sensor calibration levels");
  auto* sensorCalibrationSet = cli.add_subcommand("calibration-set", "Save and apply a manual sensor calibration level");
  sensorCalibrationSet->add_option("LEVEL", sensorCalibrationLevel, "Manual calibration level")
      ->required()
      ->check(CLI::Range(static_cast<i32>(kMinSensorCalibrationLevel), static_cast<i32>(kMaxSensorCalibrationLevel)));
  const auto* sensorCalibrationDefault =
      cli.add_subcommand("calibration-default", "Save and apply the sensor's default calibration (WorkShop's Preset mode)");
  auto* sensorCalibrationAuto = cli.add_subcommand("calibration-auto", "Measure a sensor calibration level interactively");
  sensorCalibrationAuto->add_flag("--save", saveSensorCalibration, "Apply and save the measured level");
  auto* keyResponseSet = cli.add_subcommand("key-response-set", "Save and apply the Key Response delay");
  keyResponseSet->add_option("MS", keyResponseMilliseconds, "Key Response delay in milliseconds")
      ->required()
      ->check(CLI::Range(0, static_cast<i32>(kMaxKeyResponseMilliseconds)));
  const auto* cpiProfile = cli.add_subcommand("cpi-profile", "Show the active CPI preset and settings saved in flash");
  auto* cpiSelect = cli.add_subcommand("cpi-select", "Select an enabled CPI preset until the mouse restarts");
  auto* cpiStartup = cli.add_subcommand("cpi-startup", "Save an enabled custom CPI preset for power-on");
  auto* cpiSet = cli.add_subcommand("cpi-set", "Save X and Y values for a custom CPI preset");
  auto* cpiEnable = cli.add_subcommand("cpi-enable", "Enable the next disabled custom CPI preset");
  auto* cpiDisable = cli.add_subcommand("cpi-disable", "Disable the last enabled custom CPI preset");
  for (auto* command : {cpiSelect, cpiStartup, cpiSet, cpiEnable, cpiDisable}) {
    command->add_option("PRESET", presetNumber, "Preset number shown by cpi-profile")
        ->required()
        ->check(CLI::Range(1, static_cast<i32>(kMaxCpiPresets)));
  }
  cpiSet->add_option("X", xCpi, "X-axis CPI in steps of 100")->required()->check(CLI::Range(kCpiStep, kMaxSupportedCpi));
  cpiSet->add_option("Y", yCpi, "Y-axis CPI in steps of 100 (defaults to X)")->check(CLI::Range(kCpiStep, kMaxSupportedCpi));
  auto* cpiCustom = cli.add_subcommand("cpi-custom", "Choose the saved CPI profile source");
  cpiCustom->require_subcommand(1, 1);
  const auto* enableCustom = cpiCustom->add_subcommand("enable", "Use the custom CPI profile after reconnecting");
  cpiCustom->add_subcommand("disable", "Use the factory CPI profile after reconnecting");
  auto* raw = cli.add_subcommand("raw", "Show raw device data for debugging");
  raw->require_subcommand(1, 1);
  const auto* rawCpiProfile = raw->add_subcommand("cpi-profile", "Show the raw words of the saved CPI presets");
  auto* backup = cli.add_subcommand("backup", "Save two matching reads of the device flash to a new file");
  const auto* reset = cli.add_subcommand("reset", "Switch to factory CPI and button profiles and restart the mouse");
  const auto* restart = cli.add_subcommand("restart", "Restart the mouse and report its USB state");
  const auto* enterBootloader = cli.add_subcommand("enter-bootloader", "Restart a supported mouse in its firmware loader");
  auto* recover = cli.add_subcommand("recover", "Validate or restore verified factory firmware");
  recover->add_option("FIRMWARE", firmwarePath, "Verified WorkShop .sn8encode5 factory image (default: the bundled image)")
      ->check(CLI::ExistingFile);
  recover->add_option("--mode", recoveryMode, "Programming mode to restore")
      ->check(CLI::IsMember(kProgrammingModes))
      ->capture_default_str();
  recover->add_flag("--apply", applyRecovery, "Restore the verified image (overwrites saved settings)");
  constexpr auto patchArguments = [] {
    std::array<std::string_view, kFirmwarePatches.size()> names{};
    std::ranges::transform(kFirmwarePatches, names.begin(), &FirmwarePatch::argument);
    return names;
  }();
  recover->add_option("--patch", recoveryPatch, "Modify the verified image before writing it")->check(CLI::IsMember(patchArguments));
  auto* switchProgrammingMode = cli.add_subcommand("switch-mode", "Switch the mouse between Key and Click Programming");
  switchProgrammingMode->add_option("MODE", switchMode, "Programming mode to install")->required()->check(CLI::IsMember(kProgrammingModes));
  switchProgrammingMode
      ->add_option("FIRMWARE", switchFirmwarePath, "Verified WorkShop .sn8encode5 factory image (default: the bundled image)")
      ->check(CLI::ExistingFile);
  switchProgrammingMode->add_flag("--apply", applySwitchMode, "Switch modes and overwrite saved settings with factory defaults");
  switchProgrammingMode
      ->add_option("--patch", switchPatch, "Modify the verified image and install it even if the mode is unchanged")
      ->check(CLI::IsMember(patchArguments));
  auto* traceShow = cli.add_subcommand("trace-show", "Print a saved HID trace");
  traceShow->add_option("FILE", tracePath, "A .hidtrace file from the log directory")->required()->check(CLI::ExistingFile);
  backup->add_option("PATH", backupPath, "New file in an existing directory")
      ->required()
      ->check(validateBackupParent)
      ->check(CLI::NonexistentPath);
  cli.footer(
      "Runs status when no subcommand is supplied.\n"
      "Exit codes: 0 = success, 1 = operation failed, 2 = invalid arguments.");
  try {
    cli.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return CommandLineExit{cli.exit(error) == 0 ? 0 : 2};
  }

  if (backup->parsed()) {
    return BackupCommand{std::move(backupPath)};
  }
  if (traceShow->parsed()) {
    return TraceShowCommand{std::move(tracePath)};
  }
  if (reset->parsed()) {
    return ResetCommand{};
  }
  if (restart->parsed()) {
    return RestartCommand{};
  }
  if (enterBootloader->parsed()) {
    return EnterBootloaderCommand{};
  }
  const auto modeFromArgument = [&](const std::string_view name) {
    return static_cast<FlashFormat>(std::ranges::find(kProgrammingModes, name) - kProgrammingModes.begin());
  };
  const auto patchFromArgument = [](const std::string_view name) -> const FirmwarePatch* {
    const auto found = std::ranges::find(kFirmwarePatches, name, &FirmwarePatch::argument);
    return found == kFirmwarePatches.end() ? nullptr : &*found;
  };
  if (recover->parsed()) {
    return RecoverCommand{std::move(firmwarePath), modeFromArgument(recoveryMode), applyRecovery, patchFromArgument(recoveryPatch)};
  }
  if (switchProgrammingMode->parsed()) {
    return SwitchModeCommand{std::move(switchFirmwarePath), modeFromArgument(switchMode), applySwitchMode, patchFromArgument(switchPatch)};
  }
  if (buttonSlots->parsed()) {
    return ButtonSlotsCommand{};
  }
  if (clickProgramming->parsed()) {
    return ClickProgrammingCommand{};
  }
  if (clickProgrammingSet->parsed()) {
    const auto selector = static_cast<usize>(std::ranges::find(kProgrammableClickModes, clickMode) - kProgrammableClickModes.begin());
    const auto preset = static_cast<usize>(std::ranges::find(kClickPresetArguments, clickPreset) - kClickPresetArguments.begin());
    return ClickProgrammingSetCommand{ClickPresetChange{.modeIndex = selector, .preset = kWritableClickPresets[preset]}};
  }
  if (clickProgrammingSwap->parsed()) {
    return ClickProgrammingSetCommand{ClickSwapChange{clickSwap == "on"}};
  }
  if (buttons->parsed()) {
    return ButtonsCommand{.profile = profileOption->count() ? std::optional{static_cast<u8>(buttonProfile - 1)} : std::nullopt};
  }
  if (buttonProfileSelect->parsed()) {
    return ButtonProfileSelectCommand{.profile = static_cast<u8>(buttonProfile - 1)};
  }
  if (buttonProfiles->parsed()) {
    return ButtonProfilesCommand{};
  }
  if (buttonProfileCountSet->parsed()) {
    return ButtonProfileCountSetCommand{.enabledCount = static_cast<u8>(buttonProfile)};
  }
  if (buttonProfileTrigger->parsed()) {
    return ButtonProfileTriggerCommand{};
  }
  if (buttonProfileTriggerSet->parsed()) {
    const auto input = std::ranges::find(kButtonInputNames, buttonInput) - kButtonInputNames.begin();
    return ButtonProfileTriggerSetCommand{.input = static_cast<ButtonInput>(input)};
  }
  if (buttonSet->parsed()) {
    const auto indexOf = [](const auto& names, const std::string& name) {
      return static_cast<u8>(std::ranges::find(names, name) - names.begin());
    };
    ButtonAction action{.kind = ButtonActionKind::unassigned};
    if (!buttonKey.empty()) {
      u8 modifiers = 0;
      for (const auto& modifier : buttonModifiers) {
        modifiers |= static_cast<u8>(1u << indexOf(kKeyboardModifierNames, modifier));
      }
      action = {ButtonActionKind::keyboard, buttonCatalog.keyboardKey(buttonKey)->usage, modifiers};
    } else if (!mouseAction.empty()) {
      action = {ButtonActionKind::mouse, indexOf(kMouseActionNames, mouseAction)};
    } else if (!scrollDirection.empty()) {
      action = {ButtonActionKind::scroll, indexOf(kButtonDirectionNames, scrollDirection)};
    } else if (!cpiDirection.empty()) {
      action = {ButtonActionKind::cpi, indexOf(kButtonCpiActionNames, cpiDirection)};
    } else if (!officeAction.empty()) {
      action = {ButtonActionKind::office, indexOf(kOfficeActionNames, officeAction)};
    } else if (!mediaAction.empty()) {
      action = {ButtonActionKind::media, indexOf(mediaNames, mediaAction)};
    } else if (sniperPreset != 0) {
      action = {ButtonActionKind::sniper, sniperPreset};
    }
    return ButtonSetCommand{.input = static_cast<ButtonInput>(indexOf(kButtonInputNames, buttonInput)), .action = action};
  }
  if (keyResponse->parsed()) {
    return KeyResponseCommand{};
  }
  if (keyResponseSet->parsed()) {
    return KeyResponseSetCommand{.milliseconds = static_cast<u8>(keyResponseMilliseconds)};
  }
  if (brightnessSet->parsed()) {
    return BrightnessSetCommand{.level = static_cast<u8>(brightnessLevel)};
  }
  if (lighting->parsed()) {
    return LightingCommand{};
  }
  if (effectSet->parsed()) {
    return LightingEffectSetCommand{.effect = std::ranges::find(kLightingEffects, effectName, &LightingEffectOption::argument)->effect};
  }
  if (colorSet->parsed()) {
    return LightingColorSetCommand{.color = *parseLightingColor(colorText)};
  }
  if (colorReset->parsed()) {
    return LightingColorResetCommand{};
  }
  if (wheelColor->parsed()) {
    return WheelColorCommand{};
  }
  if (wheelColorSet->parsed()) {
    return WheelColorSetCommand{.slot = static_cast<usize>(wheelSlot - 1), .color = *parseWheelColor(wheelColorText)};
  }
  if (wheelColorReset->parsed()) {
    return WheelColorResetCommand{};
  }
  if (waveSet->parsed()) {
    return LightingWaveSetCommand{.wave = std::ranges::find(kLightingWaves, lightingWave, &LightingWaveOption::argument)->wave};
  }
  if (speedSet->parsed()) {
    return LightingSpeedSetCommand{.speed = static_cast<u8>(lightingSpeed)};
  }
  if (channelSet->parsed()) {
    const auto value = [&](const usize index) {
      return channelOptions[index]->count() != 0 ? std::optional{static_cast<u8>(channelValues[index])} : std::nullopt;
    };
    LightingChannelSetCommand command{
        .channel = static_cast<usize>(std::ranges::find(kLightingChannelNames, channelName) - kLightingChannelNames.begin()),
        .change = {.speed = value(0), .curve = std::nullopt, .phase = value(1), .low = value(2), .high = value(3)},
    };
    if (curveOption->count() != 0) {
      command.change.curve = std::ranges::find(kLightingCurves, channelCurve, &LightingCurveOption::argument)->curve;
    }
    return command;
  }
  if (paletteSet->parsed()) {
    LightingPalette palette{};
    std::ranges::transform(paletteTexts, palette.begin(), [](const std::string& text) { return *parseLightingColor(text); });
    return LightingPaletteSetCommand{.palette = palette};
  }
  if (reportingRate->parsed()) {
    return ReportingRateCommand{};
  }
  if (reportingRateSet->parsed()) {
    return ReportingRateSetCommand{.hertz = reportRateHertz};
  }
  if (sensorCalibration->parsed()) {
    return SensorCalibrationCommand{};
  }
  if (sensorCalibrationSet->parsed()) {
    return SensorCalibrationSetCommand{.level = static_cast<u8>(sensorCalibrationLevel)};
  }
  if (sensorCalibrationDefault->parsed()) {
    return SensorCalibrationDefaultCommand{};
  }
  if (sensorCalibrationAuto->parsed()) {
    return SensorCalibrationAutoCommand{.save = saveSensorCalibration};
  }
  if (cpiProfile->parsed()) {
    return CpiProfileCommand{};
  }
  if (cpiSelect->parsed()) {
    return CpiSelectCommand{.presetIndex = static_cast<usize>(presetNumber - 1)};
  }
  if (cpiStartup->parsed()) {
    return CpiStartupCommand{.presetIndex = static_cast<usize>(presetNumber - 1)};
  }
  if (cpiSet->parsed()) {
    return CpiSetCommand{.presetIndex = static_cast<usize>(presetNumber - 1), .xCpi = xCpi, .yCpi = yCpi == 0 ? xCpi : yCpi};
  }
  if (cpiEnable->parsed() || cpiDisable->parsed()) {
    return CpiPresetAvailabilityCommand{.presetIndex = static_cast<usize>(presetNumber - 1), .enabled = cpiEnable->parsed()};
  }
  if (cpiCustom->parsed()) {
    return CpiCustomCommand{.enabled = enableCustom->parsed()};
  }
  if (rawCpiProfile->parsed()) {
    return CpiProfileCommand{.showRaw = true};
  }
  return StatusCommand{};
}

}  // namespace ob
