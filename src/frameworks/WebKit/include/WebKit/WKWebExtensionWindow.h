/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>

@class WKWebExtensionContext;
@protocol WKWebExtensionTab;

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, WKWebExtensionWindowType) {
    WKWebExtensionWindowTypeNormal,
    WKWebExtensionWindowTypePopup,
} API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

typedef NS_ENUM(NSInteger, WKWebExtensionWindowState) {
    WKWebExtensionWindowStateNormal,
    WKWebExtensionWindowStateMinimized,
    WKWebExtensionWindowStateMaximized,
    WKWebExtensionWindowStateFullscreen,
} API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@protocol WKWebExtensionWindow <NSObject>
@optional
- (NSArray<id <WKWebExtensionTab>> *)tabsForWebExtensionContext:(WKWebExtensionContext *)context;
- (nullable id <WKWebExtensionTab>)activeTabForWebExtensionContext:(WKWebExtensionContext *)context;
- (WKWebExtensionWindowType)windowTypeForWebExtensionContext:(WKWebExtensionContext *)context;
- (WKWebExtensionWindowState)windowStateForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setWindowState:(WKWebExtensionWindowState)state forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (BOOL)isPrivateForWebExtensionContext:(WKWebExtensionContext *)context;
- (CGRect)screenFrameForWebExtensionContext:(WKWebExtensionContext *)context;
- (CGRect)frameForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setFrame:(CGRect)frame forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)focusForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)closeForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
@end

NS_ASSUME_NONNULL_END
