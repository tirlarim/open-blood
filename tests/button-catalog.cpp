#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

import std;
import foundation;
import ob;

namespace ob {
namespace {

using Json = nlohmann::json;

Json officeEntries() {
  auto office = Json::array();
  for (const auto name : kOfficeActionNames) {
    office.push_back({{"name", name}, {"label", std::string{name}}});
  }
  return office;
}

Json catalogDocument() {
  return {
      {"schemaVersion", 1},
      {"keyboard", Json::array({{{"name", "a"}, {"usage", "04"}}, {{"name", "left-gui"}, {"usage", "e3"}}})},
      {"media",
       Json::array({
           {{"name", "my-computer"}, {"label", "My Computer"}, {"usage", "194"}, {"platformLabels", {{"windows", "This PC"}}}},
           {{"name", "sleep"}, {"label", "System sleep"}, {"usage", "082"}, {"systemControl", true}},
       })},
      {"office", officeEntries()},
  };
}

ButtonCatalog parse(const Json& document, const std::string_view platform = "macos") {
  return ButtonCatalog::parse(document.dump(), platform);
}

TEST(ButtonCatalog, ReadsKeysAndActionsInOrder) {
  const auto catalog = parse(catalogDocument());
  ASSERT_EQ(catalog.keyboardKeys().size(), 2u);
  EXPECT_EQ(catalog.keyboardKey(0xe3)->name, "left-gui");
  EXPECT_EQ(catalog.keyboardKey("a")->usage, 0x04);
  EXPECT_EQ(catalog.keyboardKey(0x05), nullptr);
  const auto* sleep = catalog.mediaAction("sleep");
  ASSERT_NE(sleep, nullptr);
  EXPECT_EQ(sleep->usage, 0x082);
  EXPECT_TRUE(sleep->systemControl);
  EXPECT_FALSE(catalog.mediaAction("my-computer")->systemControl);
  EXPECT_EQ(catalog.officeAction("all-minimum")->action, OfficeAction::allMinimum);
}

TEST(ButtonCatalog, UsesThePlatformLabel) {
  EXPECT_EQ(parse(catalogDocument(), "macos").mediaAction("my-computer")->label, "My Computer");
  EXPECT_EQ(parse(catalogDocument(), "windows").mediaAction("my-computer")->label, "This PC");
}

TEST(ButtonCatalog, RejectsInconsistentEntries) {
  auto duplicateKey = catalogDocument();
  duplicateKey["keyboard"].push_back({{"name", "b"}, {"usage", "04"}});
  EXPECT_THROW(static_cast<void>(parse(duplicateKey)), DeviceError);

  auto shortUsage = catalogDocument();
  shortUsage["media"][0]["usage"] = "94";
  EXPECT_THROW(static_cast<void>(parse(shortUsage)), DeviceError);

  auto unknownOffice = catalogDocument();
  unknownOffice["office"][0]["name"] = "launch";
  EXPECT_THROW(static_cast<void>(parse(unknownOffice)), DeviceError);

  auto missingOffice = catalogDocument();
  missingOffice["office"].erase(missingOffice["office"].size() - 1);
  EXPECT_THROW(static_cast<void>(parse(missingOffice)), DeviceError);

  auto version = catalogDocument();
  version["schemaVersion"] = 2;
  EXPECT_THROW(static_cast<void>(parse(version)), DeviceError);
}

TEST(ButtonCatalog, BundlesEveryAction) {
  const auto& catalog = bundledButtonCatalog();
  EXPECT_EQ(catalog.keyboardKeys().size(), 114u);
  EXPECT_EQ(catalog.mediaActions().size(), 20u);
  EXPECT_EQ(catalog.officeActions().size(), kOfficeActionNames.size());
  EXPECT_EQ(catalog.keyboardKey(0x4c)->name, "delete");
}

}  // namespace
}  // namespace ob
