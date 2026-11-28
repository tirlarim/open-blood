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
}

TEST(ServiceRequests, ListsTheBundledFirmwareImages) {
  const auto images = request(R"({"version":1,"method":"firmware.catalog"})").at("result").at("images");
  ASSERT_FALSE(images.empty());
  EXPECT_EQ(images.front().at("modelId"), "a70");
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
