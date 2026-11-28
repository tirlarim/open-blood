#pragma once

// Calls the OpenBlood service on the session bus. See docs/service-protocol.md.

#include <QJsonObject>
#include <QString>
#include <exception>
#include <optional>

namespace ob::gui {

struct ServiceError {
  // A protocol error code, `service-unavailable` when the bus cannot start the service, or
  // `transport` when the call failed otherwise.
  QString code;
  QString message;
};

class ServiceFailure final : public std::exception {
public:
  explicit ServiceFailure(ServiceError error) : error_(std::move(error)) {}

  [[nodiscard]] const ServiceError& error() const { return error_; }
  [[nodiscard]] const char* what() const noexcept override { return "OpenBlood service request failed"; }

private:
  ServiceError error_;
};

class ServiceClient {
public:
  // Sends one request and returns its `result`. Blocks until the service replies, so
  // call it from a worker thread. Throws ServiceFailure.
  static QJsonObject request(const QString& method, const QJsonObject& params = {});

  // Replies by method name that stand in for the service, for rendering screens without a
  // mouse (see ScreenRenderer). Each value is a whole response. Clear with std::nullopt.
  static void setSampleReplies(std::optional<QJsonObject> replies);
};

}  // namespace ob::gui
