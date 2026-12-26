#include "DeviceSettings.h"
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <algorithm>
#include <ranges>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

std::optional<int> optionalInt(const QJsonValue& value) {
  return value.isDouble() ? std::optional(value.toInt()) : std::nullopt;
}

QVariant toVariant(const std::optional<int>& value) { return value ? QVariant(*value) : QVariant(); }

std::optional<int> fromVariant(const QVariant& value) {
  bool ok = false;
  const int number = value.toInt(&ok);
  return value.isValid() && !value.isNull() && ok ? std::optional(number) : std::nullopt;
}

QVariantList range(const QJsonObject& limit) {
  QVariantList values;
  for (int value = limit[u"min"].toInt(); value <= limit[u"max"].toInt(); ++value) {
    values.append(value);
  }
  return values;
}

QString formatted(const int value) { return QLocale().toString(value); }

const QStringList kStockNeonPalette{u"ff0000"_s, u"00ff00"_s, u"ffff00"_s, u"0000ff"_s, u"00ffff"_s, u"ff00ff"_s, u"ffffff"_s};
// With the animation patch, the Breathing effect plays an animation: a preset or the user's own.
const QString kAnimationEffect = u"breathing"_s;
const QString kPresetPrefix = u"preset:"_s;
const QString kCustomAnimation = u"custom-animation"_s;

LightingAnimation stockAnimation(const QString& wave, const QStringList& palette) {
  return {.wave = wave, .speed = 0, .palette = palette, .channels = {}};
}

const QStringList kClickInputs{u"N"_s, u"3"_s};
const QStringList kEditableClickActions{u"double-hit"_s, u"triple-hit"_s, u"four-combos"_s, u"right-click"_s};

}  // namespace

ServiceLimits ServiceLimits::parse(const QJsonObject& limits) {
  ServiceLimits result;
  const auto cpi = limits[u"cpi"].toObject();
  result.cpiMin = cpi[u"min"].toInt();
  result.cpiMax = cpi[u"max"].toInt();
  result.cpiStep = std::max(1, cpi[u"step"].toInt(1));
  for (const auto rate : limits[u"reportingRates"].toArray()) {
    result.reportingRates.append(rate.toInt());
  }
  result.buttonDelays = range(limits[u"buttonDelayMs"].toObject());
  std::ranges::reverse(result.buttonDelays);
  result.calibrationLevels = range(limits[u"calibrationLevel"].toObject());
  result.brightnessLevels = range(limits[u"brightness"].toObject());
  for (const auto effect : limits[u"lightingEffects"].toArray()) {
    const auto object = effect.toObject();
    result.lightingEffects.append(QVariantMap{{u"id"_s, object[u"id"].toString()}, {u"label"_s, object[u"label"].toString()}});
  }
  for (const auto curve : limits[u"lightingCurves"].toArray()) {
    result.lightingCurves.append(curve.toString());
  }
  for (const auto value : limits[u"lightingPresets"].toArray()) {
    const auto preset = value.toObject();
    if (const auto animation = LightingAnimation::fromJson(preset[u"animation"].toObject())) {
      result.lightingPresets.push_back({preset[u"id"].toString(), preset[u"label"].toString(), *animation});
    }
  }
  return result;
}

QJsonObject Command::toJson() const { return {{u"method"_s, method}, {u"params"_s, params}}; }

QString CpiPreset::display() const {
  if (!axes) {
    return u"—"_s;
  }
  return axes->x == axes->y ? formatted(axes->x) : u"%1 × %2"_s.arg(formatted(axes->x), formatted(axes->y));
}

std::optional<ResolutionSettings> ResolutionSettings::parse(const QJsonObject& cpi) {
  const auto source = cpi[u"source"].toString();
  const auto table = cpi[source == u"custom" ? u"custom" : u"factory"].toObject();
  if ((source != u"custom" && source != u"factory") || table[u"presets"].toArray().isEmpty()) {
    return std::nullopt;
  }
  ResolutionSettings settings;
  for (const auto value : table[u"presets"].toArray()) {
    const auto object = value.toObject();
    CpiPreset preset{.number = object[u"number"].toInt()};
    if (object[u"enabled"].isBool()) {
      preset.enabled = object[u"enabled"].toBool();
    }
    if (const auto axes = object[u"axes"]; axes.isObject()) {
      preset.axes = CpiAxes{axes[u"x"].toInt(), axes[u"y"].toInt()};
    }
    settings.savedPresets_.push_back(preset);
  }
  // The engine creates the custom record from the factory one on the first edit.
  settings.writable_ = true;
  settings.savedActive_ = optionalInt(cpi[u"activePreset"]);
  settings.savedStartup_ = table[u"startupPreset"].toInt(1);
  settings.presets_ = settings.savedPresets_;
  settings.active_ = settings.savedActive_;
  settings.startup_ = settings.savedStartup_;
  const auto active = std::ranges::find(settings.presets_, settings.savedActive_.value_or(0), &CpiPreset::number);
  settings.selected_ = active != settings.presets_.end() ? active->number : settings.presets_.front().number;
  return settings;
}

const CpiPreset* ResolutionSettings::activePreset() const {
  const auto found = std::ranges::find(savedPresets_, savedActive_.value_or(0), &CpiPreset::number);
  return found == savedPresets_.end() ? nullptr : &*found;
}

const CpiPreset* ResolutionSettings::selectedPreset() const {
  const auto found = std::ranges::find(presets_, selected_, &CpiPreset::number);
  return found == presets_.end() ? nullptr : &*found;
}

bool ResolutionSettings::linked() const {
  const auto* preset = selectedPreset();
  return preset && preset->axes && !unlinked_.contains(selected_) && preset->axes->x == preset->axes->y;
}

bool ResolutionSettings::canMakeActive() const {
  const auto* preset = selectedPreset();
  if (preset && preset->enabled == false) {
    return false;
  }
  return !(active_ == selected_ && (!writable_ || startup_ == selected_));
}

void ResolutionSettings::select(const int preset) {
  if (std::ranges::contains(presets_, preset, &CpiPreset::number)) {
    selected_ = preset;
  }
}

void ResolutionSettings::updateAxes(const CpiAxes axes) {
  const auto found = std::ranges::find(presets_, selected_, &CpiPreset::number);
  if (found != presets_.end()) {
    found->axes = axes;
  }
}

void ResolutionSettings::setLinked(const bool linked) {
  const auto* preset = selectedPreset();
  if (!preset || !preset->axes) {
    return;
  }
  if (linked) {
    unlinked_.erase(selected_);
    updateAxes({preset->axes->x, preset->axes->x});
  } else {
    unlinked_.insert(selected_);
  }
}

void ResolutionSettings::makeActive() {
  active_ = selected_;
  if (writable_) {
    startup_ = selected_;
  }
}

void ResolutionSettings::revert() {
  if (submitted_) {
    presets_ = submitted_->presets;
    active_ = submitted_->active;
    startup_ = submitted_->startup;
    unlinked_ = submitted_->unlinked;
  } else {
    presets_ = savedPresets_;
    active_ = savedActive_;
    startup_ = savedStartup_;
    unlinked_.clear();
  }
}

bool ResolutionSettings::hasNewEdits() const {
  return submitted_ && (presets_ != submitted_->presets || active_ != submitted_->active || startup_ != submitted_->startup);
}

void ResolutionSettings::beginApply() { submitted_ = Draft{presets_, active_, startup_, unlinked_}; }

void ResolutionSettings::finishApply(const ResolutionSettings* readback) {
  const auto submitted = std::exchange(submitted_, std::nullopt);
  if (!submitted || !readback) {
    return;
  }
  // Keep axes edited after submission over the values read back from the device.
  std::map<int, CpiAxes> edited;
  for (const auto& preset : presets_) {
    const auto previous = std::ranges::find(submitted->presets, preset.number, &CpiPreset::number);
    const auto submittedAxes = previous == submitted->presets.end() ? std::nullopt : previous->axes;
    if (preset.axes != submittedAxes && preset.axes) {
      edited[preset.number] = *preset.axes;
    }
  }
  savedPresets_ = readback->savedPresets_;
  presets_ = savedPresets_;
  for (auto& preset : presets_) {
    if (const auto found = edited.find(preset.number); found != edited.end()) {
      preset.axes = found->second;
    }
  }
  savedActive_ = readback->savedActive_;
  savedStartup_ = readback->savedStartup_;
  if (active_ == submitted->active) {
    active_ = savedActive_;
  }
  if (startup_ == submitted->startup) {
    startup_ = savedStartup_;
  }
  if (!selectedPreset()) {
    selected_ = readback->selected_;
  }
}

QList<Command> ResolutionSettings::edits() const {
  QList<Command> commands;
  for (const auto& [preset, previous] : std::views::zip(presets_, savedPresets_)) {
    if (preset.axes != previous.axes && preset.axes) {
      commands.append({u"cpi.set"_s, {{u"preset"_s, preset.number}, {u"x"_s, preset.axes->x}, {u"y"_s, preset.axes->y}}});
    }
  }
  if (startup_ != savedStartup_) {
    commands.append({u"cpi.setStartup"_s, {{u"preset"_s, startup_}}});
  }
  if (active_ != savedActive_ && active_) {
    commands.append({u"cpi.select"_s, {{u"preset"_s, *active_}}});
  }
  return commands;
}

DeviceSettings::DeviceSettings(const DeviceReadback& readback, QObject* parent)
    : QObject(parent), limits_(ServiceLimits::parse(readback.info[u"limits"].toObject())) {
  setButtonCatalog(readback.buttonCatalog);
  // The service limits cover every sensor. This mouse's sensor and rates can stop lower.
  if (const QJsonValue maxCpi = readback.cpi ? readback.cpi->value(u"maxCpi") : QJsonValue(); maxCpi.isDouble()) {
    limits_.cpiMax = std::min(limits_.cpiMax, maxCpi.toInt());
  }
  if (const QJsonValue maxHz = readback.rate ? readback.rate->value(u"maxHz") : QJsonValue(); maxHz.isDouble()) {
    limits_.reportingRates.removeIf([max = maxHz.toInt()](const QVariant& rate) { return rate.toInt() > max; });
  }
  if (readback.cpi) {
    resolution_ = ResolutionSettings::parse(*readback.cpi);
  }
  const auto buttons = readback.buttons.value_or(QJsonObject{});
  const auto clicks = readback.clicks.value_or(QJsonObject{});
  const auto custom = clicks[u"custom"].toObject();
  enabledButtonPresets_ = readback.presets ? (*readback.presets)[u"enabledCount"].toInt() : 0;
  usesButtonPresets_ = readback.presets.has_value();
  // The engine creates the custom button record on the first edit in either mode, so the buttons,
  // Key Response, lighting, and click assignments are editable with factory settings.
  editableButtons_ = readback.buttons.has_value();
  customClicks_ = custom[u"enabled"].toBool();
  if (readback.buttons) {
    buttonTables_[buttons[u"preset"].toInt(1)] = buttons;
  }

  SettingsDraft draft;
  draft.buttonPreset = buttons[u"preset"].toInt(1);
  if (readback.trigger) {
    const auto input = (*readback.trigger)[u"input"].toString();
    draft.cycleButton = buttonInput(input) ? input : QString();
  }
  if (readback.rate) {
    draft.reportingRate = optionalInt((*readback.rate)[u"savedHz"]);
    if (!draft.reportingRate) {
      draft.reportingRate = optionalInt((*readback.rate)[u"activeHz"]);
    }
  }
  if (readback.delay) {
    draft.keyResponse = optionalInt((*readback.delay)[u"milliseconds"]);
  }
  if (readback.calibration) {
    const auto& calibration = *readback.calibration;
    const auto reading = calibration[u"saved"].isObject() ? calibration[u"saved"] : calibration[u"active"];
    draft.calibrationLevel = optionalInt(reading[u"level"]);
    draft.calibrationManual = reading[u"manual"].toBool(true);
  }
  if (readback.lighting) {
    const auto& lighting = *readback.lighting;
    draft.brightness = optionalInt(lighting[u"savedBrightness"]);
    if (!draft.brightness) {
      draft.brightness = optionalInt(lighting[u"activeBrightness"]);
    }
    if (lighting[u"savedEffect"].isString()) {
      draft.lightingEffect = lighting[u"savedEffect"].toString();
    }
    draft.lightingAnimation = savedLightingAnimation(lighting, limits_.lightingPresets);
    if (const auto colors = lighting[u"wheelColors"].toArray(); lighting[u"wheelColorPatch"].toBool() && colors.size() == 3) {
      draft.wheelColors = QStringList{};
      for (const auto& color : colors) {
        draft.wheelColors->append(color.toString().toLower());
      }
    }
    if (lighting[u"smoothPalettePatch"].toBool() && lighting[u"savedPalette"].toArray().size() == 7) {
      neonPalette_ = lighting[u"savedPalette"].toVariant().toStringList();
    }
  }
  if (neonPalette_.isEmpty()) {
    neonPalette_ = kStockNeonPalette;
  }
  const auto clickAssignments = customClicks_ ? custom[u"assignments"].toObject() : clicks[u"factory"].toObject();
  for (const auto& input : clickAssignments.keys()) {
    draft.clickActions[input] = clickAssignments[input].toString();
  }
  draft.swapsButtons = customClicks_ && custom[u"swapped"].toBool();
  draft_ = draft;
  saved_ = draft;
}

void DeviceSettings::update(auto&& change) {
  change();
  ++revision_;
  emit changed();
}

bool DeviceSettings::hasChanges() const {
  if (!submitted_) {
    return !edits().isEmpty();
  }
  return draft_ != *submitted_ || (resolution_ && resolution_->hasNewEdits());
}

QVariant DeviceSettings::reportingRate() const { return toVariant(draft_.reportingRate); }
QVariant DeviceSettings::keyResponse() const { return toVariant(draft_.keyResponse); }
QVariant DeviceSettings::calibrationLevel() const { return toVariant(draft_.calibrationLevel); }
QVariant DeviceSettings::brightness() const { return toVariant(draft_.brightness); }

QVariant DeviceSettings::lightingEffect() const {
  return draft_.lightingEffect ? QVariant(*draft_.lightingEffect) : QVariant();
}

void DeviceSettings::setReportingRate(const QVariant& value) {
  update([&] { draft_.reportingRate = fromVariant(value); });
}
void DeviceSettings::setKeyResponse(const QVariant& value) {
  update([&] { draft_.keyResponse = fromVariant(value); });
}
void DeviceSettings::setCalibrationLevel(const QVariant& value) {
  update([&] {
    draft_.calibrationLevel = fromVariant(value);
    draft_.calibrationManual = true;
  });
}

void DeviceSettings::setCalibrationDefault(const bool enabled) {
  update([&] { draft_.calibrationManual = !enabled; });
}
void DeviceSettings::setBrightness(const QVariant& value) {
  update([&] { draft_.brightness = fromVariant(value); });
}

void DeviceSettings::setWheelColor(const int slot, const QString& color) {
  static const QRegularExpression wheelColor(u"^[0-9a-f]{4}00$"_s);
  const auto value = color.toLower();
  if (!draft_.wheelColors || slot < 0 || slot >= draft_.wheelColors->size() || !wheelColor.match(value).hasMatch()) {
    return;
  }
  update([&] { (*draft_.wheelColors)[slot] = value; });
}

void DeviceSettings::setLightingEffect(const QVariant& value) {
  update([&] {
    draft_.lightingEffect = value.isValid() && !value.isNull() ? std::optional(value.toString()) : std::nullopt;
  });
}

QVariantList DeviceSettings::effectChoices() const {
  const auto current = effectChoice();
  QVariantList choices;
  const auto add = [&](const QString& title, const QString& value) {
    choices.append(QVariantMap{{u"title"_s, title}, {u"value"_s, value}, {u"current"_s, value == current}});
  };
  const bool known = std::ranges::any_of(limits_.lightingEffects, [&](const QVariant& effect) {
    return effect.toMap()[u"id"_s].toString() == draft_.lightingEffect;
  });
  if (draft_.lightingEffect && !known) {
    add(*draft_.lightingEffect, *draft_.lightingEffect);
  }
  for (const auto& effect : limits_.lightingEffects) {
    const auto map = effect.toMap();
    if (!hasAnimations() || map[u"id"_s].toString() != kAnimationEffect) {
      add(map[u"label"_s].toString(), map[u"id"_s].toString());
    }
  }
  if (hasAnimations()) {
    choices.append(QVariantMap{});
    for (const auto& preset : limits_.lightingPresets) {
      add(preset.label, kPresetPrefix + preset.id);
    }
    choices.append(QVariantMap{});
    add(u"Custom Animation"_s, kCustomAnimation);
  }
  return choices;
}

QString DeviceSettings::effectChoice() const {
  if (!editableAnimation()) {
    return draft_.lightingEffect.value_or(QString());
  }
  const auto preset = std::ranges::find_if(limits_.lightingPresets, [&](const LightingPreset& preset) {
    return preset.animation.shows(*draft_.lightingAnimation);
  });
  return preset != limits_.lightingPresets.end() ? kPresetPrefix + preset->id : kCustomAnimation;
}

QString DeviceSettings::effectTitle() const {
  const auto current = effectChoice();
  for (const auto& choice : effectChoices()) {
    if (const auto map = choice.toMap(); map[u"value"_s].toString() == current) {
      return map[u"title"_s].toString();
    }
  }
  return u"—"_s;
}

bool DeviceSettings::editableAnimation() const {
  return draft_.lightingAnimation && draft_.lightingEffect == kAnimationEffect;
}

QVariantMap DeviceSettings::lightingAnimation() const {
  return draft_.lightingAnimation ? draft_.lightingAnimation->toVariant() : QVariantMap{};
}

QVariantMap DeviceSettings::shownAnimation() const {
  if (editableAnimation()) {
    return draft_.lightingAnimation->toVariant();
  }
  QStringList yellow;
  for (int color = 0; color < 7; ++color) {
    yellow.append(u"ffff00"_s);
  }
  // Neon Glare steps through its palette and brightens and dims each color once. Without a
  // host color, Constant Light and Breathing use ff ff 00.
  if (draft_.lightingEffect == u"neon-glare") {
    return stockAnimation(u"triangle"_s, neonPalette_).toVariant();
  }
  if (draft_.lightingEffect == u"constant") {
    return stockAnimation(LightingAnimation::kFade.toString(), yellow).toVariant();
  }
  if (draft_.lightingEffect == kAnimationEffect) {
    return stockAnimation(u"triangle"_s, yellow).toVariant();
  }
  return {};
}

bool DeviceSettings::chooseEffect(const QString& choice) {
  if (choice.startsWith(kPresetPrefix)) {
    const auto id = choice.mid(kPresetPrefix.size());
    const auto preset = std::ranges::find(limits_.lightingPresets, id, &LightingPreset::id);
    if (preset == limits_.lightingPresets.end() || !draft_.lightingAnimation) {
      return false;
    }
    update([&] {
      // A preset replaces the half of the animation it uses and keeps the other.
      draft_.lightingAnimation->use(preset->animation);
      draft_.lightingEffect = kAnimationEffect;
    });
    return false;
  }
  if (choice == kCustomAnimation) {
    update([&] { draft_.lightingEffect = kAnimationEffect; });
    return true;
  }
  setLightingEffect(choice);
  return false;
}

void DeviceSettings::setLightingAnimation(const QVariantMap& animation) {
  if (const auto parsed = LightingAnimation::fromVariant(animation); parsed && draft_.lightingAnimation) {
    update([&] {
      draft_.lightingAnimation = *parsed;
      draft_.lightingEffect = kAnimationEffect;
    });
  }
}

QVariantMap DeviceSettings::presetAnimation(const QString& id) const {
  if (!draft_.lightingAnimation) {
    return {};
  }
  auto animation = *draft_.lightingAnimation;
  if (const auto preset = std::ranges::find(limits_.lightingPresets, id, &LightingPreset::id); preset != limits_.lightingPresets.end()) {
    animation.use(preset->animation);
  }
  return animation.toVariant();
}

void DeviceSettings::setSwapsButtons(const bool enabled) {
  update([&] { draft_.swapsButtons = enabled; });
}

QVariantList DeviceSettings::cpiPresets() const {
  QVariantList presets;
  if (!resolution_) {
    return presets;
  }
  for (const auto& preset : resolution_->presets()) {
    presets.append(QVariantMap{
        {u"number"_s, preset.number},
        {u"display"_s, preset.display()},
        {u"enabled"_s, preset.enabled.value_or(true)},
        {u"active"_s, resolution_->savedActive() == preset.number},
    });
  }
  return presets;
}

void DeviceSettings::setSelectedCpiPreset(const int preset) {
  if (resolution_) {
    update([&] { resolution_->select(preset); });
  }
}

QString DeviceSettings::activeCpiDisplay() const {
  const auto* preset = resolution_ ? resolution_->activePreset() : nullptr;
  return preset ? preset->display() : u"—"_s;
}

QString DeviceSettings::selectedCpiDisplay() const {
  const auto* preset = resolution_ ? resolution_->selectedPreset() : nullptr;
  return preset ? preset->display() : u"—"_s;
}

bool DeviceSettings::hasSelectedAxes() const {
  const auto* preset = resolution_ ? resolution_->selectedPreset() : nullptr;
  return preset && preset->axes;
}

int DeviceSettings::selectedX() const { return hasSelectedAxes() ? resolution_->selectedPreset()->axes->x : 0; }
int DeviceSettings::selectedY() const { return hasSelectedAxes() ? resolution_->selectedPreset()->axes->y : 0; }

void DeviceSettings::setCpiLinked(const bool linked) {
  if (resolution_) {
    update([&] { resolution_->setLinked(linked); });
  }
}

void DeviceSettings::setSelectedAxes(const int x, const int y) {
  if (resolution_ && resolution_->writable() && hasSelectedAxes()) {
    update([&] { resolution_->updateAxes({x, y}); });
  }
}

void DeviceSettings::makeActive() {
  if (resolution_) {
    update([&] { resolution_->makeActive(); });
  }
}

ButtonAssignment DeviceSettings::action(const QString& input, const int preset) const {
  if (input == draft_.cycleButton) {
    return ButtonAssignment::presetCycle();
  }
  if (const auto bindings = draft_.assignments.find(preset); bindings != draft_.assignments.end()) {
    if (const auto pending = bindings->second.find(input); pending != bindings->second.end()) {
      return pending->second;
    }
  }
  if (input == saved_.cycleButton) {
    return ButtonAssignment::unassigned();
  }
  const auto table = buttonTables_.find(preset);
  const auto binding = table == buttonTables_.end() ? QJsonValue() : table->second[u"inputs"][input];
  if (!binding.isObject()) {
    return ButtonAssignment::stored(u"—"_s);
  }
  if (const auto usage = binding[u"keyboardUsage"]; usage.isDouble()) {
    return ButtonAssignment::keyboard(usage.toInt());
  }
  if (const auto shortcut = binding[u"keyboardShortcut"]; shortcut.isObject()) {
    return ButtonAssignment::keyboard(shortcut[u"usage"].toInt(),
                                      keyboardModifiers(shortcut[u"modifiers"].toVariant().toStringList()));
  }
  if (const auto command = sensitivityCommand(binding[u"cpiAction"].toString())) {
    return ButtonAssignment::command(*command);
  }
  return ButtonAssignment::stored(binding[u"label"].toString());
}

void DeviceSettings::assign(const ButtonAssignment& action, const QString& input, const int preset) {
  update([&] {
    if (action.kind() == ButtonAssignment::Kind::presetCycle) {
      draft_.cycleButton = input;
      for (auto& bindings : draft_.assignments | std::views::values) {
        bindings.erase(input);
      }
    } else {
      draft_.assignments[preset][input] = action;
    }
  });
}

QString DeviceSettings::assignmentLabel(const QString& input) const { return action(input, draft_.buttonPreset).label(); }

QVariantMap DeviceSettings::assignment(const QString& input) const {
  return action(input, draft_.buttonPreset).toVariant();
}

bool DeviceSettings::canEdit(const QString& input) const {
  return editableButtons_ && canEditInput(input, draft_.buttonPreset) && input != draft_.cycleButton;
}

bool DeviceSettings::assign(const QString& input, const QVariantMap& assignment) {
  const auto action = ButtonAssignment::fromVariant(assignment);
  if (!action || !buttonInput(input)) {
    return false;
  }
  assign(*action, input, draft_.buttonPreset);
  return true;
}

QString DeviceSettings::clickAction(const QString& input) const {
  const auto found = draft_.clickActions.find(input);
  return found == draft_.clickActions.end() ? QString() : found->second;
}

void DeviceSettings::setClickAction(const QString& input, const QString& action) {
  if (kClickInputs.contains(input) && kEditableClickActions.contains(action)) {
    update([&] { draft_.clickActions[input] = action; });
  }
}

void DeviceSettings::addButtonTable(const QJsonObject& table) {
  update([&] { buttonTables_[table[u"preset"].toInt(1)] = table; });
}

void DeviceSettings::setButtonPreset(const int preset) {
  update([&] { draft_.buttonPreset = preset; });
}

QList<Command> DeviceSettings::edits() const {
  auto commands = resolution_ ? resolution_->edits() : QList<Command>{};
  const auto number = [&](const char16_t* method, const char16_t* key, const std::optional<int>& current,
                           const std::optional<int>& previous) {
    if (current != previous && current) {
      commands.append({QString::fromUtf16(method), {{QString::fromUtf16(key), *current}}});
    }
  };
  number(u"reportingRate.set", u"hertz", draft_.reportingRate, saved_.reportingRate);
  number(u"buttonDelay.set", u"milliseconds", draft_.keyResponse, saved_.keyResponse);
  if (!draft_.calibrationManual) {
    if (saved_.calibrationManual) {
      commands.append({u"calibration.setDefault"_s, {}});
    }
  } else if (!saved_.calibrationManual) {
    number(u"calibration.set", u"level", draft_.calibrationLevel, std::nullopt);
  } else {
    number(u"calibration.set", u"level", draft_.calibrationLevel, saved_.calibrationLevel);
  }
  number(u"lighting.setBrightness", u"level", draft_.brightness, saved_.brightness);
  // The animation selects Breathing, so a different effect chosen afterwards comes next.
  if (draft_.lightingAnimation && saved_.lightingAnimation && !draft_.lightingAnimation->shows(*saved_.lightingAnimation)) {
    commands.append({u"lighting.setAnimation"_s, draft_.lightingAnimation->toJson()});
  }
  if (draft_.lightingEffect != saved_.lightingEffect && draft_.lightingEffect) {
    commands.append({u"lighting.setEffect"_s, {{u"effect"_s, *draft_.lightingEffect}}});
  }
  if (draft_.wheelColors && draft_.wheelColors != saved_.wheelColors) {
    commands.append({u"lighting.setWheelColors"_s, {{u"colors"_s, QJsonArray::fromStringList(*draft_.wheelColors)}}});
  }
  if (draft_.cycleButton != saved_.cycleButton && !draft_.cycleButton.isEmpty()) {
    commands.append({u"buttons.setTrigger"_s, {{u"input"_s, draft_.cycleButton}}});
  }
  int selected = saved_.buttonPreset;
  for (const auto& [preset, bindings] : draft_.assignments) {
    QList<Command> assignments;
    for (const auto& input : buttonInputs()) {
      const auto binding = bindings.find(input.id);
      const auto action = binding == bindings.end() ? std::nullopt : binding->second.wireAction();
      if (action) {
        assignments.append({u"buttons.assign"_s, {{u"input"_s, input.id}, {u"action"_s, *action}}});
      }
    }
    if (!assignments.isEmpty()) {
      if (usesButtonPresets_) {
        commands.append({u"buttons.selectPreset"_s, {{u"preset"_s, preset}}});
      }
      commands += assignments;
      selected = preset;
    }
  }
  if (usesButtonPresets_ && selected != draft_.buttonPreset) {
    commands.append({u"buttons.selectPreset"_s, {{u"preset"_s, draft_.buttonPreset}}});
  }
  for (const auto& input : kClickInputs) {
    const auto current = draft_.clickActions.find(input);
    const auto previous = saved_.clickActions.find(input);
    if (current != draft_.clickActions.end() &&
        (previous == saved_.clickActions.end() || current->second != previous->second)) {
      commands.append({u"click.assign"_s, {{u"input"_s, input}, {u"action"_s, current->second}}});
    }
  }
  if (draft_.swapsButtons != saved_.swapsButtons) {
    commands.append({u"click.swap"_s, {{u"enabled"_s, draft_.swapsButtons}}});
  }
  return commands;
}

void DeviceSettings::revert() {
  update([&] {
    draft_ = submitted_.value_or(saved_);
    if (resolution_) {
      resolution_->revert();
    }
  });
}

void DeviceSettings::beginApply() {
  update([&] {
    submitted_ = draft_;
    if (resolution_) {
      resolution_->beginApply();
    }
  });
}

void DeviceSettings::finishApply(const DeviceSettings* readback) {
  update([&] {
    if (resolution_) {
      resolution_->finishApply(readback && readback->resolution_ ? &*readback->resolution_ : nullptr);
    }
    const auto submitted = std::exchange(submitted_, std::nullopt);
    if (!submitted || !readback) {
      return;
    }
    // Keep edits made after submission and use the device readback for everything else.
    auto updated = readback->draft_;
    const auto keepNewValue = [&](auto SettingsDraft::* field) {
      if (draft_.*field != (*submitted).*field) {
        updated.*field = draft_.*field;
      }
    };
    keepNewValue(&SettingsDraft::cycleButton);
    keepNewValue(&SettingsDraft::reportingRate);
    keepNewValue(&SettingsDraft::keyResponse);
    keepNewValue(&SettingsDraft::calibrationLevel);
    keepNewValue(&SettingsDraft::calibrationManual);
    keepNewValue(&SettingsDraft::brightness);
    keepNewValue(&SettingsDraft::lightingEffect);
    keepNewValue(&SettingsDraft::lightingAnimation);
    keepNewValue(&SettingsDraft::wheelColors);
    keepNewValue(&SettingsDraft::swapsButtons);
    for (const auto& [input, action] : draft_.clickActions) {
      const auto previous = submitted->clickActions.find(input);
      if (previous == submitted->clickActions.end() || previous->second != action) {
        updated.clickActions[input] = action;
      }
    }
    for (const auto& [preset, bindings] : draft_.assignments) {
      for (const auto& [input, action] : bindings) {
        const auto previousPreset = submitted->assignments.find(preset);
        const bool changed = previousPreset == submitted->assignments.end() || !previousPreset->second.contains(input) ||
                             previousPreset->second.at(input) != action;
        if (changed) {
          updated.assignments[preset][input] = action;
        }
      }
    }

    if (resolutionWritable() != readback->resolutionWritable()) {
      resolution_ = readback->resolution_;
    }
    enabledButtonPresets_ = readback->enabledButtonPresets_;
    editableButtons_ = readback->editableButtons_;
    customClicks_ = readback->customClicks_;
    buttonTables_ = readback->buttonTables_;
    saved_ = readback->saved_;
    draft_ = updated;
  });
}

std::optional<int> DeviceSettings::presetSelectedDuringApply() const {
  if (!submitted_ || submitted_->buttonPreset == draft_.buttonPreset) {
    return std::nullopt;
  }
  return draft_.buttonPreset;
}

QVariantList clickActionChoices(const QString& current) {
  QVariantList choices;
  if (!kEditableClickActions.contains(current)) {
    choices.append(QVariantMap{{u"id"_s, current}, {u"title"_s, clickActionTitle(current)}});
  }
  for (const auto& action : kEditableClickActions) {
    choices.append(QVariantMap{{u"id"_s, action}, {u"title"_s, clickActionTitle(action)}});
  }
  return choices;
}

QString clickActionTitle(const QString& action) {
  if (action == u"double-hit") return u"Double click"_s;
  if (action == u"triple-hit") return u"Triple click"_s;
  if (action == u"four-combos") return u"Four clicks"_s;
  if (action == u"right-click") return u"Right click"_s;
  if (action == u"none") return u"No action"_s;
  return u"Unknown"_s;
}

}  // namespace ob::gui
