// OpenBlood for Linux: a Qt Quick window over the D-Bus service.

#include "BuildInfo.h"
#include <QCommandLineParser>
#include <QDate>
#include <QGuiApplication>
#include <QIcon>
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
  QGuiApplication::setWindowIcon(QIcon(u":/qt/qml/OpenBlood/AppIcon.svg"_s));
  QQuickStyle::setStyle(u"Basic"_s);
  // The window is always dark, like the macOS app, so its Wayland decorations are too.
  QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);

  QCommandLineParser parser;
  parser.setApplicationDescription(u"Configure Bloody mice through the OpenBlood service."_s);
  parser.addHelpOption();
  parser.addVersionOption();
  const QCommandLineOption screenshot(u"screenshot"_s, u"Save the window to <file> after <seconds>, then quit."_s, u"file"_s);
  const QCommandLineOption delay(u"screenshot-delay"_s, u"Seconds before --screenshot (default 5)."_s, u"seconds"_s, u"5"_s);
  const QCommandLineOption size(u"window-size"_s, u"Open the window at <width>x<height> points."_s, u"size"_s);
  parser.addOptions({screenshot, delay, size});
  parser.process(app);

  QQmlApplicationEngine engine;
  engine.setInitialProperties({
      {u"buildNumber"_s, QString::fromLatin1(OPEN_BLOOD_BUILD_NUMBER)},
      {u"buildDate"_s, QDate::fromString(QString::fromLatin1(OPEN_BLOOD_BUILD_DATE), Qt::ISODate)},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                   Qt::QueuedConnection);
  engine.loadFromModule(u"OpenBlood"_s, u"Main"_s);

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
  return app.exec();
}
