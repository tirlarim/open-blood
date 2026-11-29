// The settings draft builds the same `device.apply` batch as the macOS app.

#include "ButtonCatalog.h"
#include "DeviceSettings.h"
#include "LightingAnimation.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ob::gui;

namespace {

QJsonObject json(const char* text) { return QJsonDocument::fromJson(text).object(); }

DeviceReadback fullKeyReadback() {
  DeviceReadback readback;
  readback.info = json(R"({"limits":{"cpi":{"min":100,"max":12000,"step":50},"reportingRates":[125,250,500,1000,2000],
      "buttonDelayMs":{"min":0,"max":16},"calibrationLevel":{"min":1,"max":16},"brightness":{"min":0,"max":3},
      "lightingEffects":[{"id":"neon-glare","label":"Neon Glare System"},{"id":"breathing","label":"Breathing"}]}})");
  readback.cpi = json(R"({"source":"custom","activePreset":1,"override":false,"factory":{"startupPreset":1,"presets":[]},
      "custom":{"startupPreset":1,"enabledCount":2,"presets":[
        {"number":1,"enabled":true,"axes":{"x":1000,"y":1000}},{"number":2,"enabled":true,"axes":{"x":1200,"y":1200}}]}})");
  readback.rate = json(R"({"activeHz":2000,"savedHz":2000})");
  readback.delay = json(R"({"milliseconds":0,"custom":true})");
  readback.calibration = json(R"({"active":{"level":3,"manual":true},"saved":{"level":3,"manual":true}})");
  readback.lighting = json(R"({"activeBrightness":3,"savedBrightness":3,"savedEffect":"neon-glare"})");
  readback.buttons = json(R"({"preset":1,"custom":true,"inputs":{
      "back":{"label":"Tab","keyboardUsage":43,"cpiAction":null},"1":{"label":"CPI Up","keyboardUsage":null,"cpiAction":"up"},
      "forward":{"label":"Mouse forward","keyboardUsage":null,"cpiAction":null}}})");
  readback.presets = json(R"({"active":1,"enabledCount":3,"storedCount":7})");
  readback.trigger = json(R"({"input":"3"})");
  return readback;
}

// The smooth-palette firmware with a saved palette animation and two presets.
DeviceReadback animationReadback() {
  auto readback = fullKeyReadback();
  auto limits = readback.info[u"limits"].toObject();
  limits[u"lightingCurves"_s] = QJsonArray{u"triangle"_s, u"sine"_s, u"constant"_s};
  limits[u"lightingPresets"_s] = json(R"({"presets":[
      {"id":"ocean","label":"Ocean","animation":{"wave":"fade","speed":1,
        "palette":["0040ff","00a0ff","00ffd0","0060ff","0020a0","00c0ff","0080ff"],
        "channels":[{"speed":0,"curve":"triangle","phase":0,"low":0,"high":0},{"speed":0,"curve":"triangle","phase":0,"low":0,"high":0},
                    {"speed":0,"curve":"triangle","phase":0,"low":0,"high":0}]}},
      {"id":"waves","label":"Rainbow waves","animation":{"wave":"channels","speed":0,
        "palette":["ff0000","ff8000","ffff00","00ff00","00ffff","0000ff","ff00ff"],
        "channels":[{"speed":128,"curve":"sine","phase":0,"low":0,"high":255},{"speed":128,"curve":"sine","phase":85,"low":0,"high":255},
                    {"speed":128,"curve":"sine","phase":170,"low":0,"high":255}]}}]})")[u"presets"];
  readback.info[u"limits"_s] = limits;
  readback.lighting = json(R"({"activeBrightness":3,"savedBrightness":3,"savedEffect":"breathing","savedWave":"fade","savedSpeed":0,
      "savedPalette":["ff0000","ff8000","ffff00","00ff00","00ffff","0000ff","ff00ff"],"savedChannels":null,"smoothPalettePatch":true})");
  return readback;
}

QStringList choiceValues(const QVariantList& choices) {
  QStringList values;
  for (const auto& choice : choices) {
    values.append(choice.toMap().value(u"value"_s).toString());
  }
  return values;
}

QStringList methods(const QList<Command>& commands) {
  QStringList result;
  for (const auto& command : commands) {
    result.append(command.method);
  }
  return result;
}

}  // namespace

class DeviceSettingsTest : public QObject {
  Q_OBJECT

private slots:
  void limitsCpiAndRatesToTheMouse() {
    auto readback = fullKeyReadback();
    QCOMPARE(DeviceSettings(readback).cpiMax(), 12000);
    QCOMPARE(DeviceSettings(readback).reportingRates().size(), 5);
    readback.cpi->insert(u"maxCpi"_s, 3200);
    readback.rate->insert(u"maxHz"_s, 1000);
    const DeviceSettings settings(readback);
    QCOMPARE(settings.cpiMax(), 3200);
    QCOMPARE(settings.reportingRates(), (QVariantList{125, 250, 500, 1000}));
  }

  void readsTheDraftWithoutEdits() {
    const DeviceSettings settings(fullKeyReadback());
    QVERIFY(!settings.hasChanges());
    QCOMPARE(settings.reportingRate().toInt(), 2000);
    QCOMPARE(settings.activeCpiDisplay(), QLocale().toString(1000));
    QCOMPARE(settings.assignmentLabel(u"back"_s), u"Tab"_s);
    QCOMPARE(settings.assignmentLabel(u"1"_s), u"CPI Up"_s);
    QCOMPARE(settings.assignmentLabel(u"3"_s), u"Next profile"_s);
    QVERIFY(!settings.canEdit(u"left"_s));
    QVERIFY(!settings.canEdit(u"3"_s));
    QVERIFY(settings.canEdit(u"back"_s));
  }

  void editsFactorySettingsInFullKeyProgramming() {
    // After a mode switch the mouse uses its factory records. The engine creates the custom records
    // on the first edit, so the settings stay editable.
    auto readback = fullKeyReadback();
    readback.cpi = json(R"({"source":"factory","activePreset":1,"override":false,"custom":null,
      "factory":{"startupPreset":1,"presets":[
        {"number":1,"enabled":true,"axes":{"x":1000,"y":1000}},{"number":2,"enabled":true,"axes":{"x":1200,"y":1200}}]}})");
    readback.buttons = json(R"({"preset":1,"custom":false,"inputs":{
      "back":{"label":"Mouse back","keyboardUsage":null,"cpiAction":null}}})");
    readback.presets = json(R"({"active":1,"enabledCount":1,"storedCount":1})");
    DeviceSettings settings(readback);
    QVERIFY(settings.resolutionWritable());
    QVERIFY(settings.editableButtons());
    QVERIFY(settings.canEdit(u"back"_s));

    settings.setSelectedCpiPreset(2);
    settings.setSelectedAxes(1400, 1400);
    settings.assign(ButtonAssignment::keyboard(0x2B), u"back"_s, 1);
    QCOMPARE(methods(settings.edits()), (QStringList{u"cpi.set"_s, u"buttons.selectPreset"_s, u"buttons.assign"_s}));
  }

  void ordersEditsLikeTheMacApp() {
    DeviceSettings settings(fullKeyReadback());
    settings.setBrightness(1);
    settings.setReportingRate(1000);
    settings.setSelectedCpiPreset(2);
    settings.setSelectedAxes(1600, 1600);
    settings.makeActive();
    settings.assign(ButtonAssignment::keyboard(0x2C), u"forward"_s, 2);
    settings.assign(ButtonAssignment::unassigned(), u"back"_s, 1);

    const auto commands = settings.edits();
    QCOMPARE(methods(commands), (QStringList{u"cpi.set"_s, u"cpi.setStartup"_s, u"cpi.select"_s, u"reportingRate.set"_s,
                                             u"lighting.setBrightness"_s, u"buttons.selectPreset"_s, u"buttons.assign"_s,
                                             u"buttons.selectPreset"_s, u"buttons.assign"_s, u"buttons.selectPreset"_s}));
    QCOMPARE(commands[0].params, json(R"({"preset":2,"x":1600,"y":1600})"));
    QCOMPARE(commands[6].params, json(R"({"input":"back","action":{"kind":"none"}})"));
    QCOMPARE(commands[8].params, json(R"({"input":"forward","action":{"kind":"keyboard","usage":44}})"));
    // The selected preset was M1, so the batch returns to it.
    QCOMPARE(commands[9].params, json(R"({"preset":1})"));
  }

  void showsStockEffectsWithoutTheAnimationPatch() {
    DeviceSettings settings(fullKeyReadback());
    QVERIFY(!settings.hasAnimations());
    QCOMPARE(choiceValues(settings.effectChoices()), (QStringList{u"neon-glare"_s, u"breathing"_s}));
    // Neon Glare cycles through the firmware palette.
    QCOMPARE(settings.shownAnimation()[u"wave"_s].toString(), u"triangle"_s);
    QCOMPARE(settings.shownAnimation()[u"palette"_s].toStringList().first(), u"ff0000"_s);
    QVERIFY(!settings.editableAnimation());
  }

  void listsPresetsInPlaceOfBreathing() {
    DeviceSettings settings(animationReadback());
    QVERIFY(settings.hasAnimations());
    QCOMPARE(choiceValues(settings.effectChoices()),
             (QStringList{u"neon-glare"_s, QString(), u"preset:ocean"_s, u"preset:waves"_s, QString(), u"custom-animation"_s}));
    QCOMPARE(settings.effectTitle(), u"Custom Animation"_s);
    QVERIFY(settings.editableAnimation());

    // A channel preset keeps the palette and replaces the channels.
    QVERIFY(!settings.chooseEffect(u"preset:waves"_s));
    QCOMPARE(settings.effectTitle(), u"Rainbow waves"_s);
    QCOMPARE(settings.lightingAnimation()[u"palette"_s].toStringList().first(), u"ff0000"_s);
    QVERIFY(settings.chooseEffect(u"custom-animation"_s));
  }

  void writesTheAnimationBeforeTheEffect() {
    DeviceSettings settings(animationReadback());
    QVERIFY(!settings.chooseEffect(u"preset:ocean"_s));
    QCOMPARE(methods(settings.edits()), QStringList{u"lighting.setAnimation"_s});
    QCOMPARE(settings.edits()[0].params[u"speed"].toInt(), 1);

    settings.setLightingEffect(u"neon-glare"_s);
    QCOMPARE(methods(settings.edits()), (QStringList{u"lighting.setAnimation"_s, u"lighting.setEffect"_s}));
  }

  void computesChannelCurves() {
    const auto animation = *LightingAnimation::fromJson(json(R"({"wave":"channels","speed":0,
        "palette":["ff0000","ff8000","ffff00","00ff00","00ffff","0000ff","ff00ff"],
        "channels":[{"speed":64,"curve":"triangle","phase":0,"low":10,"high":210},{"speed":0,"curve":"constant","phase":0,"low":0,"high":40},
                    {"speed":128,"curve":"sawtooth","phase":128,"low":0,"high":255}]})"));
    // Red takes two breaths per cycle and peaks halfway.
    QCOMPARE(animation.span(), 4.0);
    QCOMPARE(animation.value(0, 0), 10.0);
    QCOMPARE(animation.value(0, 1), 210.0);
    QCOMPARE(animation.peak(0), 1.0);
    QCOMPARE(animation.value(1, 3.3), 40.0);
    QCOMPARE(animation.value(2, 0), 127.5);
    QCOMPARE(animation.speedPosition(), 2);

    auto edited = animation;
    edited.setComponent(1, 1, 0x40);
    QCOMPARE(edited.palette[1], u"ff4000"_s);
  }

  void movesThePresetCycleToAnotherInput() {
    DeviceSettings settings(fullKeyReadback());
    settings.assign(ButtonAssignment::keyboard(0x04), u"n"_s, 1);
    settings.assign(ButtonAssignment::presetCycle(), u"n"_s, 1);
    QCOMPARE(methods(settings.edits()), QStringList{u"buttons.setTrigger"_s});
    QCOMPARE(settings.assignmentLabel(u"n"_s), u"Next profile"_s);
    QCOMPARE(settings.assignmentLabel(u"3"_s), u"No action"_s);
  }

  void keepsEditsMadeDuringApply() {
    DeviceSettings settings(fullKeyReadback());
    settings.setBrightness(1);
    settings.beginApply();
    settings.setCalibrationLevel(5);
    QVERIFY(settings.hasChanges());

    auto confirmed = fullKeyReadback();
    confirmed.lighting = json(R"({"activeBrightness":1,"savedBrightness":1,"savedEffect":"neon-glare"})");
    const DeviceSettings readback(confirmed);
    settings.finishApply(&readback);

    QCOMPARE(settings.brightness().toInt(), 1);
    QCOMPARE(methods(settings.edits()), QStringList{u"calibration.set"_s});
  }

  void revertsToTheSubmittedDraftDuringApply() {
    DeviceSettings settings(fullKeyReadback());
    settings.setBrightness(1);
    settings.beginApply();
    settings.setBrightness(2);
    settings.revert();
    QCOMPARE(settings.brightness().toInt(), 1);
    QVERIFY(!settings.hasChanges());
  }

  void switchesBetweenDefaultAndManualCalibration() {
    DeviceSettings settings(fullKeyReadback());
    QVERIFY(!settings.calibrationDefault());
    settings.setCalibrationDefault(true);
    QCOMPARE(methods(settings.edits()), QStringList{u"calibration.setDefault"_s});
    settings.setCalibrationDefault(false);
    QVERIFY(!settings.hasChanges());

    auto readback = fullKeyReadback();
    // Default mode reports the manual level that the firmware keeps.
    readback.calibration = json(R"({"active":{"level":3,"manual":false},"saved":{"level":3,"manual":false}})");
    DeviceSettings defaultMode(readback);
    QVERIFY(defaultMode.calibrationDefault());
    QCOMPARE(defaultMode.calibrationLevel().toInt(), 3);
    defaultMode.setCalibrationDefault(false);
    // Returning to manual mode writes the kept level.
    QCOMPARE(defaultMode.edits().size(), 1);
    QCOMPARE(defaultMode.edits()[0].params, json(R"({"level":3})"));
    defaultMode.setCalibrationLevel(5);
    QCOMPARE(defaultMode.edits()[0].params, json(R"({"level":5})"));
  }

  void writesClickProgramming() {
    DeviceReadback readback;
    readback.info = fullKeyReadback().info;
    readback.clicks = json(R"({"factory":{"N":"double-hit","3":"triple-hit"},
        "custom":{"assignments":{"N":"double-hit","3":"triple-hit"},"enabled":true,"swapped":false}})");
    DeviceSettings settings(readback);
    settings.setClickAction(u"3"_s, u"four-combos"_s);
    settings.setClickAction(u"3"_s, u"laser"_s);
    settings.setSwapsButtons(true);
    const auto commands = settings.edits();
    QCOMPARE(methods(commands), (QStringList{u"click.assign"_s, u"click.swap"_s}));
    QCOMPARE(commands[0].params, json(R"({"input":"3","action":"four-combos"})"));
  }

  void editsAllSettingsInLeftClickProgramming() {
    // Left Click Programming reads every setting except the button profiles and their trigger.
    auto readback = fullKeyReadback();
    readback.presets.reset();
    readback.trigger.reset();
    readback.buttons = json(R"({"preset":1,"custom":false,"inputs":{
      "back":{"label":"Mouse back","keyboardUsage":null,"cpiAction":null}}})");
    readback.clicks = json(R"({"factory":{"N":"double-hit","3":"triple-hit"},"custom":null})");
    DeviceSettings settings(readback);
    QVERIFY(!settings.usesButtonPresets());
    QVERIFY(settings.canEdit(u"back"_s));
    QVERIFY(!settings.canEdit(u"left"_s));

    settings.assign(ButtonAssignment::keyboard(0x2B), u"back"_s, 1);
    settings.setKeyResponse(3);
    settings.setClickAction(u"N"_s, u"right-click"_s);
    settings.setSwapsButtons(true);
    // The engine creates the click record on the first edit, and there is no profile to select.
    QCOMPARE(methods(settings.edits()),
             (QStringList{u"buttonDelay.set"_s, u"buttons.assign"_s, u"click.assign"_s, u"click.swap"_s}));
  }

  void mapsLinuxKeyCodesToUsages() {
    QCOMPARE(usageForEvdevKey(30), 0x04);   // A
    QCOMPARE(usageForEvdevKey(15), 0x2B);   // Tab
    QCOMPARE(usageForEvdevKey(125), 0xE3);  // Left Super
    QCOMPARE(usageForEvdevKey(240), 0);
    QCOMPARE(keyLabel(0x2B), u"Tab"_s);
    QCOMPARE(keyLabel(0xA5), u"Key 0xA5"_s);
  }

  void readsAndWritesKeyboardShortcuts() {
    auto readback = fullKeyReadback();
    readback.buttons = json(R"({"preset":1,"custom":true,"inputs":{
      "back":{"label":"Keyboard","keyboardUsage":null,"keyboardShortcut":{"usage":24,"modifiers":["ctrl","shift"]},"cpiAction":null},
      "forward":{"label":"Mouse forward","keyboardUsage":null,"keyboardShortcut":null,"cpiAction":null}}})");
    DeviceSettings settings(readback);
    QCOMPARE(settings.assignmentLabel(u"back"_s), u"Ctrl+Shift+U"_s);
    const auto shown = settings.assignment(u"back"_s);
    QCOMPARE(shown.value(u"usage"_s).toInt(), 0x18);
    QCOMPARE(shown.value(u"modifiers"_s).toStringList(), (QStringList{u"ctrl"_s, u"shift"_s}));
    QCOMPARE(settings.action(u"back"_s, 1), ButtonAssignment::keyboard(0x18, 0b0011));

    // The dialog adds Alt and Super with the toggles; the order of the names does not matter.
    const auto edited = ButtonAssignment::fromVariant(
        {{u"kind"_s, u"keyboard"_s}, {u"usage"_s, 0x18}, {u"modifiers"_s, QStringList{u"gui"_s, u"alt"_s, u"shift"_s, u"ctrl"_s}}});
    QVERIFY(edited);
    QCOMPARE(edited->label(), u"Ctrl+Alt+Shift+Super+U"_s);
    QVERIFY(settings.assign(u"forward"_s, edited->toVariant()));
    QCOMPARE(settings.edits().last().params,
             json(R"({"input":"forward","action":{"kind":"keyboard","usage":24,"modifiers":["ctrl","shift","alt","gui"]}})"));
  }

  void recordsModifiersFromKeyEvents() {
    QCOMPARE(keyboardModifierList(keyboardModifiers(Qt::ControlModifier | Qt::ShiftModifier)),
             (QStringList{u"ctrl"_s, u"shift"_s}));
    // Qt reports Super as Meta on Linux; the keypad flag is not a modifier key.
    QCOMPARE(keyboardModifierList(keyboardModifiers(Qt::MetaModifier | Qt::AltModifier | Qt::KeypadModifier)),
             (QStringList{u"alt"_s, u"gui"_s}));
    QCOMPARE(keyboardModifiers(Qt::NoModifier), 0);
  }

  void assignsModifierKeysAlone() {
    QCOMPARE(*ButtonAssignment::keyboard(0xE3).wireAction(), json(R"({"kind":"keyboard","usage":227})"));
    QCOMPARE(ButtonAssignment::keyboard(0xE3).label(), u"Left Super"_s);
    QVERIFY(!ButtonAssignment::keyboard(0xE0, 0b0010).wireAction());
    QCOMPARE(ButtonAssignment::keyboard(0x04).toVariant().value(u"modifiers"_s).toStringList(), QStringList{});
  }

  void encodesActionsForTheProtocol() {
    setButtonCatalog(json(R"json({"office":[{"name":"copy","label":"Copy (Ctrl+C)","menu":"shortcuts"},
        {"name":"double-click","label":"Double click","menu":"mouse"}],"media":[{"name":"mute","label":"Mute"}]})json"));
    QCOMPARE(categoryCommands(u"back"_s, u"shortcuts"_s, false).size(), 1);
    const auto copy = ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"shortcuts"_s}, {u"id"_s, u"copy"_s}});
    QCOMPARE(copy->label(), u"Copy (Ctrl+C)"_s);
    QCOMPARE(*copy->wireAction(), json(R"({"kind":"office","name":"copy"})"));
    const auto mute = ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"media"_s}, {u"id"_s, u"mute"_s}});
    QCOMPARE(*mute->wireAction(), json(R"({"kind":"media","name":"mute"})"));
    const auto scroll = ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"mouse"_s}, {u"id"_s, u"scroll-up"_s}});
    QVERIFY(scroll);
    QCOMPARE(*scroll->wireAction(), json(R"({"kind":"scroll","name":"up"})"));
    const auto sniper = ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"sniper"_s}, {u"id"_s, u"4"_s}});
    QCOMPARE(*sniper->wireAction(), json(R"({"kind":"sniper","preset":4})"));
    const auto doubleClick =
        ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"mouse"_s}, {u"id"_s, u"double-click"_s}});
    QCOMPARE(*doubleClick->wireAction(), json(R"({"kind":"office","name":"double-click"})"));
    QVERIFY(!ButtonAssignment::presetCycle().wireAction());
    QVERIFY(!ButtonAssignment::fromVariant({{u"kind"_s, u"command"_s}, {u"category"_s, u"media"_s}, {u"id"_s, u"laser"_s}}));
  }
};

QTEST_GUILESS_MAIN(DeviceSettingsTest)
#include "DeviceSettingsTest.moc"
