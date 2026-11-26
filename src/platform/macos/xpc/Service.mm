#import "OpenBloodXPC.h"
#include "Requests.hpp"
#include <atomic>
#include <memory>

namespace {

dispatch_queue_t deviceQueue() {
  static dispatch_queue_t queue = dispatch_queue_create("com.tirlarim.openblood.core.device", DISPATCH_QUEUE_SERIAL);
  return queue;
}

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
  const auto cancelled = _cancelled;
  dispatch_async(deviceQueue(), ^{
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
  @autoreleasepool {
    NSXPCListener *listener = [NSXPCListener serviceListener];
    __attribute__((objc_precise_lifetime)) OpenBloodListener *delegate = [OpenBloodListener new];
    listener.delegate = delegate;
    [listener resume];
  }
  return 0;
}
