export module ob:core.device.ButtonCatalog;

import std;
import foundation;
import :core.device.ButtonAssignments;

export namespace ob {

struct KeyboardKey {
  std::string name;
  u8 usage;
};

struct MediaAction {
  std::string name;
  std::string label;
  u16 usage;
  bool systemControl{};
};

// The code encodes each Office Hot Keys action. The catalog names and labels them.
struct OfficeActionEntry {
  OfficeAction action;
  std::string name;
  std::string label;
  // The app menu that lists the action, when it is not the shortcuts menu.
  std::optional<std::string> menu;
};

// The button actions read from resources/buttons.json, in the order that the apps list them.
class ButtonCatalog {
public:
  // Labels use the platformLabels entry for platform, when there is one.
  [[nodiscard]] static ButtonCatalog parse(std::string_view text, std::string_view platform);

  [[nodiscard]] const std::vector<KeyboardKey>& keyboardKeys() const { return keyboardKeys_; }
  [[nodiscard]] const std::vector<MediaAction>& mediaActions() const { return mediaActions_; }
  [[nodiscard]] const std::vector<OfficeActionEntry>& officeActions() const { return officeActions_; }

  [[nodiscard]] const KeyboardKey* keyboardKey(u8 usage) const;
  [[nodiscard]] const KeyboardKey* keyboardKey(std::string_view name) const;
  [[nodiscard]] const MediaAction* mediaAction(std::string_view name) const;
  [[nodiscard]] const OfficeActionEntry* officeAction(std::string_view name) const;

private:
  std::vector<KeyboardKey> keyboardKeys_;
  std::vector<MediaAction> mediaActions_;
  std::vector<OfficeActionEntry> officeActions_;
};

// The platform whose labels the bundled catalog uses: macos, linux, or windows.
[[nodiscard]] std::string_view buttonCatalogPlatform();

// The catalog compiled into the engine from resources/buttons.json.
[[nodiscard]] const ButtonCatalog& bundledButtonCatalog();

}  // namespace ob
