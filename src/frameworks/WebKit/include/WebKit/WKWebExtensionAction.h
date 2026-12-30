/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>

@class NSImage, NSMenuItem, NSPopover, UIImage, UIMenuElement, UIViewController, WKWebExtensionContext, WKWebView;
@protocol WKWebExtensionTab;

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@interface WKWebExtensionAction : NSObject
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)new NS_UNAVAILABLE;
@property (nonatomic, readonly, weak) WKWebExtensionContext *webExtensionContext;
@property (nonatomic, readonly, nullable, weak) id <WKWebExtensionTab> associatedTab;
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
- (nullable UIImage *)iconForSize:(CGSize)size;
#endif
#if !(defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE)
- (nullable NSImage *)iconForSize:(CGSize)size;
#endif
@property (nonatomic, readonly, copy) NSString *label;
@property (nonatomic, readonly, copy) NSString *badgeText;
@property (nonatomic) BOOL hasUnreadBadgeText;
@property (nonatomic, nullable, copy) NSString *inspectionName;
@property (nonatomic, readonly, getter=isEnabled) BOOL enabled;
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@property (nonatomic, readonly, copy) NSArray<UIMenuElement *> *menuItems;
#endif
#if !(defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE)
@property (nonatomic, readonly, copy) NSArray<NSMenuItem *> *menuItems;
#endif
@property (nonatomic, readonly) BOOL presentsPopup;
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@property (nonatomic, readonly, nullable) UIViewController *popupViewController;
#endif
#if !(defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE)
@property (nonatomic, readonly, nullable) NSPopover *popupPopover;
#endif
@property (nonatomic, readonly, nullable) WKWebView *popupWebView;
- (void)closePopup;
@end

NS_ASSUME_NONNULL_END
