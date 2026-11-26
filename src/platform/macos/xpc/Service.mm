#import "OpenBloodXPC.h"
#include "Requests.hpp"
#include "platform/LogLocation.hpp"
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <queue>
#include <thread>
#include <utility>

namespace {

// HIDAPI attaches its shared IOHIDManager to the initializing thread's run loop.
// A serial dispatch queue can move later requests to a different thread.
class DeviceWorker {
public:
  DeviceWorker() : thread_([this](const std::stop_token stop) { run(stop); }) {}

  void submit(dispatch_block_t request) {
    {
      const std::lock_guard lock(mutex_);
      requests_.push(request);
    }
    ready_.notify_one();
  }

private:
  void run(const std::stop_token stop) {
    pthread_setname_np("OpenBlood HID");
    for (;;) {
      @autoreleasepool {
        dispatch_block_t request;
        {
          std::unique_lock lock(mutex_);
          if (!ready_.wait(lock, stop, [this] { return !requests_.empty(); })) {
            return;
          }
          request = std::move(requests_.front());
          requests_.pop();
        }
        request();
      }
    }
  }

  std::mutex mutex_;
  std::condition_variable_any ready_;
  std::queue<dispatch_block_t> requests_;
  std::jthread thread_;
};

}  // namespace

@interface OpenBloodPeer : NSObject <OpenBloodXPC>
- (instancetype)initWithCancellation:(std::shared_ptr<std::atomic_bool>)cancelled;
@end

@implementation OpenBloodPeer {
  std::shared_ptr<std::atomic_bool> _cancelled;
}

- (instancetype)initWithCancellation:(std::shared_ptr<std::atomic_bool>)cancelled {
  self = [super init];
  if (self) {
    _cancelled = std::move(cancelled);
  }
  return self;
}

- (void)sendRequest:(NSData *)request reply:(void (^)(NSData *))reply {
  static DeviceWorker worker;
  const auto cancelled = _cancelled;
  worker.submit(^{
    const auto *bytes = request.length == 0 ? "" : static_cast<const char *>(request.bytes);
    const auto response = ob::xpc::handleRequest({bytes, request.length}, [&] { return cancelled->load(); });
    reply([NSData dataWithBytes:response.data() length:response.size()]);
  });
}

@end

@interface OpenBloodListener : NSObject <NSXPCListenerDelegate>
@end

@implementation OpenBloodListener

- (BOOL)listener:(NSXPCListener *)listener shouldAcceptNewConnection:(NSXPCConnection *)connection {
  static_cast<void>(listener);
  const auto cancelled = std::make_shared<std::atomic_bool>(false);
  connection.exportedInterface = [NSXPCInterface interfaceWithProtocol:@protocol(OpenBloodXPC)];
  connection.exportedObject = [[OpenBloodPeer alloc] initWithCancellation:cancelled];
  connection.invalidationHandler = ^{ cancelled->store(true); };
  [connection resume];
  return YES;
}

@end

int main() {
  ob::initLogging("OpenBloodCore");
  @autoreleasepool {
    NSXPCListener *listener = [NSXPCListener serviceListener];
    __attribute__((objc_precise_lifetime)) OpenBloodListener *delegate = [OpenBloodListener new];
    listener.delegate = delegate;
    [listener resume];
  }
  return 0;
}
