#pragma once

// Draws every screen of a sample file (resources/screens) into PNGs: the sample service
// replies stand in for the service, so no mouse is needed.

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>

namespace ob::gui {

class ScreenRenderer final : public QObject {
public:
  ScreenRenderer(QQuickWindow* window, QJsonObject sample, QString directory);

  // Renders the screens one after another, then quits the app with 0 on success.
  void start();

private:
  void showScreen();
  void refreshWhenIdle(int attempts);
  void waitForScreen(int attempts);
  void save();

  QPointer<QQuickWindow> window_;
  QObject* controller_ = nullptr;
  QJsonObject replies_;
  QJsonArray screens_;
  QString directory_;
  qsizetype index_ = 0;
};

}  // namespace ob::gui
