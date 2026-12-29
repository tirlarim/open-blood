#pragma once

// Drives the window: reads the mouse through the service, keeps one operation running at
// a time, and applies the settings draft.

#include "DeviceSettings.h"
#include "ServiceClient.h"
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
#include <expected>
#include <optional>

namespace ob::gui {

struct FirmwareImage {
  QString modelId;
  QString modelName;
  QString mode;
  QString filename;
  int version = 0;
  // Firmware patches that fit this image.
  QStringList patches;

  // wheel-color contains smooth-palette, so an image that takes it installs both.
  static inline const QString kWheelColorPatch = QStringLiteral("wheel-color");
  static inline const QString kSmoothPalettePatch = QStringLiteral("smooth-palette");
  [[nodiscard]] QString animationPatch() const {
    return patches.contains(kWheelColorPatch) ? kWheelColorPatch : patches.contains(kSmoothPalettePatch) ? kSmoothPalettePatch : QString();
  }
  [[nodiscard]] bool supportsAnimations() const { return !animationPatch().isEmpty(); }
  [[nodiscard]] bool supportsWheelColors() const { return animationPatch() == kWheelColorPatch; }
  [[nodiscard]] QString displayVersion() const;
  [[nodiscard]] QString title() const;
  bool operator==(const FirmwareImage&) const = default;
};

// What the window shows, as read on a worker thread.
struct Screen {
  enum class Kind {
    loading,
    disconnected,
    multipleDevices,
    detected,
    connected,
    recovery,
    unknownBootloader,
    serviceUnavailable,
    error
  };

  Kind kind = Kind::loading;
  QJsonObject device;  // The `devices.scan` entry.
  QString detail;
  std::optional<DeviceReadback> readback;
  QList<FirmwareImage> images;
  // Why the service could not repair the mouse before the reading.
  QString repairError;
};

class DeviceController : public QObject {
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(QString screen READ screen NOTIFY changed)
  Q_PROPERTY(QString detail READ detail NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool writing READ writing NOTIFY changed)
  Q_PROPERTY(bool calibrating READ calibrating NOTIFY changed)
  Q_PROPERTY(bool blocksWindow READ blocksWindow NOTIFY changed)
  Q_PROPERTY(bool canApply READ canApply NOTIFY changed)
  Q_PROPERTY(bool canRefresh READ canRefresh NOTIFY changed)
  Q_PROPERTY(ob::gui::DeviceSettings* settings READ settings NOTIFY changed)
  Q_PROPERTY(QString modelName READ modelName NOTIFY changed)
  Q_PROPERTY(QString mode READ mode NOTIFY changed)
  Q_PROPERTY(QString modeTitle READ modeTitle NOTIFY changed)
  Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY changed)
  Q_PROPERTY(QVariantList firmwareImages READ firmwareImages NOTIFY changed)
  Q_PROPERTY(bool canSwitchFirmware READ canSwitchFirmware NOTIFY changed)

public:
  explicit DeviceController(QObject* parent = nullptr);

  [[nodiscard]] QString screen() const;
  [[nodiscard]] QString detail() const { return screen_.detail; }
  [[nodiscard]] bool busy() const { return operation_ != Operation::none; }
  [[nodiscard]] bool writing() const { return operation_ == Operation::apply || operation_ == Operation::install; }
  [[nodiscard]] bool calibrating() const { return operation_ == Operation::calibrate; }
  [[nodiscard]] bool blocksWindow() const { return busy() && operation_ != Operation::apply; }
  [[nodiscard]] bool canApply() const { return !busy() && settings_ && settings_->hasChanges(); }
  [[nodiscard]] bool canRefresh() const { return !busy() && !(settings_ && settings_->hasChanges()); }
  [[nodiscard]] DeviceSettings* settings() const { return settings_; }
  [[nodiscard]] QString modelName() const;
  [[nodiscard]] QString mode() const;
  [[nodiscard]] QString modeTitle() const;
  [[nodiscard]] QString firmwareVersion() const;
  // Connected: the images for this model. Recovery: the images to restore.
  [[nodiscard]] QVariantList firmwareImages() const;
  [[nodiscard]] bool canSwitchFirmware() const;

  Q_INVOKABLE void refresh();
  Q_INVOKABLE void apply();
  Q_INVOKABLE void revert();
  Q_INVOKABLE void inspectPreset(int preset);
  // Index into firmwareImages. With `animations`, the image gets the lighting animation patch when it fits.
  Q_INVOKABLE void installFirmware(int index, bool animations = false);
  // Returns true when the app can quit now. Otherwise it quits after the current write.
  Q_INVOKABLE bool requestQuit();

  // Automatic sensor calibration: start when the user begins the movement and finish when
  // it ends. The result arrives through calibrationMeasured and is not saved.
  Q_INVOKABLE void startCalibration();
  Q_INVOKABLE void finishCalibration();
  Q_INVOKABLE void cancelCalibration();

  static QString modeTitle(const QString& mode);

signals:
  void changed();
  void errorOccurred(const QString& message);
  void calibrationMeasured(int level);
  void calibrationFailed(const QString& message);

private:
  enum class Operation { none, refresh, inspectPreset, apply, install, calibrate };

  template <typename T>
  using Outcome = std::expected<T, ServiceError>;

  void setOperation(Operation operation);
  void show(Screen screen);
  void showError(const ServiceError& error);
  // Emits the errors of one operation together, because a message box replaces the one before it.
  void report(QStringList messages);
  void finishWrite();
  [[nodiscard]] QString connectionId() const;

  // WorkShop saves click presets and a Triple Fire that stop all key presses. Unless `repairs` is false,
  // the service replaces them first and restarts the mouse, which gives it a new connection. The
  // connection that is already open is not repaired: a restart would drop the edits made meanwhile.
  static Screen readScreen(bool repairs = true, const QString& openConnection = {});
  static Screen readScreenAfterFailedRepair(const ServiceFailure& failure);
  static QList<FirmwareImage> firmwareImages(const QString& modelId);
  static DeviceReadback readSettings(const QString& mode);
  static void verifyConnection(const QJsonObject& device);

  void updatePolling();

  Screen screen_;
  QPointer<DeviceSettings> settings_;
  // Rescans while no usable mouse is connected, so plugging one in shows it.
  QTimer poll_;
  Operation operation_ = Operation::none;
  std::optional<int> presetAfterApply_;
  bool quitAfterWrite_ = false;
};

}  // namespace ob::gui
