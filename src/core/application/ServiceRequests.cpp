module;

#include <fmt/format.h>
#include <nlohmann/json.hpp>
// MSVC does not let importers of tlr reach the ExceptionChain formatter from its
// global module fragment, so units that log exception chains include it.
#include <backtrace/errors/formatter.hpp>

module ob;

namespace ob {
namespace {

using Json = nlohmann::json;
using Cancelled = std::function<bool()>;
using SettingsWrite = std::function<Json(const Cancelled&)>;

template <typename T>
concept JsonValue = std::constructible_from<Json, const T&>;

Json failure(const std::string_view code, const std::string_view message) {
  return {{"version", kServiceProtocolVersion}, {"error", {{"code", code}, {"message", message}}}};
}

template <JsonValue T>
Json nullable(const std::optional<T>& value) {
  return value ? Json(*value) : Json(nullptr);
}

// Protocol numbers are one-based; engine indexes are zero-based.
template <std::integral T>
Json ordinal(const std::optional<T>& index) {
  return index ? Json(*index + 1) : Json(nullptr);
}

const Json& member(const Json& object, const std::string_view key) {
  const auto found = object.find(key);
  if (found == object.end()) {
    throw InvalidRequestError("{} is required.", key);
  }
  return *found;
}

// Reads an integer in [minimum, maximum]. Name T explicitly: the limits do not deduce it.
template <std::unsigned_integral T>
T integer(const Json& object, const std::string_view key, const std::type_identity_t<T> minimum, const std::type_identity_t<T> maximum) {
  const auto& value = member(object, key);
  if (!value.is_number_integer() || (!value.is_number_unsigned() && value.get<i64>() < 0)) {
    throw InvalidRequestError("{} must be a nonnegative integer.", key);
  }
  const auto number = value.get<u64>();
  if (number < minimum || number > maximum) {
    throw InvalidRequestError("{} must be between {} and {}.", key, minimum, maximum);
  }
  return static_cast<T>(number);
}

std::string_view text(const Json& object, const std::string_view key) {
  const auto& value = member(object, key);
  if (!value.is_string()) {
    throw InvalidRequestError("{} must be a string.", key);
  }
  return value.get_ref<const std::string&>();
}

bool boolean(const Json& object, const std::string_view key) {
  const auto& value = member(object, key);
  if (!value.is_boolean()) {
    throw InvalidRequestError("{} must be a boolean.", key);
  }
  return value.get<bool>();
}

// The optional "params" object of a request or command.
Json parameters(const Json& object) {
  auto params = object.value("params", Json::object());
  if (!params.is_object()) {
    throw InvalidRequestError("params must be a JSON object.");
  }
  return params;
}

// Returns the index of the option whose projected name matches `name`.
template <std::ranges::random_access_range Options, typename Projection = std::identity>
  requires std::equality_comparable_with<std::invoke_result_t<Projection&, std::ranges::range_reference_t<const Options>>, std::string_view>
u8 option(const std::string_view key, const std::string_view name, const Options& options, Projection projection = {}) {
  const auto match = std::ranges::find(options, name, projection);
  if (match == std::ranges::end(options)) {
    throw InvalidRequestError("{} has no option {}.", key, name);
  }
  return static_cast<u8>(std::ranges::distance(std::ranges::begin(options), match));
}

std::string_view modeName(const FlashFormat mode) {
  return mode == FlashFormat::keyProgramming ? kProgrammingModes[0] : kProgrammingModes[1];
}

std::string_view stateName(const ConnectionState state) {
  switch (state) {
    case ConnectionState::ready:
      return "ready";
    case ConnectionState::detected:
      return "detected";
    case ConnectionState::bootloader:
      return "bootloader";
  }
  std::unreachable();
}

Json deviceJson(const DeviceStatus& device) {
  Json identity;
  if (device.identity) {
    const auto& data = *device.identity;
    const auto& catalog = bundledDeviceCatalog();
    const auto* profile = catalog.resolve(
        device.vendorId, device.productId, data.configurationPage, {data.configurationUsage, data.firmwareFamily, data.firmwareVersion});
    Json mode;
    if (profile) {
      const auto layout = std::ranges::find_if(profile->flashLayouts, [&](const FlashLayout& item) {
        return item.configurationUsage == data.configurationUsage && item.firmwareVersion == data.firmwareVersion;
      });
      if (layout != profile->flashLayouts.end()) {
        mode = modeName(layout->format);
      }
    }
    identity = {
        {"modelId", data.modelId},
        {"modelName", data.modelName},
        {"mode", std::move(mode)},
        {"firmwareVersion", data.firmwareVersion},
        {"firmwareFamily", data.firmwareFamily},
        {"configurationPage", data.configurationPage},
        {"configurationUsage", data.configurationUsage},
    };
  }
  return {
      {"vendorId", device.vendorId},
      {"productId", device.productId},
      {"usbProduct", device.usbProduct},
      {"locationId", nullable(device.locationId)},
      // JSON numbers lose precision above 2^53, so the identifier travels as a string.
      {"connectionId", device.connectionId ? Json(std::to_string(*device.connectionId)) : Json(nullptr)},
      {"state", stateName(device.state)},
      {"detail", device.detail},
      {"identity", std::move(identity)},
  };
}

Json cpiTableJson(const CpiTable& table) {
  auto presets = Json::array();
  for (usize index = 0; index < table.presets.size(); ++index) {
    const auto& preset = table.presets[index];
    presets.push_back({
        {"number", index + 1},
        {"enabled", table.enabledPresetCount ? Json(index < *table.enabledPresetCount) : Json(nullptr)},
        {"axes", preset.cpi ? Json{{"x", preset.cpi->x}, {"y", preset.cpi->y}} : Json(nullptr)},
    });
  }
  return {
      {"startupPreset", table.initialPresetIndex + 1},
      {"enabledCount", nullable(table.enabledPresetCount)},
      {"presets", std::move(presets)},
  };
}

std::string_view clickPresetId(const ClickPreset preset) {
  const auto match = std::ranges::find(kWritableClickPresets, preset);
  if (match != kWritableClickPresets.end()) {
    return kClickPresetArguments[static_cast<usize>(match - kWritableClickPresets.begin())];
  }
  return preset == ClickPreset::noSequence ? "none" : "unknown";
}

Json clickAssignmentsJson(const ClickAssignments& assignments) {
  auto result = Json::object();
  for (usize index = 0; index < assignments.size(); ++index) {
    result[kProgrammableClickModes[index]] = clickPresetId(assignments[index]);
  }
  return result;
}

ButtonAction buttonAction(const Json& action) {
  if (!action.is_object()) {
    throw InvalidRequestError("action must be a JSON object.");
  }
  const auto kind = text(action, "kind");
  if (kind == "none") {
    return {ButtonActionKind::unassigned};
  }
  if (kind == "keyboard") {
    if (action.contains("modifiers")) {
      throw InvalidRequestError("Combined keyboard modifiers are unavailable.");
    }
    return {ButtonActionKind::keyboard, integer<u8>(action, "usage", 0, 255)};
  }
  if (kind == "sniper") {
    return {ButtonActionKind::sniper, integer<u8>(action, "preset", 1, kSniperPresetCount)};
  }
  constexpr std::array<std::string_view, 5> kNamedKinds{"mouse", "cpi", "scroll", "office", "media"};
  if (std::ranges::find(kNamedKinds, kind) == kNamedKinds.end()) {
    throw InvalidRequestError("Unknown button action kind {}.", kind);
  }
  const auto name = text(action, "name");
  if (kind == "mouse") {
    return {ButtonActionKind::mouse, option("name", name, kMouseActionNames)};
  }
  if (kind == "cpi") {
    return {ButtonActionKind::cpi, option("name", name, kButtonCpiActionNames)};
  }
  if (kind == "scroll") {
    return {ButtonActionKind::scroll, option("name", name, kButtonDirectionNames)};
  }
  if (kind == "office") {
    return {ButtonActionKind::office, option("name", name, kOfficeActionNames)};
  }
  return {ButtonActionKind::media, option("name", name, bundledButtonCatalog().mediaActions(), &MediaAction::name)};
}

Json lightingJson(const LightingStatus& status) {
  Json effect;
  if (status.savedEffect) {
    const auto match = std::ranges::find(kLightingEffects, *status.savedEffect, &LightingEffectOption::effect);
    if (match != kLightingEffects.end()) {
      effect = match->argument;
    }
  }
  return {
      {"activeBrightness", status.activeBrightness},
      {"savedBrightness", nullable(status.savedBrightness)},
      {"savedEffect", std::move(effect)},
  };
}

Json sensorCalibrationJson(const SensorCalibration& calibration) {
  return {{"level", calibration.level}, {"manual", calibration.manual}};
}

Json buttonCatalog() {
  const auto& catalog = bundledButtonCatalog();
  auto office = Json::array();
  for (const auto& action : catalog.officeActions()) {
    office.push_back({{"name", action.name}, {"label", action.label}, {"menu", action.menu.value_or("shortcuts")}});
  }
  auto media = Json::array();
  for (const auto& action : catalog.mediaActions()) {
    media.push_back({{"name", action.name}, {"label", action.label}});
  }
  return {{"office", std::move(office)}, {"media", std::move(media)}};
}

Json firmwareCatalog() {
  auto images = Json::array();
  for (const auto& profile : bundledDeviceCatalog().profiles()) {
    for (const auto& layout : profile.flashLayouts) {
      if (layout.recoveryImage) {
        images.push_back({
            {"modelId", profile.id},
            {"modelName", profile.modelName},
            {"mode", modeName(layout.format)},
            {"version", layout.firmwareVersion},
            {"filename", fs::path(layout.recoveryImage->file).filename().string()},
        });
      }
    }
  }
  return images;
}

RecoveryImage catalogFirmware(const Json& params) {
  const auto& catalog = bundledDeviceCatalog();
  const auto model = text(params, "modelId");
  const auto mode = text(params, "mode");
  const auto version = integer<u8>(params, "version", 0, 255);
  const auto profiles = catalog.profiles();
  const auto profile = std::ranges::find(profiles, model, &DeviceProfile::id);
  if (profile != profiles.end()) {
    for (const auto& layout : profile->flashLayouts) {
      if (modeName(layout.format) == mode && layout.firmwareVersion == version && layout.recoveryImage) {
        return bundledRecoveryImage(*profile, layout);
      }
    }
  }
  throw InvalidRequestError("No bundled image matches the requested model, mode, and version.");
}

Json limits() {
  auto rates = Json::array();
  for (const auto& rate : kReportingRates) {
    rates.push_back(rate.first);
  }
  auto effects = Json::array();
  for (const auto& effect : kLightingEffects) {
    effects.push_back({{"id", effect.argument}, {"label", effect.label}});
  }
  return {
      {"cpi", {{"min", kCpiStep}, {"max", kMaxSupportedCpi}, {"step", kCpiStep}}},
      {"reportingRates", std::move(rates)},
      {"buttonDelayMs", {{"min", 0}, {"max", kMaxKeyResponseMilliseconds}}},
      {"calibrationLevel", {{"min", kMinSensorCalibrationLevel}, {"max", kMaxSensorCalibrationLevel}}},
      {"brightness", {{"min", 0}, {"max", kMaxBrightness}}},
      {"lightingEffects", std::move(effects)},
  };
}

inline constexpr auto kButtonPresetCount = static_cast<u8>(kButtonProfileLimit);

std::optional<Json> read(const std::string_view method, const Json& params, const ServiceHost& host) {
  const auto& cancelled = host.cancelled;
  if (method == "service.info") {
    return Json{{"protocolVersion", kServiceProtocolVersion}, {"limits", limits()}};
  }
  if (method == "devices.scan") {
    auto devices = Json::array();
    for (const auto& device : scanDevices()) {
      devices.push_back(deviceJson(device));
    }
    const bool granted = !host.inputAccessGranted || host.inputAccessGranted();
    return Json{{"devices", std::move(devices)}, {"inputMonitoringGranted", granted}};
  }
  if (method == "firmware.catalog") {
    return Json{{"images", firmwareCatalog()}};
  }
  if (method == "buttons.catalog") {
    return buttonCatalog();
  }
  if (method == "bootloader.identify") {
    return Json{{"modelId", nullable(identifyRecoveryModel())}};
  }
  if (method == "cpi.get") {
    const auto status = readCpiProfileStatus(cancelled);
    const auto source = status.saved.source;
    return Json{
        {"source",
         source == CpiProfileSource::custom    ? "custom"
         : source == CpiProfileSource::factory ? "factory"
                                               : "unknown"},
        {"activePreset", ordinal(status.activePresetIndex)},
        {"override", status.cpiOverride},
        {"factory", cpiTableJson(status.saved.factory)},
        {"custom", status.saved.custom ? cpiTableJson(*status.saved.custom) : Json(nullptr)},
        {"maxCpi", status.saved.maxCpi},
    };
  }
  if (method == "reportingRate.get") {
    const auto status = readReportingRateStatus(cancelled);
    return Json{
        {"savedHz", status.savedCode ? nullable(decodeReportingRate(*status.savedCode)) : Json(nullptr)},
        {"activeHz", status.liveCode ? nullable(decodeReportingRate(*status.liveCode)) : Json(nullptr)},
        {"maxHz", status.maxHz},
    };
  }
  if (method == "buttonDelay.get") {
    const auto status = readSavedKeyResponse(cancelled);
    return Json{{"milliseconds", status.milliseconds}, {"custom", status.customProfile}};
  }
  if (method == "calibration.get") {
    const auto status = readSensorCalibrationStatus(cancelled);
    return Json{
        {"active", sensorCalibrationJson(status.active)},
        {"saved", status.saved ? sensorCalibrationJson(*status.saved) : Json(nullptr)},
    };
  }
  if (method == "lighting.get") {
    return lightingJson(readLighting(cancelled));
  }
  if (method == "buttons.presets") {
    const auto status = readButtonProfileStatus(cancelled);
    return Json{{"active", status.activeIndex + 1}, {"enabledCount", status.enabledCount}, {"storedCount", status.storedCount}};
  }
  if (method == "buttons.trigger") {
    const auto input = readButtonProfileTrigger(cancelled);
    return Json{{"input", input ? Json(kButtonInputNames[std::to_underlying(*input)]) : Json(nullptr)}};
  }
  if (method == "buttons.get") {
    std::optional<u8> preset;
    if (params.contains("preset")) {
      preset = static_cast<u8>(integer<u8>(params, "preset", 1, kButtonPresetCount) - 1);
    }
    const auto assignments = readButtonAssignments(preset, cancelled);
    auto inputs = Json::object();
    for (usize index = 0; index < assignments.inputs.size(); ++index) {
      const auto& input = assignments.inputs[index];
      inputs[kButtonInputNames[index]] = {
          {"label", input.action},
          {"keyboardUsage", nullable(input.keyboardUsage)},
          {"cpiAction", input.cpiAction ? Json(kButtonCpiActionNames[std::to_underlying(*input.cpiAction)]) : Json(nullptr)},
          {"pressWord", input.words.press},
          {"releaseWord", nullable(input.words.release)},
      };
    }
    return Json{{"preset", assignments.tableIndex + 1}, {"custom", assignments.customProfile}, {"inputs", std::move(inputs)}};
  }
  if (method == "click.get") {
    const auto status = readClickProgramming(cancelled);
    Json custom;
    if (status.custom) {
      custom = {
          {"assignments", clickAssignmentsJson(status.custom->assignments)},
          {"enabled", status.custom->enabled},
          {"swapped", status.custom->swappedButtons},
      };
    }
    return Json{{"factory", clickAssignmentsJson(status.factory)}, {"custom", std::move(custom)}};
  }
  return std::nullopt;
}

// Binds an engine write that takes `arguments` followed by the cancellation check.
template <typename Operation, typename... Arguments>
  requires std::invocable<const Operation&, const Arguments&..., const Cancelled&>
SettingsWrite setting(Operation operation, Arguments... arguments) {
  return [operation = std::move(operation), ... arguments = std::move(arguments)](const Cancelled& cancelled) {
    std::invoke(operation, arguments..., cancelled);
    return Json::object();
  };
}

// Validates a settings write before any device access and returns the bound write.
std::optional<SettingsWrite> prepareSettingsWrite(const std::string_view method, const Json& params) {
  const auto preset = [&] { return integer<usize>(params, "preset", 1, kMaxCpiPresets) - 1; };
  if (method == "cpi.select") {
    return setting(selectCpiPreset, preset());
  }
  if (method == "cpi.setStartup") {
    return setting(saveStartupCpiPreset, preset());
  }
  if (method == "cpi.set") {
    const auto index = preset();
    // The mouse's own limit, from cpi.get, is checked when the preset is encoded.
    const auto x = integer<u16>(params, "x", kCpiStep, kMaxSupportedCpi);
    const auto y = integer<u16>(params, "y", kCpiStep, kMaxSupportedCpi);
    if (x % kCpiStep || y % kCpiStep) {
      throw InvalidRequestError("CPI values must be multiples of {}.", kCpiStep);
    }
    return setting(saveCpiPreset, index, CpiAxes{x, y});
  }
  if (method == "cpi.setPresetEnabled") {
    return setting(setCpiPresetEnabled, preset(), boolean(params, "enabled"));
  }
  if (method == "cpi.setCustomEnabled") {
    return setting(setCustomCpiEnabled, boolean(params, "enabled"));
  }
  if (method == "reportingRate.set") {
    const auto hertz = integer<u16>(params, "hertz", 0, std::numeric_limits<u16>::max());
    if (std::ranges::none_of(kReportingRates, [&](const auto& rate) { return rate.first == hertz; })) {
      throw InvalidRequestError("Unsupported reporting rate of {} Hz.", hertz);
    }
    return setting(saveReportingRate, hertz);
  }
  if (method == "buttonDelay.set") {
    return setting(saveKeyResponse, integer<u8>(params, "milliseconds", 0, kMaxKeyResponseMilliseconds));
  }
  if (method == "calibration.set") {
    return setting(saveSensorCalibration, integer<u8>(params, "level", kMinSensorCalibrationLevel, kMaxSensorCalibrationLevel));
  }
  if (method == "calibration.setDefault") {
    return setting(saveDefaultSensorCalibration);
  }
  if (method == "lighting.setBrightness") {
    return setting(saveBrightness, integer<u8>(params, "level", 0, kMaxBrightness));
  }
  if (method == "lighting.setEffect") {
    const auto index = option("effect", text(params, "effect"), kLightingEffects, &LightingEffectOption::argument);
    return setting(saveLightingEffect, kLightingEffects[index].effect);
  }
  if (method == "buttons.selectPreset") {
    return setting(selectButtonProfile, static_cast<u8>(integer<u8>(params, "preset", 1, kButtonPresetCount) - 1));
  }
  if (method == "buttons.setEnabledCount") {
    const auto count = integer<u8>(params, "count", 1, kButtonPresetCount);
    return [count](const Cancelled& cancelled) { return Json{{"enabledCount", saveButtonProfileCount(count, cancelled)}}; };
  }
  if (method == "buttons.setTrigger") {
    const auto input = static_cast<ButtonInput>(option("input", text(params, "input"), kButtonInputNames));
    if (std::ranges::find(kButtonProfileTriggerInputs, input) == kButtonProfileTriggerInputs.end()) {
      throw InvalidRequestError("This input cannot cycle button presets.");
    }
    return setting(saveButtonProfileTrigger, input);
  }
  if (method == "buttons.assign") {
    const auto input = static_cast<ButtonInput>(option("input", text(params, "input"), kButtonInputNames));
    return setting(saveButtonAssignment, input, buttonAction(member(params, "action")));
  }
  if (method == "click.assign") {
    const auto input = option("input", text(params, "input"), kProgrammableClickModes);
    const auto action = option("action", text(params, "action"), kClickPresetArguments);
    const ClickProgrammingChange change = ClickPresetChange{.modeIndex = input, .preset = kWritableClickPresets[action]};
    return setting(saveClickProgramming, change);
  }
  if (method == "click.swap") {
    return setting(saveClickProgramming, ClickProgrammingChange{ClickSwapChange{.enabled = boolean(params, "enabled")}});
  }
  return std::nullopt;
}

void verifyConnection(const std::string_view connectionId, const ConnectionState expectedState) {
  const auto devices = scanDevices();
  if (devices.size() != 1 || devices.front().state != expectedState || !devices.front().connectionId ||
      std::to_string(*devices.front().connectionId) != connectionId) {
    throw DeviceError("The mouse connection changed. Refresh its settings and try again.");
  }
}

// The loader enumerates again when macOS resets its USB connection or when UTM attaches and
// releases it, so its connection ID is not stable. Recovery accepts the single loader present.
void verifyLoader() {
  const auto devices = scanDevices();
  if (devices.size() != 1 || devices.front().state != ConnectionState::bootloader) {
    throw DeviceError("The mouse connection changed. Refresh its settings and try again.");
  }
}

Json applySettings(const Json& params, const Cancelled& cancelled) {
  const auto connectionId = text(params, "connectionId");
  const auto& commands = member(params, "commands");
  if (!commands.is_array() || commands.empty()) {
    throw InvalidRequestError("commands must be a nonempty JSON array.");
  }
  std::vector<SettingsWrite> writes;
  writes.reserve(commands.size());
  for (const auto& command : commands) {
    if (!command.is_object()) {
      throw InvalidRequestError("Each command must be a JSON object.");
    }
    const auto method = text(command, "method");
    auto write = prepareSettingsWrite(method, parameters(command));
    if (!write) {
      throw InvalidRequestError("{} is not a settings write.", method);
    }
    writes.push_back(std::move(*write));
  }

  const DeviceLock lock;
  verifyConnection(connectionId, ConnectionState::ready);
  for (const auto& write : writes) {
    if (cancelled && cancelled()) {
      throw DeviceError("The client disconnected before the next setting could be written.");
    }
    write(cancelled);
  }
  return Json::object();
}

std::optional<Json> write(const std::string_view method, const Json& params, const Cancelled& cancelled) {
  if (auto setting = prepareSettingsWrite(method, params)) {
    return (*setting)(cancelled);
  }
  if (method == "device.apply") {
    return applySettings(params, cancelled);
  }
  if (method == "calibration.measureStart") {
    startSensorCalibrationMeasurement(cancelled);
    return Json::object();
  }
  if (method == "calibration.measureFinish") {
    return Json{{"level", finishSensorCalibrationMeasurement(cancelled)}};
  }
  if (method == "calibration.measureCancel") {
    cancelSensorCalibrationMeasurement();
    return Json::object();
  }
  if (method == "device.restart") {
    return deviceJson(restartDevice(RestartAction::restart, cancelled));
  }
  if (method == "device.reset") {
    resetSettings(cancelled);
    return Json::object();
  }
  if (method == "firmware.switch" || method == "firmware.recover") {
    const auto image = catalogFirmware(params);
    const auto switching = method == "firmware.switch";
    const DeviceLock lock;
    if (params.contains("connectionId")) {
      const auto connectionId = text(params, "connectionId");
      if (switching) {
        verifyConnection(connectionId, ConnectionState::ready);
      } else {
        verifyLoader();
      }
    }
    if (switching) {
      return Json{{"changed", switchProgrammingMode(image, cancelled)}};
    }
    recoverFirmware(image, cancelled);
    return Json::object();
  }
  return std::nullopt;
}

Json dispatch(const std::string_view bytes, const ServiceHost& host) {
  if (bytes.size() > kMaxServiceRequestBytes) {
    throw InvalidRequestError("Request exceeds {} bytes.", kMaxServiceRequestBytes);
  }
  const auto request = Json::parse(bytes, nullptr, false);
  if (!request.is_object()) {
    throw InvalidRequestError("Request must be a JSON object.");
  }
  if (integer<u16>(request, "version", 0, std::numeric_limits<u16>::max()) != kServiceProtocolVersion) {
    return failure("unsupported-version", fmt::format("This service supports protocol version {}.", kServiceProtocolVersion));
  }
  const auto method = text(request, "method");
  const auto params = parameters(request);
  if (host.cancelled && host.cancelled()) {
    return failure("cancelled", "The client disconnected.");
  }
  auto result = read(method, params, host);
  if (!result) {
    result = write(method, params, host.cancelled);
  }
  if (!result) {
    return failure("unknown-method", fmt::format("The method {} is unavailable.", method));
  }
  return {{"version", kServiceProtocolVersion}, {"result", std::move(*result)}};
}

}  // namespace

std::string handleServiceRequest(const std::string_view request, const ServiceHost& host) {
  Json response;
  try {
    response = dispatch(request, host);
  } catch (const InvalidRequestError& error) {
    response = failure("invalid-request", error.message());
  } catch (const Json::exception& error) {
    response = failure("invalid-request", error.what());
  } catch (const DeviceBusyError& error) {
    response = failure("device-busy", error.message());
  } catch (const DeviceError& error) {
    Logger::debug("{}", getExceptionChain(error));
    response = failure("device-error", error.message());
  } catch (const std::exception& error) {
    Logger::error("Service request failed: {}", error.what());
    response = failure("internal-error", "An internal service error occurred.");
  } catch (...) {
    Logger::error("Service request failed with an unknown exception.");
    response = failure("internal-error", "An internal service error occurred.");
  }
  return response.dump(-1, ' ', false, Json::error_handler_t::replace);
}

}  // namespace ob
