// OpenBlood for Linux: a Qt Quick window over the D-Bus service.

#include "BuildInfo.h"
#include "ScreenRenderer.h"
#include "ServiceClient.h"
#include "SvgImageProvider.h"
#include <QCommandLineParser>
#include <QDate>
#include <QFile>
#include <QJsonDocument>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char* argv[]) {
  // On GNOME, Qt picks the desktop portal theme, which ignores a dark color scheme request,
  // so the Wayland window decorations stayed light. The GNOME theme honors it.
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME") &&
      qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"GNOME"_s, Qt::CaseInsensitive)) {
    qputenv("QT_QPA_PLATFORMTHEME", "gnome");
  }
  QGuiApplication app(argc, argv);
  QGuiApplication::setApplicationName(u"OpenBlood"_s);
  QGuiApplication::setApplicationVersion(QString::fromLatin1(OPEN_BLOOD_VERSION));
  QGuiApplication::setDesktopFileName(QString::fromLatin1(OPEN_BLOOD_APP_ID));
  QGuiApplication::setWindowIcon(ob::gui::svgIcon(u":/qt/qml/OpenBlood/AppIcon.svg"_s));
  QQuickStyle::setStyle(u"Basic"_s);
  // The window is always dark, like the macOS app, so its Wayland decorations are too.
  // The package is built with Qt 6.4 and the property is writable since 6.8, so it is set
  // by name: 2 is Qt::ColorScheme::Dark.
  QGuiApplication::styleHints()->setProperty("colorScheme", 2);

  QCommandLineParser parser;
  parser.setApplicationDescription(u"Configure Bloody mice through the OpenBlood service."_s);
  parser.addHelpOption();
  parser.addVersionOption();
  const QCommandLineOption screenshot(u"screenshot"_s, u"Save the window to <file> after <seconds>, then quit."_s, u"file"_s);
  const QCommandLineOption delay(u"screenshot-delay"_s, u"Seconds before --screenshot (default 5)."_s, u"seconds"_s, u"5"_s);
  const QCommandLineOption size(u"window-size"_s, u"Open the window at <width>x<height> points."_s, u"size"_s);
  const QCommandLineOption render(u"render"_s, u"Draw each screen of the sample <file> into PNGs in <directory>, then quit."_s, u"file"_s);
  parser.addOptions({screenshot, delay, size, render});
  parser.addPositionalArgument(u"directory"_s, u"Output directory for --render."_s, u"[directory]"_s);
  parser.process(app);

  // --render reads sample replies from the start, so the window never calls the service.
  QJsonObject renderSample;
  if (parser.isSet(render)) {
    QFile file(parser.value(render));
    const auto sample = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()) : QJsonDocument();
    if (!sample.isObject() || parser.positionalArguments().size() != 1) {
      qCritical("--render needs a sample file and an output directory.");
      return 2;
    }
    renderSample = sample.object();
    ob::gui::ServiceClient::setSampleReplies(renderSample[u"replies"_s].toObject());
  }

  QQmlApplicationEngine engine;
  engine.addImageProvider(u"svg"_s, new ob::gui::SvgImageProvider);
  engine.setInitialProperties({
      {u"buildNumber"_s, QString::fromLatin1(OPEN_BLOOD_BUILD_NUMBER)},
      {u"buildDate"_s, QDate::fromString(QString::fromLatin1(OPEN_BLOOD_BUILD_DATE), Qt::ISODate)},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                   Qt::QueuedConnection);
  // Qt 6.4 has no loadFromModule() and does not search /qt/qml for modules.
  engine.addImportPath(u"qrc:/qt/qml"_s);
  engine.load(QUrl(u"qrc:/qt/qml/OpenBlood/qml/Main.qml"_s));

  auto* window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(engine.rootObjects().front());
  if (const auto dimensions = parser.value(size).split(u'x'); window && dimensions.size() == 2) {
    window->resize(dimensions[0].toInt(), dimensions[1].toInt());
  }
  // Documentation screenshots, also usable on a headless machine with -platform offscreen.
  if (parser.isSet(screenshot) && window) {
    QTimer::singleShot(parser.value(delay).toDouble() * 1000, &app, [window, path = parser.value(screenshot)] {
      const bool saved = window && window->grabWindow().save(path);
      QCoreApplication::exit(saved ? 0 : 1);
    });
  }
  // Documentation renders of every screen from sample service replies, without a mouse.
  if (parser.isSet(render) && window) {
    auto* renderer = new ob::gui::ScreenRenderer(window, renderSample, parser.positionalArguments().front());
    QTimer::singleShot(0, renderer, &ob::gui::ScreenRenderer::start);
  }
  return app.exec();
}
