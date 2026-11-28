#include "ServiceClient.h"
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kService = "com.tirlarim.OpenBlood";
constexpr auto kPath = "/com/tirlarim/OpenBlood";
constexpr auto kInterface = "com.tirlarim.OpenBlood1";
// Firmware recovery rewrites the whole flash; settings writes return within seconds.
constexpr int kTimeoutMs = 10 * 60 * 1000;

QString transportMessage(const QDBusMessage& reply) {
  switch (QDBusError(reply).type()) {
    case QDBusError::ServiceUnknown:
      return u"The session bus could not start open-blood-service. Reinstall OpenBlood, or register the service of a development build."_s;
    case QDBusError::NoReply:
    case QDBusError::Timeout:
    case QDBusError::TimedOut:
      return u"The OpenBlood service stopped responding. Refresh the mouse settings and try again."_s;
    case QDBusError::Disconnected:
      return u"OpenBlood cannot reach the session bus."_s;
    default:
      return reply.errorMessage();
  }
}

ServiceFailure invalidReply() {
  return ServiceFailure({u"invalid-reply"_s, u"The OpenBlood service returned an invalid reply."_s});
}

QMutex sampleMutex;
std::optional<QJsonObject> sampleReplies;

QJsonObject resultOf(const QJsonDocument& document) {
  if (!document.isObject() || document[u"version"].toInt() != 1) {
    throw invalidReply();
  }
  if (const auto error = document[u"error"]; error.isObject()) {
    throw ServiceFailure({error[u"code"].toString(), error[u"message"].toString()});
  }
  if (!document[u"result"].isObject()) {
    throw invalidReply();
  }
  return document[u"result"].toObject();
}

}  // namespace

void ServiceClient::setSampleReplies(std::optional<QJsonObject> replies) {
  const QMutexLocker lock(&sampleMutex);
  sampleReplies = std::move(replies);
}

QJsonObject ServiceClient::request(const QString& method, const QJsonObject& params) {
  {
    const QMutexLocker lock(&sampleMutex);
    if (sampleReplies) {
      const auto reply = sampleReplies->value(method);
      if (!reply.isObject()) {
        throw ServiceFailure({u"unknown-method"_s, u"No sample reply for %1."_s.arg(method)});
      }
      return resultOf(QJsonDocument(reply.toObject()));
    }
  }
  QJsonObject request{{u"version"_s, 1}, {u"method"_s, method}};
  if (!params.isEmpty()) {
    request[u"params"_s] = params;
  }
  auto message = QDBusMessage::createMethodCall(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                                                QString::fromLatin1(kInterface), u"Request"_s);
  message << QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact));
  const auto reply = QDBusConnection::sessionBus().call(message, QDBus::Block, kTimeoutMs);
  if (reply.type() == QDBusMessage::ErrorMessage) {
    const bool missing = QDBusError(reply).type() == QDBusError::ServiceUnknown;
    throw ServiceFailure({missing ? u"service-unavailable"_s : u"transport"_s, transportMessage(reply)});
  }
  if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() != 1) {
    throw invalidReply();
  }
  return resultOf(QJsonDocument::fromJson(reply.arguments().front().toString().toUtf8()));
}

}  // namespace ob::gui
