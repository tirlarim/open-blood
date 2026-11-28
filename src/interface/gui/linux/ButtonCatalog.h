#pragma once

// The button actions the GUI offers, mirrored from the Full Key Programming encoder or
// read from the service,
// and the keyboard keys a button can send.

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>
#include <optional>

namespace ob::gui {

struct ButtonCommand {
  QString id;
  QString label;
  QString category;
  QString editorLabel;

  bool operator==(const ButtonCommand&) const = default;
};

struct ButtonInput {
  QString id;  // The protocol's input name.
  QString title;
};

class ButtonAssignment {
public:
  enum class Kind { keyboard, command, presetCycle, unassigned, stored };

  static ButtonAssignment keyboard(int usage);
  static ButtonAssignment command(const ButtonCommand& command);
  static ButtonAssignment presetCycle();
  static ButtonAssignment unassigned();
  static ButtonAssignment stored(const QString& label);

  // QML passes assignments as maps: {kind, usage} or {kind, category, id}.
  static std::optional<ButtonAssignment> fromVariant(const QVariantMap& value);
  [[nodiscard]] QVariantMap toVariant() const;

  [[nodiscard]] Kind kind() const { return kind_; }
  [[nodiscard]] QString category() const;
  [[nodiscard]] QString label() const;
  // The `buttons.assign` action, or nothing for assignments the protocol cannot write.
  [[nodiscard]] std::optional<QJsonObject> wireAction() const;

  bool operator==(const ButtonAssignment&) const = default;

private:
  Kind kind_ = Kind::unassigned;
  int usage_ = 0;
  ButtonCommand command_;
  QString stored_;
};

// Inputs in the order the device writes them.
const QList<ButtonInput>& buttonInputs();
std::optional<ButtonInput> buttonInput(const QString& id);
// The inputs that can cycle the button presets.
bool canCyclePresets(const QString& input);
bool canEditInput(const QString& input, int preset);
ButtonAssignment defaultAssignment(const QString& input);

// Replaces the Office Hot Keys and media actions with the service's buttons.catalog reply.
void setButtonCatalog(const QJsonObject& catalog);

QString categoryTitle(const QString& category);
QStringList inputCategories(const QString& input);
QList<ButtonCommand> categoryCommands(const QString& input, const QString& category, bool allowsPresetCycle);
std::optional<ButtonCommand> sensitivityCommand(const QString& id);

// HID keyboard usages (page 0x07).
QString keyLabel(int usage);
// The usage for a Linux evdev key code, or 0 for keys the mouse cannot send.
int usageForEvdevKey(int code);
bool isModifierUsage(int usage);
// Keys that the desktop usually intercepts before the app sees them.
QVariantList specialKeys();

}  // namespace ob::gui
