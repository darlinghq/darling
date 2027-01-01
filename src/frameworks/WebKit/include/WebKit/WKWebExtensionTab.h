/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>

@class NSImage, UIImage, WKSnapshotConfiguration, WKWebExtensionContext, WKWebExtensionTabConfiguration, WKWebView;
@protocol WKWebExtensionWindow;

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSUInteger, WKWebExtensionTabChangedProperties) {
    WKWebExtensionTabChangedPropertiesNone = 0,
    WKWebExtensionTabChangedPropertiesLoading = 1 << 1,
    WKWebExtensionTabChangedPropertiesMuted = 1 << 2,
    WKWebExtensionTabChangedPropertiesPinned = 1 << 3,
    WKWebExtensionTabChangedPropertiesPlayingAudio = 1 << 4,
    WKWebExtensionTabChangedPropertiesReaderMode = 1 << 5,
    WKWebExtensionTabChangedPropertiesSize = 1 << 6,
    WKWebExtensionTabChangedPropertiesTitle = 1 << 7,
    WKWebExtensionTabChangedPropertiesURL = 1 << 8,
    WKWebExtensionTabChangedPropertiesZoomFactor = 1 << 9,
} API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@protocol WKWebExtensionTab <NSObject>
@optional
- (nullable id <WKWebExtensionWindow>)windowForWebExtensionContext:(WKWebExtensionContext *)context;
- (NSUInteger)indexInWindowForWebExtensionContext:(WKWebExtensionContext *)context;
- (nullable id <WKWebExtensionTab>)parentTabForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setParentTab:(nullable id <WKWebExtensionTab>)parentTab forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (nullable WKWebView *)webViewForWebExtensionContext:(WKWebExtensionContext *)context;
- (nullable NSString *)titleForWebExtensionContext:(WKWebExtensionContext *)context;
- (BOOL)isPinnedForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setPinned:(BOOL)pinned forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (BOOL)isReaderModeAvailableForWebExtensionContext:(WKWebExtensionContext *)context;
- (BOOL)isReaderModeActiveForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setReaderModeActive:(BOOL)active forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (BOOL)isPlayingAudioForWebExtensionContext:(WKWebExtensionContext *)context;
- (BOOL)isMutedForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setMuted:(BOOL)muted forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (CGSize)sizeForWebExtensionContext:(WKWebExtensionContext *)context;
- (double)zoomFactorForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setZoomFactor:(double)zoomFactor forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (nullable NSURL *)urlForWebExtensionContext:(WKWebExtensionContext *)context;
- (nullable NSURL *)pendingURLForWebExtensionContext:(WKWebExtensionContext *)context;
- (BOOL)isLoadingCompleteForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)detectWebpageLocaleForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSLocale * _Nullable locale, NSError * _Nullable error))completionHandler;
#endif
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
#if __BLOCKS__
- (void)takeSnapshotUsingConfiguration:(WKSnapshotConfiguration *)configuration forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(UIImage * _Nullable webpageImage, NSError * _Nullable error))completionHandler;
#endif
#endif
#if !(defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE)
#if __BLOCKS__
- (void)takeSnapshotUsingConfiguration:(WKSnapshotConfiguration *)configuration forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSImage * _Nullable webpageImage, NSError * _Nullable error))completionHandler;
#endif
#endif
#if __BLOCKS__
- (void)loadURL:(NSURL *)url forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)reloadFromOrigin:(BOOL)fromOrigin forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)goBackForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)goForwardForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)activateForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (BOOL)isSelectedForWebExtensionContext:(WKWebExtensionContext *)context;
#if __BLOCKS__
- (void)setSelected:(BOOL)selected forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)duplicateUsingConfiguration:(WKWebExtensionTabConfiguration *)configuration forWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(id <WKWebExtensionTab> _Nullable duplicatedTab, NSError * _Nullable error))completionHandler;
- (void)closeForWebExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(NSError * _Nullable error))completionHandler;
#endif
- (BOOL)shouldGrantPermissionsOnUserGestureForWebExtensionContext:(WKWebExtensionContext *)context;
- (BOOL)shouldBypassPermissionsForWebExtensionContext:(WKWebExtensionContext *)context;
@end

NS_ASSUME_NONNULL_END
