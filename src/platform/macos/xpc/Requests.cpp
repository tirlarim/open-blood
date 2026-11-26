#include "Requests.hpp"
#include "core/application/Status.hpp"
#include "core/device/ButtonAssignments.hpp"
#include "core/device/ClickProgramming.hpp"
#include "core/device/CpiProfile.hpp"
#include "core/device/DeviceCatalog.hpp"
#include "core/device/FirmwareRecovery.hpp"
#include "core/device/KeyResponse.hpp"
#include "core/device/Lighting.hpp"
#include "core/device/ReportingRate.hpp"
#include "core/device/SensorCalibration.hpp"
#include "error/DeviceError.hpp"
#include "platform/macos/DeviceCatalogResources.hpp"
#include "platform/macos/DeviceLock.hpp"
#include <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <exception>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace ob::xpc {
namespace {

using Json = nlohmann::json;
constexpr u8 kProtocolVersion = 1;
constexpr usize kMaxRequestBytes = 64 * 1024;

template <typename T>
Json nullable(const std::optional<T>& value) {
  return value ? Json(*value) : Json(nullptr);
}

Json failure(const std::string_view code, const std::string_view message) {
  return {{"version", kProtocolVersion}, {"error", {{"code", code}, {"message", message}}}};
}

u64 integer(const Json& object, const std::string_view key, const u64 minimum, const u64 maximum) {
  const auto& value = object.at(key);
  if (!value.is_number_integer() || (!value.is_number_unsigned() && value.get<i64>() < 0)) {
    throw std::invalid_argument(fmt::format("{} must be a nonnegative integer.", key));
  }
  const auto number = value.get<u64>();
  if (number < minimum || number > maximum) {
    throw std::invalid_argument(fmt::format("{} must be between {} and {}.", key, minimum, maximum));
  }
  return number;
}

std::string_view string(const Json& object, const std::string_view key) {
  return object.at(key).get_ref<const std::string&>();
}

template <std::ranges::input_range Options, typename Projection = std::identity>
u8 option(const std::string_view name, const Options& options, const Projection projection = {}) {
  const auto match = std::ranges::find(options, name, projection);
  if (match == std::ranges::end(options)) {
    throw std::invalid_argument(fmt::format("Unknown option: {}.", name));
  }
  return static_cast<u8>(std::distance(std::ranges::begin(options), match));
}

template <typename T>
Json ordinal(const std::optional<T>& index) {
  return index ? Json(*index + 1) : Json(nullptr);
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
      {"connectionId", device.registryEntryId ? Json(std::to_string(*device.registryEntryId)) : Json(nullptr)},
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
  const auto kind = string(action, "kind");
  if (kind == "none") {
    return {ButtonActionKind::unassigned};
  }
  if (kind == "keyboard") {
    if (action.contains("modifiers")) {
      throw std::invalid_argument("Combined keyboard modifiers are unavailable.");
    }
    return {ButtonActionKind::keyboard, static_cast<u8>(integer(action, "usage", 0, 255))};
  }
  if (kind == "sniper") {
    return {ButtonActionKind::sniper, static_cast<u8>(integer(action, "preset", 1, kSniperPresetCount))};
  }
  const auto name = string(action, "name");
  if (kind == "mouse") {
    return {ButtonActionKind::mouse, option(name, kMouseActionNames)};
  }
  if (kind == "cpi") {
    return {ButtonActionKind::cpi, option(name, kButtonCpiActionNames)};
  }
  if (kind == "scroll") {
    return {ButtonActionKind::scroll, option(name, kButtonDirectionNames)};
  }
  if (kind == "office") {
    return {ButtonActionKind::office, option(name, kOfficeActionNames)};
  }
  if (kind == "media") {
    return {ButtonActionKind::media, option(name, kMediaActions, &MediaAction::argument)};
  }
  throw std::invalid_argument("Unknown button action kind.");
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
            {"filename", std::filesystem::path(layout.recoveryImage->file).filename().string()},
        });
      }
    }
  }
  return images;
}

RecoveryImage catalogFirmware(const Json& params) {
  const auto& catalog = bundledDeviceCatalog();
  const auto model = string(params, "modelId");
  const auto mode = string(params, "mode");
  const auto version = integer(params, "version", 0, 255);
  const auto profiles = catalog.profiles();
  const auto profile = std::ranges::find(profiles, model, &DeviceProfile::id);
  if (profile != profiles.end()) {
    for (const auto& layout : profile->flashLayouts) {
      if (modeName(layout.format) == mode && layout.firmwareVersion == version && layout.recoveryImage) {
        auto image = RecoveryImage::load(catalog, bundledDeviceResourcesDirectory() / layout.recoveryImage->file, layout.format);
        if (image.device().id != model || image.layout().firmwareVersion != version) {
          throw DeviceError("The bundled firmware does not match the requested model and version.");
        }
        return image;
      }
    }
  }
  throw std::invalid_argument("No bundled image matches the requested model, mode, and version.");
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
      {"cpi", {{"min", kCpiStep}, {"max", kMaxCpi}, {"step", kCpiStep}}},
      {"reportingRates", std::move(rates)},
      {"buttonDelayMs", {{"min", 0}, {"max", kMaxKeyResponseMilliseconds}}},
      {"calibrationLevel", {{"min", kMinSensorCalibrationLevel}, {"max", kMaxSensorCalibrationLevel}}},
      {"brightness", {{"min", 0}, {"max", kMaxBrightness}}},
      {"lightingEffects", std::move(effects)},
  };
}

std::optional<Json> read(const std::string_view method, const Json& params, const std::function<bool()>& cancelled) {
  if (method == "service.info") {
    return Json{{"protocolVersion", kProtocolVersion}, {"limits", limits()}};
  }
  if (method == "devices.scan") {
    auto devices = Json::array();
    for (const auto& device : scanDevices()) {
      devices.push_back(deviceJson(device));
    }
    return Json{{"devices", std::move(devices)}, {"inputMonitoringGranted", CGPreflightListenEventAccess()}};
  }
  if (method == "firmware.catalog") {
    return Json{{"images", firmwareCatalog()}};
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
    };
  }
  if (method == "reportingRate.get") {
    const auto status = readReportingRateStatus(cancelled);
    return Json{
        {"savedHz", status.savedCode ? nullable(decodeReportingRate(*status.savedCode)) : Json(nullptr)},
        {"activeHz", status.liveCode ? nullable(decodeReportingRate(*status.liveCode)) : Json(nullptr)},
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
      preset = static_cast<u8>(integer(params, "preset", 1, 7) - 1);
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

using SettingsWrite = std::function<Json(const std::function<bool()>&)>;

template <typename Operation, typename... Arguments>
SettingsWrite setting(Operation operation, Arguments... arguments) {
  return [=](const auto& cancelled) {
    std::invoke(operation, arguments..., cancelled);
    return Json::object();
  };
}

std::optional<SettingsWrite> prepareSettingsWrite(const std::string_view method, const Json& params) {
  if (method == "cpi.select") {
    return setting(selectCpiPreset, integer(params, "preset", 1, kMaxCpiPresets) - 1);
  } else if (method == "cpi.setStartup") {
    return setting(saveStartupCpiPreset, integer(params, "preset", 1, kMaxCpiPresets) - 1);
  } else if (method == "cpi.set") {
    const auto preset = integer(params, "preset", 1, kMaxCpiPresets) - 1;
    const auto x = static_cast<u16>(integer(params, "x", kCpiStep, kMaxCpi));
    const auto y = static_cast<u16>(integer(params, "y", kCpiStep, kMaxCpi));
    if (x % kCpiStep || y % kCpiStep) {
      throw std::invalid_argument("CPI values must be multiples of the CPI step.");
    }
    return setting(saveCpiPreset, preset, CpiAxes{x, y});
  } else if (method == "cpi.setPresetEnabled") {
    return setting(setCpiPresetEnabled, integer(params, "preset", 1, kMaxCpiPresets) - 1, params.at("enabled").get<bool>());
  } else if (method == "cpi.setCustomEnabled") {
    return setting(setCustomCpiEnabled, params.at("enabled").get<bool>());
  } else if (method == "reportingRate.set") {
    const auto hertz = static_cast<u16>(integer(params, "hertz", 0, 65535));
    if (std::ranges::none_of(kReportingRates, [&](const auto& rate) { return rate.first == hertz; })) {
      throw std::invalid_argument("Unsupported reporting rate.");
    }
    return setting(saveReportingRate, hertz);
  } else if (method == "buttonDelay.set") {
    return setting(saveKeyResponse, static_cast<u8>(integer(params, "milliseconds", 0, kMaxKeyResponseMilliseconds)));
  } else if (method == "calibration.set") {
    const auto level = static_cast<u8>(integer(params, "level", kMinSensorCalibrationLevel, kMaxSensorCalibrationLevel));
    return setting(saveSensorCalibration, level);
  } else if (method == "lighting.setBrightness") {
    return setting(saveBrightness, static_cast<u8>(integer(params, "level", 0, kMaxBrightness)));
  } else if (method == "lighting.setEffect") {
    const auto index = option(string(params, "effect"), kLightingEffects, &LightingEffectOption::argument);
    return setting(saveLightingEffect, kLightingEffects[index].effect);
  } else if (method == "buttons.selectPreset") {
    return setting(selectButtonProfile, static_cast<u8>(integer(params, "preset", 1, 7) - 1));
  } else if (method == "buttons.setEnabledCount") {
    const auto count = static_cast<u8>(integer(params, "count", 1, 7));
    return [count](const auto& cancelled) { return Json{{"enabledCount", saveButtonProfileCount(count, cancelled)}}; };
  } else if (method == "buttons.setTrigger") {
    const auto input = static_cast<ButtonInput>(option(string(params, "input"), kButtonInputNames));
    if (std::ranges::find(kButtonProfileTriggerInputs, input) == kButtonProfileTriggerInputs.end()) {
      throw std::invalid_argument("This input cannot cycle button presets.");
    }
    return setting(saveButtonProfileTrigger, input);
  } else if (method == "buttons.assign") {
    const auto input = static_cast<ButtonInput>(option(string(params, "input"), kButtonInputNames));
    return setting(saveButtonAssignment, input, buttonAction(params.at("action")));
  } else if (method == "click.assign") {
    const auto input = option(string(params, "input"), kProgrammableClickModes);
    const auto action = option(string(params, "action"), kClickPresetArguments);
    const ClickProgrammingChange change = ClickPresetChange{.modeIndex = input, .preset = kWritableClickPresets[action]};
    return setting(saveClickProgramming, change);
  } else if (method == "click.swap") {
    return setting(saveClickProgramming, ClickProgrammingChange{ClickSwapChange{.enabled = params.at("enabled").get<bool>()}});
  }
  return std::nullopt;
}

void verifyConnection(const std::string_view connectionId, const ConnectionState expectedState) {
  const auto devices = scanDevices();
  if (devices.size() != 1 || devices.front().state != expectedState || !devices.front().registryEntryId ||
      std::to_string(*devices.front().registryEntryId) != connectionId) {
    throw DeviceError("The mouse connection changed. Refresh its settings and try again.");
  }
}

Json applySettings(const Json& params, const std::function<bool()>& cancelled) {
  const auto connectionId = string(params, "connectionId");
  const auto& commands = params.at("commands");
  if (!commands.is_array() || commands.empty()) {
    throw std::invalid_argument("commands must be a nonempty JSON array.");
  }
  std::vector<SettingsWrite> writes;
  writes.reserve(commands.size());
  for (const auto& command : commands) {
    const auto method = string(command, "method");
    const auto arguments = command.value("params", Json::object());
    if (!arguments.is_object()) {
      throw std::invalid_argument("params must be a JSON object.");
    }
    auto write = prepareSettingsWrite(method, arguments);
    if (!write) {
      throw std::invalid_argument(fmt::format("{} is not a settings write.", method));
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

std::optional<Json> write(const std::string_view method, const Json& params, const std::function<bool()>& cancelled) {
  if (auto setting = prepareSettingsWrite(method, params)) {
    return (*setting)(cancelled);
  } else if (method == "device.apply") {
    return applySettings(params, cancelled);
  } else if (method == "device.restart") {
    return deviceJson(restartDevice(RestartAction::restart, cancelled));
  } else if (method == "device.reset") {
    resetSettings(cancelled);
  } else if (method == "firmware.switch" || method == "firmware.recover") {
    const auto image = catalogFirmware(params);
    const auto switching = method == "firmware.switch";
    const DeviceLock lock;
    if (params.contains("connectionId")) {
      verifyConnection(string(params, "connectionId"), switching ? ConnectionState::ready : ConnectionState::bootloader);
    }
    if (switching) {
      return Json{{"changed", switchProgrammingMode(image, cancelled)}};
    }
    recoverFirmware(image, cancelled);
  } else {
    return std::nullopt;
  }
  return Json::object();
}

}  // namespace

std::string handleRequest(const std::string_view bytes, const std::function<bool()>& cancelled) {
  Json response;
  try {
    if (bytes.size() > kMaxRequestBytes) {
      throw std::invalid_argument(fmt::format("Request exceeds {} bytes.", kMaxRequestBytes));
    }
    const auto request = Json::parse(bytes, nullptr, false);
    if (!request.is_object()) {
      throw std::invalid_argument("Request must be a JSON object.");
    }
    const auto version = integer(request, "version", 0, 65535);
    if (version != kProtocolVersion) {
      return failure("unsupported-version", "This service supports protocol version 1.").dump();
    }
    const auto method = string(request, "method");
    const auto params = request.value("params", Json::object());
    if (!params.is_object()) {
      throw std::invalid_argument("params must be a JSON object.");
    }
    if (cancelled && cancelled()) {
      return failure("cancelled", "The client disconnected.").dump();
    }
    auto result = read(method, params, cancelled);
    if (!result) {
      result = write(method, params, cancelled);
    }
    response = result ? Json{{"version", kProtocolVersion}, {"result", std::move(*result)}}
                      : failure("unknown-method", "The requested method is unavailable.");
  } catch (const Json::exception& error) {
    response = failure("invalid-request", error.what());
  } catch (const std::invalid_argument& error) {
    response = failure("invalid-request", error.what());
  } catch (const DeviceBusyError& error) {
    response = failure("device-busy", error.message());
  } catch (const DeviceError& error) {
    Logger::debug("{}", getExceptionChain(error));
    response = failure("device-error", error.message());
  } catch (const std::exception& error) {
    Logger::error("XPC request failed: {}", error.what());
    response = failure("internal-error", "An internal service error occurred.");
  } catch (...) {
    Logger::error("XPC request failed with an unknown exception.");
    response = failure("internal-error", "An internal service error occurred.");
  }
  return response.dump(-1, ' ', false, Json::error_handler_t::replace);
}

}  // namespace ob::xpc
