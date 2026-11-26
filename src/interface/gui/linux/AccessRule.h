#pragma once

// Installs the udev rule that lets the session user open supported mice, through
// pkexec so that the desktop asks for an administrator password.

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace ob::gui {

class AccessRule : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

  Q_PROPERTY(bool installing READ installing NOTIFY installingChanged)

public:
  using QObject::QObject;

  [[nodiscard]] bool installing() const { return installing_; }
  Q_INVOKABLE void install();

signals:
  void installingChanged();
  // `message` is empty on success.
  void finished(const QString& message);

private:
  bool installing_ = false;
};

}  // namespace ob::gui
