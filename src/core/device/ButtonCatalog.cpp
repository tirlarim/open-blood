module;

#include <nlohmann/json.hpp>

module ob;

namespace ob {
namespace {

using Json = nlohmann::json;

std::string stringField(const Json& object, const char* field) {
  const auto& value = object.at(field);
  if (!value.is_string() || value.get_ref<const std::string&>().empty()) {
    throw DeviceError("Button catalog field {} must be a nonempty string.", field);
  }
  return value.get<std::string>();
}

template <typename T>
T hexField(const Json& object, const char* field, const usize digits) {
  const auto text = stringField(object, field);
  T value{};
  const auto end = text.data() + text.size();
  const auto [last, error] = std::from_chars(text.data(), end, value, 16);
  if (text.size() != digits || error != std::errc{} || last != end) {
    throw DeviceError("Button catalog field {} must have {} hexadecimal digits, found {}.", field, digits, text);
  }
  return value;
}

std::string label(const Json& entry, const std::string_view platform) {
  if (const auto labels = entry.find("platformLabels"); labels != entry.end()) {
    if (!labels->is_object()) {
      throw DeviceError("Button catalog platformLabels must be an object.");
    }
    if (const auto match = labels->find(platform); match != labels->end()) {
      if (!match->is_string() || match->get_ref<const std::string&>().empty()) {
        throw DeviceError("Button catalog platform labels must be nonempty strings.");
      }
      return match->get<std::string>();
    }
  }
  return stringField(entry, "label");
}

const Json::array_t& section(const Json& document, const char* name) {
  const auto& value = document.at(name);
  if (!value.is_array()) {
    throw DeviceError("Button catalog section {} must be an array.", name);
  }
  return value.get_ref<const Json::array_t&>();
}

template <typename Entry>
void requireUnique(const std::vector<Entry>& entries, std::string Entry::* key, const std::string_view what) {
  for (auto entry = entries.begin(); entry != entries.end(); ++entry) {
    if (std::ranges::find(entries.begin(), entry, (*entry).*key, key) != entry) {
      throw DeviceError("The button catalog lists the {} {} twice.", what, (*entry).*key);
    }
  }
}

}  // namespace

ButtonCatalog ButtonCatalog::parse(const std::string_view text, const std::string_view platform) {
  try {
    const auto document = Json::parse(text);
    if (document.at("schemaVersion") != 1 || !document.at("schemaVersion").is_number_integer()) {
      throw DeviceError("Unsupported button catalog schema version.");
    }
    ButtonCatalog catalog;
    for (const auto& entry : section(document, "keyboard")) {
      catalog.keyboardKeys_.push_back({.name = stringField(entry, "name"), .usage = hexField<u8>(entry, "usage", 2)});
    }
    for (const auto& entry : section(document, "media")) {
      const auto system = entry.value("systemControl", false);
      catalog.mediaActions_.push_back({
          .name = stringField(entry, "name"),
          .label = label(entry, platform),
          .usage = hexField<u16>(entry, "usage", 3),
          .systemControl = system,
      });
    }
    for (const auto& entry : section(document, "office")) {
      auto name = stringField(entry, "name");
      const auto action = std::ranges::find(kOfficeActionNames, name);
      if (action == kOfficeActionNames.end()) {
        throw DeviceError("The button catalog names an unknown Office Hot Keys action {}.", name);
      }
      catalog.officeActions_.push_back({
          .action = static_cast<OfficeAction>(action - kOfficeActionNames.begin()),
          .name = std::move(name),
          .label = label(entry, platform),
          .menu = entry.contains("menu") ? std::optional{stringField(entry, "menu")} : std::nullopt,
      });
    }
    requireUnique(catalog.keyboardKeys_, &KeyboardKey::name, "key");
    for (const auto& key : catalog.keyboardKeys_) {
      if (catalog.keyboardKey(key.usage) != &key) {
        throw DeviceError("The button catalog lists keyboard usage 0x{:02x} twice.", key.usage);
      }
    }
    requireUnique(catalog.mediaActions_, &MediaAction::name, "media action");
    requireUnique(catalog.officeActions_, &OfficeActionEntry::name, "Office Hot Keys action");
    if (catalog.officeActions_.size() != kOfficeActionNames.size()) {
      throw DeviceError("The button catalog must label all {} Office Hot Keys actions.", kOfficeActionNames.size());
    }
    return catalog;
  } catch (const Json::exception& error) {
    throw DeviceError("Could not read the button catalog: {}", error.what());
  }
}

const KeyboardKey* ButtonCatalog::keyboardKey(const u8 usage) const {
  const auto key = std::ranges::find(keyboardKeys_, usage, &KeyboardKey::usage);
  return key == keyboardKeys_.end() ? nullptr : &*key;
}

const KeyboardKey* ButtonCatalog::keyboardKey(const std::string_view name) const {
  const auto key = std::ranges::find(keyboardKeys_, name, &KeyboardKey::name);
  return key == keyboardKeys_.end() ? nullptr : &*key;
}

const MediaAction* ButtonCatalog::mediaAction(const std::string_view name) const {
  const auto action = std::ranges::find(mediaActions_, name, &MediaAction::name);
  return action == mediaActions_.end() ? nullptr : &*action;
}

const OfficeActionEntry* ButtonCatalog::officeAction(const std::string_view name) const {
  const auto action = std::ranges::find(officeActions_, name, &OfficeActionEntry::name);
  return action == officeActions_.end() ? nullptr : &*action;
}

std::string_view buttonCatalogPlatform() {
#if defined(__APPLE__)
  return "macos";
#elif defined(_WIN32)
  return "windows";
#else
  return "linux";
#endif
}

}  // namespace ob
