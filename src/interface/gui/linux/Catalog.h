#pragma once

// The button and key catalog for QML. Assignments travel as maps; see ButtonAssignment.

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

namespace ob::gui {

class Catalog : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

public:
  using QObject::QObject;

  Q_INVOKABLE static QString inputTitle(const QString& input);
  // {id, title, icon} for each category the input accepts.
  Q_INVOKABLE static QVariantList categories(const QString& input);
  // {assignment, label, icon} for each command of a category.
  Q_INVOKABLE static QVariantList commands(const QString& input, const QString& category, bool allowsPresetCycle);
  Q_INVOKABLE static QVariantMap defaultAssignment(const QString& input);
  // `modifiers` lists the service's modifier names: ctrl, shift, alt, gui.
  Q_INVOKABLE static QVariantMap keyboardAssignment(int usage, const QStringList& modifiers = {});
  Q_INVOKABLE static QVariantMap noAction();
  Q_INVOKABLE static QString label(const QVariantMap& assignment);
  Q_INVOKABLE static bool same(const QVariantMap& left, const QVariantMap& right);
  // Whether the assignment can be saved, either as a button action or as the preset cycle.
  Q_INVOKABLE static bool writable(const QVariantMap& assignment);

  // The key for an X11 or Wayland key code (the Linux evdev code plus 8), or 0.
  Q_INVOKABLE static int usageForScanCode(int scanCode);
  Q_INVOKABLE static bool isModifier(int usage);
  // The modifier names held in a QML KeyEvent's modifiers.
  Q_INVOKABLE static QStringList eventModifiers(int modifiers);
  // {name, title} for the modifier toggles.
  Q_INVOKABLE static QVariantList modifierChoices();
  Q_INVOKABLE static QVariantList specialKeys();

  Q_INVOKABLE static QVariantList clickActionChoices(const QString& current);
  Q_INVOKABLE static QString clickActionTitle(const QString& action);
};

}  // namespace ob::gui
