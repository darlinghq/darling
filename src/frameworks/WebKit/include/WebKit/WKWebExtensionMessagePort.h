/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>


NS_ASSUME_NONNULL_BEGIN

extern NSErrorDomain const WKWebExtensionMessagePortErrorDomain API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

typedef NS_ERROR_ENUM(WKWebExtensionMessagePortErrorDomain, WKWebExtensionMessagePortError) {
    WKWebExtensionMessagePortErrorUnknown = 1,
    WKWebExtensionMessagePortErrorNotConnected,
    WKWebExtensionMessagePortErrorMessageInvalid,
} API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@interface WKWebExtensionMessagePort : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly, nullable) NSString *applicationIdentifier;
#if __BLOCKS__
@property (nonatomic, copy, nullable) void (^messageHandler)(id _Nullable message, NSError * _Nullable error);
@property (nonatomic, copy, nullable) void (^disconnectHandler)(NSError * _Nullable error);
#endif
@property (nonatomic, readonly, getter=isDisconnected) BOOL disconnected;
#if __BLOCKS__
- (void)sendMessage:(nullable id)message completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
#endif
- (void)disconnect;
- (void)disconnectWithError:(nullable NSError *)error;
@end

NS_ASSUME_NONNULL_END
