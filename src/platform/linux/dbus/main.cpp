// The OpenBlood D-Bus service. It carries the engine's JSON service protocol on the
// user's session bus, and the bus starts it on demand through its activation file.
#include <backtrace/errors/formatter.hpp>
#include <fmt/format.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <systemd/sd-bus.h>
#include <systemd/sd-event.h>
#include <time.h>
#include <unistd.h>

import std;
import foundation;
import ob;

namespace ob::dbus {
namespace {

using namespace std::chrono_literals;

constexpr auto kBusName = "com.tirlarim.OpenBlood";
constexpr auto kObjectPath = "/com/tirlarim/OpenBlood";
constexpr auto kInterface = "com.tirlarim.OpenBlood1";
// Without requests for this long the service exits, and the bus starts it again on demand.
constexpr std::chrono::microseconds kIdleExit = 60s;
// After releasing the bus name, calls that were already routed here still get answers.
constexpr std::chrono::microseconds kReleaseGrace = 2s;

template <auto Release>
struct Releaser {
  void operator()(auto* object) const noexcept { Release(object); }
};

using Bus = std::unique_ptr<sd_bus, Releaser<sd_bus_flush_close_unref>>;
using Event = std::unique_ptr<sd_event, Releaser<sd_event_unref>>;
using EventSource = std::unique_ptr<sd_event_source, Releaser<sd_event_source_unref>>;
using Slot = std::unique_ptr<sd_bus_slot, Releaser<sd_bus_slot_unref>>;
using Message = std::unique_ptr<sd_bus_message, Releaser<sd_bus_message_unref>>;

i32 check(const i32 result, const std::string_view operation) {
  if (result < 0) {
    throw ServiceTransportError("{} failed: {}", operation, std::strerror(-result));
  }
  return result;
}

// One Request call. The bus thread owns `call`; the HID thread fills `response`.
struct Job {
  Message call;
  std::string sender;
  std::string request;
  std::string response;
  std::atomic_bool cancelled = false;
};

class Service {
public:
  Service() {
    sd_event* event = nullptr;
    check(sd_event_default(&event), "Creating the event loop");
    event_.reset(event);
    sd_bus* bus = nullptr;
    check(sd_bus_open_user(&bus), "Connecting to the session bus");
    bus_.reset(bus);
    check(sd_bus_attach_event(bus_.get(), event_.get(), SD_EVENT_PRIORITY_NORMAL), "Attaching the bus");

    // A null handler ends the loop. The signals are blocked before the HID thread starts,
    // so they reach only the event loop.
    for (const i32 signal : {SIGTERM, SIGINT}) {
      check(sd_event_add_signal(event_.get(), nullptr, signal, nullptr, nullptr), "Handling termination signals");
    }

    completionFd_ = check(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK), "Creating the completion eventfd");
    sd_event_source* source = nullptr;
    check(sd_event_add_io(event_.get(), &source, completionFd_, EPOLLIN, &Service::onCompleted, this),
          "Watching completed requests");
    completions_.reset(source);
    check(sd_event_add_time_relative(event_.get(), &source, CLOCK_MONOTONIC, usec(kIdleExit), 0, &Service::onIdle, this),
          "Creating the idle timer");
    idleTimer_.reset(source);

    sd_bus_slot* slot = nullptr;
    check(sd_bus_match_signal(bus_.get(), &slot, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                              "NameOwnerChanged", &Service::onNameOwnerChanged, this),
          "Watching client disconnects");
    ownerWatch_.reset(slot);
    check(sd_bus_add_object_vtable(bus_.get(), &slot, kObjectPath, kInterface, kVtable, this), "Exporting the service object");
    object_.reset(slot);
    check(sd_bus_request_name(bus_.get(), kBusName, 0), "Acquiring the bus name");

    worker_ = std::jthread([this](const std::stop_token stop) { serve(stop); });
  }

  Service(const Service&) = delete;
  Service& operator=(const Service&) = delete;

  ~Service() {
    // Device operations stop at their next safe point, and unanswered callers see the
    // connection close.
    for (const auto& job : inFlight_) {
      job->cancelled = true;
    }
    worker_.request_stop();
    worker_.join();
    completions_.reset();
    ::close(completionFd_);
  }

  i32 run() {
    Logger::info("Serving {} on the session bus.", kBusName);
    return check(sd_event_loop(event_.get()), "Running the event loop");
  }

private:
  static constexpr u64 usec(const std::chrono::microseconds duration) { return static_cast<u64>(duration.count()); }

  static i32 onRequest(sd_bus_message* call, void* context, sd_bus_error*) {
    auto& service = *static_cast<Service*>(context);
    const char* request = nullptr;
    if (const i32 result = sd_bus_message_read(call, "s", &request); result < 0) {
      return result;
    }
    auto job = std::make_shared<Job>();
    job->call.reset(sd_bus_message_ref(call));
    job->sender = sd_bus_message_get_sender(call) ? sd_bus_message_get_sender(call) : "";
    job->request = request;
    service.inFlight_.push_back(job);
    sd_event_source_set_enabled(service.idleTimer_.get(), SD_EVENT_OFF);
    {
      const std::lock_guard lock(service.mutex_);
      service.pending_.push_back(std::move(job));
    }
    service.ready_.notify_one();
    // The reply is sent when the HID thread finishes the request.
    return 1;
  }

  static i32 onNameOwnerChanged(sd_bus_message* signal, void* context, sd_bus_error*) {
    auto& service = *static_cast<Service*>(context);
    const char* name = nullptr;
    const char* oldOwner = nullptr;
    const char* newOwner = nullptr;
    if (sd_bus_message_read(signal, "sss", &name, &oldOwner, &newOwner) < 0 || *newOwner != '\0') {
      return 0;
    }
    for (const auto& job : service.inFlight_) {
      if (job->sender == name) {
        job->cancelled = true;
      }
    }
    return 0;
  }

  static i32 onCompleted(sd_event_source*, i32, u32, void* context) {
    auto& service = *static_cast<Service*>(context);
    eventfd_t count = 0;
    static_cast<void>(eventfd_read(service.completionFd_, &count));
    std::vector<std::shared_ptr<Job>> completed;
    {
      const std::lock_guard lock(service.mutex_);
      completed.swap(service.completed_);
    }
    for (const auto& job : completed) {
      // The caller may have left; the request itself is complete either way.
      if (const i32 result = sd_bus_reply_method_return(job->call.get(), "s", job->response.c_str()); result < 0) {
        Logger::debug("Reply to {} failed: {}", job->sender, std::strerror(-result));
      }
      std::erase(service.inFlight_, job);
    }
    if (service.inFlight_.empty()) {
      service.armIdleTimer();
    }
    return 0;
  }

  static i32 onIdle(sd_event_source*, u64, void* context) {
    auto& service = *static_cast<Service*>(context);
    if (!service.inFlight_.empty()) {
      return 0;
    }
    if (service.released_) {
      return sd_event_exit(service.event_.get(), 0);
    }
    // New calls now start another instance; finish the ones already queued here first.
    if (const i32 result = sd_bus_release_name(service.bus_.get(), kBusName); result < 0) {
      Logger::warning("Releasing {} failed: {}", kBusName, std::strerror(-result));
    }
    service.released_ = true;
    service.armIdleTimer();
    return 0;
  }

  void armIdleTimer() {
    sd_event_source_set_time_relative(idleTimer_.get(), usec(released_ ? kReleaseGrace : kIdleExit));
    sd_event_source_set_enabled(idleTimer_.get(), SD_EVENT_ONESHOT);
  }

  // The HID thread. Requests run one at a time, in arrival order.
  void serve(const std::stop_token stop) {
    for (;;) {
      std::shared_ptr<Job> job;
      {
        std::unique_lock lock(mutex_);
        if (!ready_.wait(lock, stop, [this] { return !pending_.empty(); })) {
          return;
        }
        job = std::move(pending_.front());
        pending_.pop_front();
      }
      job->response = handleServiceRequest(job->request, {.cancelled = [&job] { return job->cancelled.load(); }});
      {
        const std::lock_guard lock(mutex_);
        completed_.push_back(std::move(job));
      }
      static_cast<void>(eventfd_write(completionFd_, 1));
    }
  }

  static inline const sd_bus_vtable kVtable[] = {
      SD_BUS_VTABLE_START(0),
      SD_BUS_METHOD_WITH_NAMES("Request", "s", SD_BUS_PARAM(request), "s", SD_BUS_PARAM(response), &Service::onRequest,
                               SD_BUS_VTABLE_UNPRIVILEGED),
      SD_BUS_VTABLE_END,
  };

  Event event_;
  Bus bus_;
  EventSource completions_;
  EventSource idleTimer_;
  Slot ownerWatch_;
  Slot object_;
  i32 completionFd_ = -1;
  bool released_ = false;
  // Bus thread only.
  std::vector<std::shared_ptr<Job>> inFlight_;
  // Shared with the HID thread.
  std::mutex mutex_;
  std::condition_variable_any ready_;
  std::deque<std::shared_ptr<Job>> pending_;
  std::vector<std::shared_ptr<Job>> completed_;
  std::jthread worker_;
};

void blockTerminationSignals() {
  sigset_t signals;
  sigemptyset(&signals);
  sigaddset(&signals, SIGTERM);
  sigaddset(&signals, SIGINT);
  check(-pthread_sigmask(SIG_BLOCK, &signals, nullptr), "Blocking termination signals");
}

}  // namespace
}  // namespace ob::dbus

i32 main() try {
  ob::initLogging("open-blood-service");
  ob::dbus::blockTerminationSignals();
  ob::dbus::Service service;
  const auto code = service.run();
  // OPEN_BLOOD_HID_TRACE=1 in the service environment saves the session's HID traffic.
  if (const auto path = ob::saveRequestedHidTrace()) {
    Logger::info("Saved the HID trace to {}.", path->string());
  }
  return code;
} catch (const TracedBaseError& error) {
  Logger::critical("{}", getExceptionChain(error));
  return 1;
} catch (const std::exception& error) {
  Logger::critical("Unexpected exception: {}", error.what());
  return 1;
}
