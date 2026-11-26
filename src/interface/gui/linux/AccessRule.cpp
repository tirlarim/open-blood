#include "AccessRule.h"
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kRulePath = "/etc/udev/rules.d/70-open-blood.rules";
// Copies the rule, then replays add events so that the connected mouse gets the new
// permissions without a replug.
constexpr auto kScript =
    "install -m 0644 \"$1\" \"$2\" && udevadm control --reload-rules && "
    "udevadm trigger --action=add --subsystem-match=hidraw --subsystem-match=usb";

}  // namespace

void AccessRule::install() {
  if (installing_) {
    return;
  }
  const auto pkexec = QStandardPaths::findExecutable(u"pkexec"_s);
  if (pkexec.isEmpty()) {
    emit finished(u"pkexec is not installed. Copy 70-open-blood.rules to /etc/udev/rules.d/ as root."_s);
    return;
  }
  auto* rule = new QTemporaryFile(this);
  QFile source(u":/qt/qml/OpenBlood/70-open-blood.rules"_s);
  if (!rule->open() || !source.open(QIODevice::ReadOnly) || rule->write(source.readAll()) < 0 || !rule->flush()) {
    delete rule;
    emit finished(u"OpenBlood could not prepare the udev rule."_s);
    return;
  }

  installing_ = true;
  emit installingChanged();
  auto* process = new QProcess(this);
  connect(process, &QProcess::finished, this, [this, process, rule](const int exitCode, const QProcess::ExitStatus status) {
    installing_ = false;
    emit installingChanged();
    // pkexec exits with 126 when the user dismisses the password dialog.
    if (status != QProcess::NormalExit || exitCode == 126 || exitCode == 127) {
      emit finished(exitCode == 126 ? QString() : u"The udev rule was not installed."_s);
    } else if (exitCode != 0) {
      emit finished(u"Installing the udev rule failed: %1"_s.arg(QString::fromLocal8Bit(process->readAllStandardError()).trimmed()));
    } else {
      emit finished({});
    }
    process->deleteLater();
    rule->deleteLater();
  });
  process->start(pkexec, {u"/bin/sh"_s, u"-c"_s, QString::fromLatin1(kScript), u"sh"_s, rule->fileName(),
                          QString::fromLatin1(kRulePath)});
}

}  // namespace ob::gui
