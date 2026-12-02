#pragma once

// The settings of the connected mouse as read from the service, the user's unsaved
// draft, and the `device.apply` commands that save the draft.

#include "ButtonCatalog.h"
#include "LightingAnimation.h"
#include <QJsonObject>
#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace ob::gui {

struct ServiceLimits {
  int cpiMin = 0;
  int cpiMax = 0;
  int cpiStep = 1;
  QVariantList reportingRates;
  // Ordered from the longest delay to the shortest, so faster responses are to the right.
  QVariantList buttonDelays;
  QVariantList calibrationLevels;
  QVariantList brightnessLevels;
  QVariantList lightingEffects;  // {id, label}
  // Present from the service version with smooth-palette animations.
  QStringList lightingCurves;
  std::vector<LightingPreset> lightingPresets;

  static ServiceLimits parse(const QJsonObject& limits);
};

// One settings write for `device.apply`.
struct Command {
  QString method;
  QJsonObject params;

  [[nodiscard]] QJsonObject toJson() const;
  bool operator==(const Command&) const = default;
};

// The service replies that DeviceSettings is built from. Left Click Programming reads
// only `info` and `clicks`.
struct DeviceReadback {
  QJsonObject info;
  std::optional<QJsonObject> cpi;
  std::optional<QJsonObject> rate;
  std::optional<QJsonObject> delay;
  std::optional<QJsonObject> calibration;
  std::optional<QJsonObject> lighting;
  std::optional<QJsonObject> buttons;
  std::optional<QJsonObject> presets;
  std::optional<QJsonObject> trigger;
  std::optional<QJsonObject> clicks;
  QJsonObject buttonCatalog;
};

struct CpiAxes {
  int x = 0;
  int y = 0;

  bool operator==(const CpiAxes&) const = default;
};

struct CpiPreset {
  int number = 0;
  std::optional<bool> enabled;
  std::optional<CpiAxes> axes;

  [[nodiscard]] QString display() const;
  bool operator==(const CpiPreset&) const = default;
};

// The CPI table that the mouse uses, with the edited presets and the active and
// startup selections.
class ResolutionSettings {
public:
  static std::optional<ResolutionSettings> parse(const QJsonObject& cpi);

  [[nodiscard]] bool writable() const { return writable_; }
  [[nodiscard]] std::optional<int> savedActive() const { return savedActive_; }
  [[nodiscard]] const CpiPreset* activePreset() const;
  [[nodiscard]] const CpiPreset* selectedPreset() const;
  [[nodiscard]] const std::vector<CpiPreset>& presets() const { return presets_; }
  [[nodiscard]] int selected() const { return selected_; }
  [[nodiscard]] bool linked() const;
  [[nodiscard]] bool canMakeActive() const;

  void select(int preset);
  void updateAxes(CpiAxes axes);
  void setLinked(bool linked);
  void makeActive();
  void revert();

  [[nodiscard]] bool hasNewEdits() const;
  void beginApply();
  void finishApply(const ResolutionSettings* readback);
  [[nodiscard]] QList<Command> edits() const;

private:
  struct Draft {
    std::vector<CpiPreset> presets;
    std::optional<int> active;
    int startup = 1;
    std::set<int> unlinked;
  };

  bool writable_ = false;
  std::optional<int> savedActive_;
  int savedStartup_ = 1;
  std::vector<CpiPreset> savedPresets_;
  std::optional<Draft> submitted_;
  std::vector<CpiPreset> presets_;
  std::optional<int> active_;
  int startup_ = 1;
  int selected_ = 1;
  std::set<int> unlinked_;
};

struct SettingsDraft {
  int buttonPreset = 1;
  QString cycleButton;  // Empty when no input cycles the button presets.
  std::map<int, std::map<QString, ButtonAssignment>> assignments;
  std::optional<int> reportingRate;
  std::optional<int> keyResponse;
  std::optional<int> calibrationLevel;
  // False selects the sensor's default calibration; the level is then unused.
  bool calibrationManual = true;
  std::optional<int> brightness;
  std::optional<QString> lightingEffect;
  // Only with the smooth-palette firmware patch.
  std::optional<LightingAnimation> lightingAnimation;
  // Only with the wheel-color firmware patch: slots 1, 2, and 3 as lowercase RRGG00.
  std::optional<QStringList> wheelColors;
  std::map<QString, QString> clickActions;
  bool swapsButtons = false;

  bool operator==(const SettingsDraft&) const = default;
};

class DeviceSettings : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("DeviceController reads the settings.")

  // Changes with every edit, so QML bindings that call the invokable methods update.
  Q_PROPERTY(int revision READ revision NOTIFY changed)
  Q_PROPERTY(bool hasChanges READ hasChanges NOTIFY changed)
  Q_PROPERTY(int buttonPreset READ buttonPreset NOTIFY changed)
  Q_PROPERTY(int enabledButtonPresets READ enabledButtonPresets NOTIFY changed)
  Q_PROPERTY(bool editableButtons READ editableButtons NOTIFY changed)
  Q_PROPERTY(bool customClicks READ customClicks NOTIFY changed)
  Q_PROPERTY(bool usesButtonPresets READ usesButtonPresets NOTIFY changed)
  Q_PROPERTY(QString cycleButton READ cycleButton NOTIFY changed)
  Q_PROPERTY(QVariant reportingRate READ reportingRate WRITE setReportingRate NOTIFY changed)
  Q_PROPERTY(QVariant keyResponse READ keyResponse WRITE setKeyResponse NOTIFY changed)
  Q_PROPERTY(QVariant calibrationLevel READ calibrationLevel WRITE setCalibrationLevel NOTIFY changed)
  Q_PROPERTY(bool calibrationDefault READ calibrationDefault WRITE setCalibrationDefault NOTIFY changed)
  Q_PROPERTY(QVariant brightness READ brightness WRITE setBrightness NOTIFY changed)
  Q_PROPERTY(QVariant lightingEffect READ lightingEffect WRITE setLightingEffect NOTIFY changed)
  Q_PROPERTY(bool swapsButtons READ swapsButtons WRITE setSwapsButtons NOTIFY changed)
  // The Effect menu: with the smooth-palette patch, the animation presets and Custom
  // Animation take the place of Breathing.
  Q_PROPERTY(QVariantList effectChoices READ effectChoices NOTIFY changed)
  Q_PROPERTY(QString effectTitle READ effectTitle NOTIFY changed)
  Q_PROPERTY(bool hasAnimations READ hasAnimations NOTIFY changed)
  // The curves the Lighting panel shows: the animation, or those of a stock effect.
  Q_PROPERTY(QVariantMap shownAnimation READ shownAnimation NOTIFY changed)
  Q_PROPERTY(bool editableAnimation READ editableAnimation NOTIFY changed)
  Q_PROPERTY(QVariantMap lightingAnimation READ lightingAnimation NOTIFY changed)
  Q_PROPERTY(QStringList lightingCurves READ lightingCurves CONSTANT)
  // The scroll wheel slots, or an empty list without the wheel-color patch.
  Q_PROPERTY(QStringList wheelColors READ wheelColors NOTIFY changed)

  Q_PROPERTY(QVariantList reportingRates READ reportingRates CONSTANT)
  Q_PROPERTY(QVariantList buttonDelays READ buttonDelays CONSTANT)
  Q_PROPERTY(QVariantList calibrationLevels READ calibrationLevels CONSTANT)
  Q_PROPERTY(QVariantList brightnessLevels READ brightnessLevels CONSTANT)
  Q_PROPERTY(QVariantList lightingEffects READ lightingEffects CONSTANT)
  Q_PROPERTY(int cpiMin READ cpiMin CONSTANT)
  Q_PROPERTY(int cpiMax READ cpiMax CONSTANT)
  Q_PROPERTY(int cpiStep READ cpiStep CONSTANT)

  Q_PROPERTY(bool hasResolution READ hasResolution NOTIFY changed)
  Q_PROPERTY(bool resolutionWritable READ resolutionWritable NOTIFY changed)
  Q_PROPERTY(QVariantList cpiPresets READ cpiPresets NOTIFY changed)
  Q_PROPERTY(int selectedCpiPreset READ selectedCpiPreset WRITE setSelectedCpiPreset NOTIFY changed)
  Q_PROPERTY(QString activeCpiDisplay READ activeCpiDisplay NOTIFY changed)
  Q_PROPERTY(QString selectedCpiDisplay READ selectedCpiDisplay NOTIFY changed)
  Q_PROPERTY(bool hasSelectedAxes READ hasSelectedAxes NOTIFY changed)
  Q_PROPERTY(int selectedX READ selectedX NOTIFY changed)
  Q_PROPERTY(int selectedY READ selectedY NOTIFY changed)
  Q_PROPERTY(bool cpiLinked READ cpiLinked WRITE setCpiLinked NOTIFY changed)
  Q_PROPERTY(bool canMakeActive READ canMakeActive NOTIFY changed)

public:
  explicit DeviceSettings(const DeviceReadback& readback, QObject* parent = nullptr);

  [[nodiscard]] int revision() const { return revision_; }
  [[nodiscard]] bool hasChanges() const;
  [[nodiscard]] int buttonPreset() const { return draft_.buttonPreset; }
  [[nodiscard]] int enabledButtonPresets() const { return enabledButtonPresets_; }
  [[nodiscard]] bool editableButtons() const { return editableButtons_; }
  [[nodiscard]] bool usesButtonPresets() const { return usesButtonPresets_; }
  [[nodiscard]] bool customClicks() const { return customClicks_; }
  [[nodiscard]] QString cycleButton() const { return draft_.cycleButton; }
  [[nodiscard]] QVariant reportingRate() const;
  [[nodiscard]] QVariant keyResponse() const;
  [[nodiscard]] QVariant calibrationLevel() const;
  [[nodiscard]] bool calibrationDefault() const { return !draft_.calibrationManual; }
  [[nodiscard]] QVariant brightness() const;
  [[nodiscard]] QVariant lightingEffect() const;
  [[nodiscard]] bool swapsButtons() const { return draft_.swapsButtons; }
  void setReportingRate(const QVariant& value);
  void setKeyResponse(const QVariant& value);
  // Selecting a level also selects manual calibration.
  void setCalibrationLevel(const QVariant& value);
  void setCalibrationDefault(bool enabled);
  void setBrightness(const QVariant& value);
  void setLightingEffect(const QVariant& value);
  void setSwapsButtons(bool enabled);

  [[nodiscard]] QVariantList reportingRates() const { return limits_.reportingRates; }
  [[nodiscard]] QVariantList buttonDelays() const { return limits_.buttonDelays; }
  [[nodiscard]] QVariantList calibrationLevels() const { return limits_.calibrationLevels; }
  [[nodiscard]] QVariantList brightnessLevels() const { return limits_.brightnessLevels; }
  [[nodiscard]] QVariantList lightingEffects() const { return limits_.lightingEffects; }
  [[nodiscard]] QStringList lightingCurves() const { return limits_.lightingCurves; }
  [[nodiscard]] QVariantList effectChoices() const;
  [[nodiscard]] QString effectChoice() const;
  [[nodiscard]] QString effectTitle() const;
  [[nodiscard]] bool hasAnimations() const { return draft_.lightingAnimation.has_value(); }
  [[nodiscard]] QVariantMap shownAnimation() const;
  [[nodiscard]] bool editableAnimation() const;
  [[nodiscard]] QVariantMap lightingAnimation() const;
  // Selects a stock effect, a preset, or Custom Animation. Returns true when the editor
  // should open.
  Q_INVOKABLE bool chooseEffect(const QString& choice);
  // Takes the edited animation and selects it.
  Q_INVOKABLE void setLightingAnimation(const QVariantMap& animation);
  [[nodiscard]] QStringList wheelColors() const { return draft_.wheelColors.value_or(QStringList{}); }
  // Takes RRGG00 for slot 0, 1, or 2.
  Q_INVOKABLE void setWheelColor(int slot, const QString& color);
  // The draft animation with a preset applied, for the sample screens.
  Q_INVOKABLE QVariantMap presetAnimation(const QString& id) const;
  [[nodiscard]] int cpiMin() const { return limits_.cpiMin; }
  [[nodiscard]] int cpiMax() const { return limits_.cpiMax; }
  [[nodiscard]] int cpiStep() const { return limits_.cpiStep; }

  [[nodiscard]] bool hasResolution() const { return resolution_.has_value(); }
  [[nodiscard]] bool resolutionWritable() const { return resolution_ && resolution_->writable(); }
  [[nodiscard]] QVariantList cpiPresets() const;
  [[nodiscard]] int selectedCpiPreset() const { return resolution_ ? resolution_->selected() : 0; }
  void setSelectedCpiPreset(int preset);
  [[nodiscard]] QString activeCpiDisplay() const;
  [[nodiscard]] QString selectedCpiDisplay() const;
  [[nodiscard]] bool hasSelectedAxes() const;
  [[nodiscard]] int selectedX() const;
  [[nodiscard]] int selectedY() const;
  [[nodiscard]] bool cpiLinked() const { return resolution_ && resolution_->linked(); }
  void setCpiLinked(bool linked);
  [[nodiscard]] bool canMakeActive() const { return resolution_ && resolution_->canMakeActive(); }

  Q_INVOKABLE void setSelectedAxes(int x, int y);
  Q_INVOKABLE void makeActive();

  // Button assignments of the selected button preset.
  Q_INVOKABLE QString assignmentLabel(const QString& input) const;
  Q_INVOKABLE QVariantMap assignment(const QString& input) const;
  // Whether Full Key Programming lets the user edit this input in the selected preset.
  Q_INVOKABLE bool canEdit(const QString& input) const;
  Q_INVOKABLE bool assign(const QString& input, const QVariantMap& assignment);

  // Left Click Programming actions for N and 3.
  Q_INVOKABLE QString clickAction(const QString& input) const;
  Q_INVOKABLE void setClickAction(const QString& input, const QString& action);

  [[nodiscard]] ButtonAssignment action(const QString& input, int preset) const;
  void assign(const ButtonAssignment& action, const QString& input, int preset);
  [[nodiscard]] bool hasButtonTable(int preset) const { return buttonTables_.contains(preset); }
  void addButtonTable(const QJsonObject& table);
  void setButtonPreset(int preset);

  [[nodiscard]] QList<Command> edits() const;
  void revert();
  void beginApply();
  // Takes the device readback, keeping the edits made while the write ran.
  void finishApply(const DeviceSettings* readback);
  // A button preset the user switched to while the write ran.
  [[nodiscard]] std::optional<int> presetSelectedDuringApply() const;

signals:
  void changed();

private:
  void update(auto&& change);

  int revision_ = 0;
  ServiceLimits limits_;
  std::optional<ResolutionSettings> resolution_;
  int enabledButtonPresets_ = 0;
  // Only Full Key Programming has button profiles to select.
  bool usesButtonPresets_ = false;
  bool editableButtons_ = false;
  bool customClicks_ = false;
  // The colors Neon Glare cycles through: the firmware's palette, or the profile colors with a palette patch.
  QStringList neonPalette_;
  SettingsDraft saved_;
  std::optional<SettingsDraft> submitted_;
  SettingsDraft draft_;
  std::map<int, QJsonObject> buttonTables_;
};

// The Left Click Programming actions that can be assigned to N and 3.
QVariantList clickActionChoices(const QString& current);
QString clickActionTitle(const QString& action);

}  // namespace ob::gui
