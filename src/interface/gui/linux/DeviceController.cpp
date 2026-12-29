#include "DeviceController.h"
#include <QCoreApplication>
#include <QFuture>
#include <QJsonArray>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

ServiceFailure disconnected() {
  return ServiceFailure({u"disconnected"_s, u"The mouse connection changed. Refresh its settings and try again."_s});
}

QString hex(const int value, const int width) { return QString::number(value, 16).toUpper().rightJustified(width, u'0'); }

// The service runs requests one at a time, and calibration steps must arrive in order, so
// the calls share one worker thread.
QThreadPool& serviceThread() {
  static QThreadPool* pool = [] {
    auto* threads = new QThreadPool;
    threads->setMaxThreadCount(1);
    threads->setExpiryTimeout(-1);
    return threads;
  }();
  return *pool;
}

// Runs blocking service calls in order on the service thread. Service failures become the
// error.
template <typename Work>
auto inBackground(Work work) {
  using Result = std::invoke_result_t<Work>;
  return QtConcurrent::run(&serviceThread(), [work = std::move(work)]() -> std::expected<Result, ServiceError> {
    try {
      return work();
    } catch (const ServiceFailure& failure) {
      return std::unexpected(failure.error());
    }
  });
}

QString identityMode(const QJsonObject& device) { return device[u"identity"][u"mode"].toString(); }

}  // namespace

QString FirmwareImage::displayVersion() const { return u"V"_s + hex(version, 3); }

QString FirmwareImage::title() const { return u"%1 · %2"_s.arg(displayVersion(), DeviceController::modeTitle(mode)); }

DeviceController::DeviceController(QObject* parent) : QObject(parent) {
  poll_.setInterval(2000);
  connect(&poll_, &QTimer::timeout, this, &DeviceController::refresh);
}

void DeviceController::updatePolling() {
  // A loader that has just appeared is not identified until its HID interface is ready.
  const bool waiting = screen_.kind == Screen::Kind::disconnected || screen_.kind == Screen::Kind::multipleDevices ||
                       screen_.kind == Screen::Kind::detected || screen_.kind == Screen::Kind::unknownBootloader;
  waiting ? poll_.start() : poll_.stop();
}

QString DeviceController::screen() const {
  switch (screen_.kind) {
    case Screen::Kind::loading:
      return u"loading"_s;
    case Screen::Kind::disconnected:
      return u"disconnected"_s;
    case Screen::Kind::multipleDevices:
      return u"multipleDevices"_s;
    case Screen::Kind::detected:
      return u"detected"_s;
    case Screen::Kind::connected:
      return u"connected"_s;
    case Screen::Kind::recovery:
      return u"recovery"_s;
    case Screen::Kind::unknownBootloader:
      return u"unknownBootloader"_s;
    case Screen::Kind::serviceUnavailable:
      return u"serviceUnavailable"_s;
    case Screen::Kind::error:
      return u"error"_s;
  }
  return {};
}

QString DeviceController::modelName() const {
  if (screen_.kind == Screen::Kind::recovery && !screen_.images.isEmpty()) {
    return screen_.images.front().modelName;
  }
  return screen_.device[u"identity"][u"modelName"].toString();
}

QString DeviceController::mode() const { return identityMode(screen_.device); }

QString DeviceController::modeTitle() const { return modeTitle(mode()); }

QString DeviceController::modeTitle(const QString& mode) {
  if (mode == u"key") {
    return u"Full Key Programming"_s;
  }
  if (mode == u"click") {
    return u"Left Click Programming"_s;
  }
  return mode;
}

QString DeviceController::firmwareVersion() const {
  const auto version = screen_.device[u"identity"][u"firmwareVersion"];
  return version.isDouble() ? u"V"_s + hex(version.toInt(), 3) : QString();
}

QVariantList DeviceController::firmwareImages() const {
  QVariantList images;
  const auto version = screen_.device[u"identity"][u"firmwareVersion"].toInt(-1);
  for (qsizetype index = 0; index < screen_.images.size(); ++index) {
    const auto& image = screen_.images[index];
    images.append(QVariantMap{
        {u"index"_s, index},
        {u"title"_s, image.title()},
        {u"modeTitle"_s, modeTitle(image.mode)},
        {u"filename"_s, image.filename},
        {u"current"_s, image.mode == mode() && image.version == version},
        {u"supportsAnimations"_s, image.supportsAnimations()},
        {u"supportsWheelColors"_s, image.supportsWheelColors()},
    });
  }
  return images;
}

bool DeviceController::canSwitchFirmware() const {
  const auto version = screen_.device[u"identity"][u"firmwareVersion"].toInt(-1);
  return screen_.kind == Screen::Kind::connected && std::ranges::any_of(screen_.images, [&](const FirmwareImage& image) {
           return image.mode != mode() || image.version != version;
         });
}

QString DeviceController::connectionId() const { return screen_.device[u"connectionId"].toString(); }

void DeviceController::setOperation(const Operation operation) {
  operation_ = operation;
  emit changed();
}

void DeviceController::show(Screen screen) {
  if (settings_) {
    settings_->deleteLater();
  }
  settings_ = nullptr;
  if (screen.kind == Screen::Kind::connected && screen.readback) {
    settings_ = new DeviceSettings(*screen.readback, this);
    connect(settings_, &DeviceSettings::changed, this, &DeviceController::changed);
  }
  screen_ = std::move(screen);
  updatePolling();
  emit changed();
}

void DeviceController::report(QStringList messages) {
  messages.removeAll(QString());
  messages.removeDuplicates();
  if (!messages.isEmpty()) {
    emit errorOccurred(messages.join(u"\n\n"_s));
  }
}

void DeviceController::showError(const ServiceError& error) {
  const auto kind = error.code == u"service-unavailable" ? Screen::Kind::serviceUnavailable : Screen::Kind::error;
  show(Screen{.kind = kind, .detail = error.message});
}

void DeviceController::refresh() {
  if (!canRefresh()) {
    return;
  }
  setOperation(Operation::refresh);
  inBackground([] { return readScreen(); }).then(this, [this](const Outcome<Screen>& screen) {
    operation_ = Operation::none;
    if (!screen && screen.error().code == u"device-busy") {
      // Another OpenBlood program holds the mouse; read again once it is done.
      emit changed();
      QTimer::singleShot(1000, this, &DeviceController::refresh);
      return;
    }
    if (!screen) {
      showError(screen.error());
      return;
    }
    // Polling can find the same failure every two seconds.
    const bool repeated = screen_.kind != Screen::Kind::connected && screen_.repairError == screen->repairError;
    show(*screen);
    if (!repeated) {
      report({screen->repairError});
    }
  });
}

void DeviceController::inspectPreset(const int preset) {
  if (blocksWindow() || !settings_) {
    return;
  }
  if (operation_ == Operation::apply) {
    presetAfterApply_ = settings_->hasButtonTable(preset) ? std::nullopt : std::optional(preset);
  }
  if (preset == settings_->buttonPreset()) {
    return;
  }
  if (settings_->hasButtonTable(preset)) {
    settings_->setButtonPreset(preset);
    return;
  }
  if (busy()) {
    return;
  }
  setOperation(Operation::inspectPreset);
  inBackground([device = screen_.device, preset] {
    verifyConnection(device);
    return ServiceClient::request(u"buttons.get"_s, {{u"preset"_s, preset}});
  }).then(this, [this, settings = settings_, preset](const Outcome<QJsonObject>& table) {
    setOperation(Operation::none);
    if (!table) {
      emit errorOccurred(table.error().message);
    } else if (settings) {
      settings->addButtonTable(*table);
      settings->setButtonPreset(preset);
    }
  });
}

void DeviceController::apply() {
  if (busy() || screen_.kind != Screen::Kind::connected || !settings_) {
    return;
  }
  const auto commands = settings_->edits();
  if (commands.isEmpty()) {
    return;
  }
  setOperation(Operation::apply);
  settings_->beginApply();
  QJsonArray writes;
  for (const auto& command : commands) {
    writes.append(command.toJson());
  }

  struct Result {
    std::optional<ServiceError> writeError;
    bool deviceBusy = false;
    Outcome<Screen> readback;
  };
  const auto id = connectionId();
  inBackground([id, writes] {
    Result result;
    try {
      if (id.isEmpty()) {
        throw disconnected();
      }
      ServiceClient::request(u"device.apply"_s, {{u"connectionId"_s, id}, {u"commands"_s, writes}});
    } catch (const ServiceFailure& failure) {
      if (failure.error().code == u"device-busy") {
        result.deviceBusy = true;
        result.writeError = failure.error();
        return result;
      }
      result.writeError = failure.error();
    }
    try {
      result.readback = readScreen(true, id);
    } catch (const ServiceFailure& failure) {
      result.readback = std::unexpected(failure.error());
    }
    return result;
  }).then(this, [this, settings = settings_, id, mode = mode()](const Outcome<Result>& outcome) {
    const auto& result = *outcome;
    if (result.deviceBusy) {
      report({result.writeError->message});
      // Nothing was written, so the edits stay available for another try.
      if (settings) {
        settings->finishApply(nullptr);
      }
      presetAfterApply_.reset();
      finishWrite();
      return;
    }

    report({result.writeError ? result.writeError->message : QString(),
            result.readback ? result.readback->repairError : result.readback.error().message});
    std::optional<int> presetToInspect;
    if (!result.readback) {
      if (settings) {
        settings->finishApply(nullptr);
      }
    } else if (const auto& readback = *result.readback;
               settings && settings == settings_ && readback.kind == Screen::Kind::connected && !id.isEmpty() &&
               readback.device[u"connectionId"].toString() == id && identityMode(readback.device) == mode) {
      presetToInspect = presetAfterApply_ ? presetAfterApply_ : settings->presetSelectedDuringApply();
      const DeviceSettings confirmed(*readback.readback);
      settings->finishApply(&confirmed);
      screen_ = readback;
    } else {
      if (settings) {
        settings->finishApply(nullptr);
      }
      show(readback);
    }
    presetAfterApply_.reset();
    finishWrite();

    if (presetToInspect && screen_.kind == Screen::Kind::connected && settings_ && *presetToInspect >= 1 &&
        *presetToInspect <= std::max(1, settings_->enabledButtonPresets())) {
      inspectPreset(*presetToInspect);
    }
  });
}

void DeviceController::revert() {
  if (settings_) {
    presetAfterApply_.reset();
    settings_->revert();
  }
}

void DeviceController::installFirmware(const int index, const bool animations) {
  if (busy() || index < 0 || index >= screen_.images.size()) {
    return;
  }
  const auto image = screen_.images[index];
  const bool recover = screen_.kind == Screen::Kind::recovery;
  setOperation(Operation::install);
  inBackground([image, recover, animations, id = connectionId()] {
    std::optional<ServiceError> installError;
    try {
      if (id.isEmpty()) {
        throw disconnected();
      }
      QJsonObject params{{u"modelId"_s, image.modelId},
                         {u"mode"_s, image.mode},
                         {u"version"_s, image.version},
                         {u"connectionId"_s, id}};
      if (animations && image.supportsAnimations()) {
        params[u"patch"_s] = image.animationPatch();
      }
      ServiceClient::request(recover ? u"firmware.recover"_s : u"firmware.switch"_s, params);
    } catch (const ServiceFailure& failure) {
      installError = failure.error();
    }
    Outcome<Screen> screen;
    try {
      screen = readScreen();
    } catch (const ServiceFailure& failure) {
      screen = std::unexpected(failure.error());
    }
    return std::pair{installError, screen};
  }).then(this, [this](const Outcome<std::pair<std::optional<ServiceError>, Outcome<Screen>>>& outcome) {
    const auto& [installError, screen] = *outcome;
    report({installError ? installError->message : QString(), screen ? screen->repairError : QString()});
    screen ? show(*screen) : showError(screen.error());
    finishWrite();
  });
}

void DeviceController::startCalibration() {
  if (busy() || screen_.kind != Screen::Kind::connected) {
    emit calibrationFailed(u"Wait for the current mouse operation to finish, then try again."_s);
    return;
  }
  setOperation(Operation::calibrate);
  inBackground([] { return ServiceClient::request(u"calibration.measureStart"_s); })
      .then(this, [this](const Outcome<QJsonObject>& started) {
        if (!started && operation_ == Operation::calibrate) {
          setOperation(Operation::none);
          emit calibrationFailed(started.error().message);
        }
      });
}

void DeviceController::finishCalibration() {
  if (operation_ != Operation::calibrate) {
    return;
  }
  inBackground([] { return ServiceClient::request(u"calibration.measureFinish"_s); })
      .then(this, [this](const Outcome<QJsonObject>& result) {
        if (operation_ != Operation::calibrate) {
          return;
        }
        setOperation(Operation::none);
        result ? emit calibrationMeasured((*result)[u"level"].toInt()) : emit calibrationFailed(result.error().message);
      });
}

void DeviceController::cancelCalibration() {
  if (operation_ != Operation::calibrate) {
    return;
  }
  setOperation(Operation::none);
  inBackground([] { return ServiceClient::request(u"calibration.measureCancel"_s); });
}

bool DeviceController::requestQuit() {
  if (!writing()) {
    return true;
  }
  quitAfterWrite_ = true;
  return false;
}

void DeviceController::finishWrite() {
  setOperation(Operation::none);
  if (quitAfterWrite_) {
    QCoreApplication::quit();
  }
}

Screen DeviceController::readScreen(const bool repairs, const QString& openConnection) {
  const auto devices = ServiceClient::request(u"devices.scan"_s)[u"devices"].toArray();
  if (devices.isEmpty()) {
    return {.kind = Screen::Kind::disconnected};
  }
  if (devices.size() != 1) {
    return {.kind = Screen::Kind::multipleDevices};
  }
  Screen screen{.device = devices.first().toObject()};
  const auto state = screen.device[u"state"].toString();
  if (state == u"detected") {
    screen.kind = Screen::Kind::detected;
    screen.detail = screen.device[u"detail"].toString();
    return screen;
  }
  if (state == u"bootloader") {
    // A QJsonValue copy: indexing the temporary reply returns a reference into it.
    const QJsonValue modelId = ServiceClient::request(u"bootloader.identify"_s)[u"modelId"];
    if (modelId.isString()) {
      screen.images = firmwareImages(modelId.toString());
    }
    if (screen.images.isEmpty()) {
      screen.kind = Screen::Kind::unknownBootloader;
      screen.detail = u"Bootloader USB ID %1:%2 · No verified firmware match. Bloody WorkShop can restore the mouse."_s.arg(
          hex(screen.device[u"vendorId"].toInt(), 4), hex(screen.device[u"productId"].toInt(), 4));
    } else {
      screen.kind = Screen::Kind::recovery;
    }
    return screen;
  }
  const auto identity = screen.device[u"identity"];
  if (!identity.isObject() || !identity[u"mode"].isString()) {
    throw ServiceFailure({u"unsupported-firmware"_s, u"This firmware does not have a verified settings layout."_s});
  }
  if (repairs && (openConnection.isEmpty() || screen.device[u"connectionId"].toString() != openConnection)) {
    try {
      if (ServiceClient::request(u"buttons.repair"_s)[u"changed"].toBool()) {
        return readScreen(false);
      }
    } catch (const ServiceFailure& failure) {
      if (failure.error().code == u"device-busy") {
        throw;
      }
      // After an update, the service of the previous version can still run for a minute.
      if (failure.error().code != u"unknown-method") {
        return readScreenAfterFailedRepair(failure);
      }
    }
  }
  screen.kind = Screen::Kind::connected;
  screen.readback = readSettings(identity[u"mode"].toString());
  screen.images = firmwareImages(identity[u"modelId"].toString());
  return screen;
}

Screen DeviceController::readScreenAfterFailedRepair(const ServiceFailure& failure) {
  try {
    auto screen = readScreen(false);
    screen.repairError = failure.error().message;
    return screen;
  } catch (const ServiceFailure&) {
    // Without a screen to show, the first failure is the reason.
    throw failure;
  }
}

QList<FirmwareImage> DeviceController::firmwareImages(const QString& modelId) {
  QList<FirmwareImage> images;
  for (const auto value : ServiceClient::request(u"firmware.catalog"_s)[u"images"].toArray()) {
    const auto image = value.toObject();
    if (image[u"modelId"].toString() == modelId) {
      images.append({modelId, image[u"modelName"].toString(), image[u"mode"].toString(), image[u"filename"].toString(),
                     image[u"version"].toInt(), image[u"patches"].toVariant().toStringList()});
    }
  }
  std::ranges::sort(images, [](const FirmwareImage& left, const FirmwareImage& right) {
    if (left.mode != right.mode) {
      return left.mode == u"key";
    }
    return left.version > right.version;
  });
  return images;
}

DeviceReadback DeviceController::readSettings(const QString& mode) {
  DeviceReadback readback{.info = ServiceClient::request(u"service.info"_s)};
  readback.cpi = ServiceClient::request(u"cpi.get"_s);
  readback.rate = ServiceClient::request(u"reportingRate.get"_s);
  readback.delay = ServiceClient::request(u"buttonDelay.get"_s);
  readback.calibration = ServiceClient::request(u"calibration.get"_s);
  readback.lighting = ServiceClient::request(u"lighting.get"_s);
  readback.buttons = ServiceClient::request(u"buttons.get"_s);
  readback.buttonCatalog = ServiceClient::request(u"buttons.catalog"_s);
  // Left Click Programming has one button table, and 1, N, and 3 select the click mode.
  if (mode == u"click") {
    readback.clicks = ServiceClient::request(u"click.get"_s);
  } else {
    readback.presets = ServiceClient::request(u"buttons.presets"_s);
    readback.trigger = ServiceClient::request(u"buttons.trigger"_s);
  }
  return readback;
}

void DeviceController::verifyConnection(const QJsonObject& device) {
  const auto devices = ServiceClient::request(u"devices.scan"_s)[u"devices"].toArray();
  const auto id = device[u"connectionId"].toString();
  if (id.isEmpty() || devices.size() != 1 || devices.first()[u"connectionId"].toString() != id ||
      devices.first()[u"state"] != device[u"state"]) {
    throw disconnected();
  }
}

}  // namespace ob::gui
