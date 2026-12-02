#include <fmt/format.h>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

namespace ob {
namespace {

using Json = nlohmann::json;

// These requests are answered or rejected before any device access.
Json request(const std::string_view body, const ServiceHost& host = {}) {
  return Json::parse(handleServiceRequest(body, host));
}

std::string errorCode(const Json& response) {
  return response.at("error").at("code").get<std::string>();
}

std::string errorMessage(const Json& response) {
  return response.at("error").at("message").get<std::string>();
}

TEST(ServiceRequests, ReportsTheProtocolVersionAndLimits) {
  const auto response = request(R"({"version":1,"method":"service.info"})");
  EXPECT_EQ(response.at("version"), 1);
  const auto& result = response.at("result");
  EXPECT_EQ(result.at("protocolVersion"), 1);
  EXPECT_EQ(result.at("limits").at("cpi").at("step"), kCpiStep);
  EXPECT_EQ(result.at("limits").at("reportingRates").size(), kReportingRates.size());
  const auto& limits = result.at("limits");
  EXPECT_EQ(limits.at("lightingWaves").back(), "channels");
  EXPECT_EQ(limits.at("lightingCurves").size(), kLightingCurves.size());
  EXPECT_EQ(limits.at("lightingSpeed").at("max"), kMaxLightingSpeed);
  EXPECT_EQ(limits.at("lightingPresets").at(0).at("id"), "breathing");
  const auto& rainbow = limits.at("lightingPresets").at(2);
  EXPECT_EQ(rainbow.at("id"), "rainbow-channels");
  EXPECT_EQ(rainbow.at("animation").at("wave"), "channels");
  EXPECT_EQ(rainbow.at("animation").at("palette").at(0), "ff0000");
  EXPECT_EQ(
      rainbow.at("animation").at("channels").at(1), (Json{{"speed", 128}, {"curve", "sine"}, {"phase", 85}, {"low", 0}, {"high", 255}}));
}

TEST(ServiceRequests, ListsTheBundledFirmwareImages) {
  const auto images = request(R"({"version":1,"method":"firmware.catalog"})").at("result").at("images");
  ASSERT_FALSE(images.empty());
  EXPECT_EQ(images.front().at("modelId"), "a70");
  for (const auto& image : images) {
    if (image.at("modelId") == "a70" && image.at("version") == 0x13) {
      EXPECT_EQ(image.at("patches"), (Json{"profile-palette", "smooth-palette", "wheel-color"})) << image.at("mode");
    }
  }
  EXPECT_EQ(
      errorMessage(
          request(R"({"version":1,"method":"firmware.switch","params":{"modelId":"a70","mode":"click","version":19,"patch":"rainbow"}})")),
      "patch has no option rainbow.");
}

TEST(ServiceRequests, ListsTheBundledButtonActions) {
  const auto result = request(R"({"version":1,"method":"buttons.catalog"})").at("result");
  const auto& catalog = bundledButtonCatalog();
  ASSERT_EQ(result.at("media").size(), catalog.mediaActions().size());
  ASSERT_EQ(result.at("office").size(), catalog.officeActions().size());
  EXPECT_EQ(result.at("media").front(), (Json{{"name", "play-pause"}, {"label", "Play / pause"}}));
  EXPECT_EQ(result.at("office").front(), (Json{{"name", "cut"}, {"label", "Cut (Ctrl+X)"}, {"menu", "shortcuts"}}));
  EXPECT_EQ(result.at("office").back(), (Json{{"name", "triple-fire"}, {"label", "Triple Fire"}, {"menu", "mouse"}}));
}

TEST(ServiceRequests, RejectsMalformedRequests) {
  EXPECT_EQ(errorCode(request("not json")), "invalid-request");
  EXPECT_EQ(errorCode(request(R"([1,2])")), "invalid-request");
  EXPECT_EQ(errorMessage(request(R"({"method":"service.info"})")), "version is required.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":7})")), "method must be a string.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"service.info","params":[]})")), "params must be a JSON object.");
  EXPECT_EQ(errorCode(request(std::string(kMaxServiceRequestBytes + 1, ' '))), "invalid-request");
}

TEST(ServiceRequests, RejectsOtherVersionsAndMethods) {
  EXPECT_EQ(errorCode(request(R"({"version":2,"method":"service.info"})")), "unsupported-version");
  EXPECT_EQ(errorCode(request(R"({"version":1,"method":"device.format"})")), "unknown-method");
}

TEST(ServiceRequests, ValidatesSettingsBeforeWriting) {
  EXPECT_EQ(
      errorMessage(request(R"({"version":1,"method":"cpi.select","params":{"preset":0}})")),
      fmt::format("preset must be between 1 and {}.", kMaxCpiPresets));
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"cpi.select","params":{"preset":-1}})")), "preset must be a nonnegative integer.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"cpi.set","params":{"preset":1,"x":150,"y":200}})")),
            fmt::format("CPI values must be multiples of {}.", kCpiStep));
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"cpi.setCustomEnabled","params":{"enabled":1}})")), "enabled must be a boolean.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"reportingRate.set","params":{"hertz":300}})")),
            "Unsupported reporting rate of 300 Hz.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"lighting.setEffect","params":{"effect":"disco"}})")), "effect has no option disco.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"buttons.assign","params":{"input":"left","action":{"kind":"laser"}}})")),
            "Unknown button action kind laser.");
  EXPECT_EQ(
      errorMessage(request(
          R"({"version":1,"method":"buttons.assign","params":{"input":"back","action":{"kind":"keyboard","usage":24,"modifiers":["meta"]}}})")),
      "modifiers has no option meta.");
  const auto animation = [](const std::string_view change) {
    auto params = Json::parse(R"({"wave":"fade","speed":0,"palette":["ff0000","00ff00","0000ff","ffff00","00ffff","ff00ff","ffffff"],
        "channels":[{"speed":1,"curve":"sine","phase":0,"low":0,"high":255},{"speed":1,"curve":"sine","phase":0,"low":0,"high":255},
        {"speed":1,"curve":"sine","phase":0,"low":0,"high":255}]})");
    params.merge_patch(Json::parse(change));
    return errorMessage(request(Json{{"version", 1}, {"method", "lighting.setAnimation"}, {"params", params}}.dump()));
  };
  EXPECT_EQ(animation(R"({"wave":"square"})"), "wave has no option square.");
  EXPECT_EQ(animation(R"({"speed":8})"), fmt::format("speed must be between 0 and {}.", kMaxLightingSpeed));
  EXPECT_EQ(animation(R"({"palette":["ff0000"]})"), "palette must hold 7 colors.");
  EXPECT_EQ(
      animation(R"({"palette":["red","00ff00","0000ff","ffff00","00ffff","ff00ff","ffffff"]})"), "palette colors must be RRGGBB strings.");
  EXPECT_EQ(animation(R"({"channels":[]})"), "channels must hold 3 channels.");
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"lighting.setWheelColors","params":{"colors":["ff0000"]}})")),
            "colors must be an array of 3 RRGG00 strings.");
  EXPECT_EQ(
      errorMessage(request(R"({"version":1,"method":"lighting.setWheelColors","params":{"colors":["ff0000","00ff00","ffff01"]}})")),
      "Wheel color 3 must be RRGG00: the wheel has no blue.");
}

TEST(ServiceRequests, ValidatesEveryBatchCommandBeforeWriting) {
  EXPECT_EQ(errorMessage(request(R"({"version":1,"method":"device.apply","params":{"connectionId":"1","commands":[]}})")),
            "commands must be a nonempty JSON array.");
  EXPECT_EQ(
      errorMessage(request(R"({"version":1,"method":"device.apply","params":{"connectionId":"1","commands":[{"method":"cpi.get"}]}})")),
      "cpi.get is not a settings write.");
  EXPECT_EQ(
      errorMessage(request(
          R"({"version":1,"method":"device.apply","params":{"connectionId":"1","commands":[{"method":"lighting.setBrightness","params":{"level":1}},{"method":"lighting.setBrightness","params":{"level":9}}]}})")),
      fmt::format("level must be between 0 and {}.", kMaxBrightness));
}

TEST(ServiceRequests, AcceptsDefaultCalibrationInABatch) {
  // The default calibration passes validation, so the invalid second command is reported.
  EXPECT_EQ(
      errorMessage(request(
          R"({"version":1,"method":"device.apply","params":{"connectionId":"1","commands":[{"method":"calibration.setDefault"},{"method":"lighting.setBrightness","params":{"level":9}}]}})")),
      fmt::format("level must be between 0 and {}.", kMaxBrightness));
}

TEST(ServiceRequests, StopsWhenTheClientHasDisconnected) {
  const ServiceHost host{.cancelled = [] { return true; }};
  EXPECT_EQ(errorCode(request(R"({"version":1,"method":"service.info"})", host)), "cancelled");
}

}  // namespace
}  // namespace ob
