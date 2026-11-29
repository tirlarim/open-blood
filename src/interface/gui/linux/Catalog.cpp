#include "Catalog.h"
#include "ButtonCatalog.h"
#include "DeviceSettings.h"
#include <QHash>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

QString categoryIcon(const QString& category) {
  static const QHash<QString, QString> icons{
      {u"keyboard"_s, u"keyboard"_s}, {u"mouse"_s, u"mouse"_s}, {u"sensitivity"_s, u"crosshair"_s},
      {u"shortcuts"_s, u"copy"_s},    {u"media"_s, u"speaker"_s}, {u"sniper"_s, u"target"_s},
      {u"none"_s, u"minusCircle"_s},
  };
  return icons.value(category);
}

QString commandIcon(const ButtonCommand& command) {
  static const QHash<QString, QString> icons{
      {u"cycle-button-presets"_s, u"refresh"_s}, {u"back"_s, u"arrowLeft"_s},        {u"forward"_s, u"arrowRight"_s},
      {u"scroll-up"_s, u"arrowUp"_s},            {u"scroll-down"_s, u"arrowDown"_s}, {u"up"_s, u"plusCircle"_s},
      {u"down"_s, u"minusCircle"_s},             {u"cycle"_s, u"refresh"_s},
  };
  if (const auto found = icons.find(command.id); found != icons.end() && command.category != u"media") {
    return *found;
  }
  return categoryIcon(command.category);
}

}  // namespace

QString Catalog::inputTitle(const QString& input) {
  const auto found = buttonInput(input);
  return found ? found->title : input;
}

QVariantList Catalog::categories(const QString& input) {
  QVariantList result;
  for (const auto& category : inputCategories(input)) {
    result.append(QVariantMap{{u"id"_s, category}, {u"title"_s, categoryTitle(category)}, {u"icon"_s, categoryIcon(category)}});
  }
  return result;
}

QVariantList Catalog::commands(const QString& input, const QString& category, const bool allowsPresetCycle) {
  QVariantList result;
  for (const auto& command : categoryCommands(input, category, allowsPresetCycle)) {
    result.append(QVariantMap{
        {u"assignment"_s, ButtonAssignment::command(command).toVariant()},
        {u"label"_s, command.editorLabel},
        {u"icon"_s, commandIcon(command)},
    });
  }
  return result;
}

QVariantMap Catalog::defaultAssignment(const QString& input) { return ob::gui::defaultAssignment(input).toVariant(); }

QVariantMap Catalog::keyboardAssignment(const int usage, const QStringList& modifiers) {
  return ButtonAssignment::keyboard(usage, keyboardModifiers(modifiers)).toVariant();
}

QVariantMap Catalog::noAction() { return ButtonAssignment::unassigned().toVariant(); }

QString Catalog::label(const QVariantMap& assignment) {
  const auto parsed = ButtonAssignment::fromVariant(assignment);
  return parsed ? parsed->label() : assignment.value(u"label"_s).toString();
}

bool Catalog::same(const QVariantMap& left, const QVariantMap& right) {
  const auto first = ButtonAssignment::fromVariant(left);
  const auto second = ButtonAssignment::fromVariant(right);
  return first && second ? *first == *second : left == right;
}

bool Catalog::writable(const QVariantMap& assignment) {
  const auto parsed = ButtonAssignment::fromVariant(assignment);
  return parsed && (parsed->kind() == ButtonAssignment::Kind::presetCycle || parsed->wireAction());
}

int Catalog::usageForScanCode(const int scanCode) { return usageForEvdevKey(scanCode - 8); }

bool Catalog::isModifier(const int usage) { return isModifierUsage(usage); }

QStringList Catalog::eventModifiers(const int modifiers) {
  return keyboardModifierList(keyboardModifiers(Qt::KeyboardModifiers::fromInt(modifiers)));
}

QVariantList Catalog::modifierChoices() { return keyboardModifierChoices(); }

QVariantList Catalog::specialKeys() { return ob::gui::specialKeys(); }

QVariantList Catalog::clickActionChoices(const QString& current) { return ob::gui::clickActionChoices(current); }

QString Catalog::clickActionTitle(const QString& action) { return ob::gui::clickActionTitle(action); }

}  // namespace ob::gui
