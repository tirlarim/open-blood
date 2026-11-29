#include "ScreenRenderer.h"
#include "DeviceController.h"
#include "ServiceClient.h"
#include <QCoreApplication>
#include <QDir>
#include <QTextStream>
#include <QTimer>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

constexpr QSize kWideSize{1100, 660};
constexpr QSize kNarrowSize{760, 980};
constexpr int kPollMs = 100;
// Popups fade in, so a dialog is drawn after its transition ends.
constexpr int kSettleMs = 600;

void fail(const QString& message) {
  QTextStream(stderr) << "Render failed: " << message << '\n';
  QCoreApplication::exit(1);
}

}  // namespace

ScreenRenderer::ScreenRenderer(QQuickWindow* window, QJsonObject sample, QString directory)
    : QObject(window),
      window_(window),
      controller_(window->findChild<DeviceController*>()),
      replies_(sample[u"replies"].toObject()),
      screens_(sample[u"screens"].toArray()),
      directory_(std::move(directory)) {}

void ScreenRenderer::start() {
  if (!controller_ || screens_.isEmpty() || !QDir().mkpath(directory_)) {
    fail(u"the window, the sample screens, or the output directory is missing."_s);
    return;
  }
  window_->setProperty("rendering", true);
  showScreen();
}

void ScreenRenderer::showScreen() {
  if (index_ == screens_.size()) {
    ServiceClient::setSampleReplies(std::nullopt);
    QCoreApplication::exit(0);
    return;
  }
  const auto screen = screens_[index_].toObject();
  auto replies = replies_;
  for (const auto overrides = screen[u"replies"].toObject(); const auto& method : overrides.keys()) {
    replies[method] = overrides[method];
  }
  ServiceClient::setSampleReplies(replies);
  QMetaObject::invokeMethod(window_, "closeSamples");
  auto size = screen[u"layout"].toString() == u"narrow"_s ? kNarrowSize : kWideSize;
  if (const auto height = screen[u"height"]; height.isDouble()) {
    size.setHeight(height.toInt());
  }
  window_->resize(size);
  refreshWhenIdle(100);
}

// The controller ignores a refresh while an operation, such as the startup read, runs.
void ScreenRenderer::refreshWhenIdle(const int attempts) {
  if (controller_->property("busy").toBool()) {
    if (attempts == 0) {
      fail(u"the controller stayed busy."_s);
      return;
    }
    QTimer::singleShot(kPollMs, this, [this, attempts] { refreshWhenIdle(attempts - 1); });
    return;
  }
  QMetaObject::invokeMethod(controller_, "refresh");
  QTimer::singleShot(kPollMs, this, [this] { waitForScreen(100); });
}

void ScreenRenderer::waitForScreen(const int attempts) {
  const bool ready = !controller_->property("busy").toBool() && controller_->property("screen").toString() != u"loading"_s;
  if (!ready) {
    if (attempts == 0) {
      fail(u"the screen did not load."_s);
      return;
    }
    QTimer::singleShot(kPollMs, this, [this, attempts] { waitForScreen(attempts - 1); });
    return;
  }
  if (const QJsonValue dialog = screens_[index_].toObject()[u"dialog"]; dialog.isObject()) {
    QMetaObject::invokeMethod(window_, "showSample", Q_ARG(QVariant, dialog.toObject().toVariantMap()));
  }
  QTimer::singleShot(kSettleMs, this, &ScreenRenderer::save);
}

void ScreenRenderer::save() {
  const auto id = screens_[index_].toObject()[u"id"].toString();
  if (!window_->grabWindow().save(QDir(directory_).filePath(id + u".png"_s))) {
    fail(u"could not save %1."_s.arg(id));
    return;
  }
  QTextStream(stdout) << "rendered " << id << Qt::endl;
  ++index_;
  showScreen();
}

}  // namespace ob::gui
