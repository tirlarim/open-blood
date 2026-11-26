#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@protocol OpenBloodXPC
- (void)sendRequest:(NSData *)request reply:(void (^)(NSData *response))reply;
@end

NS_ASSUME_NONNULL_END
