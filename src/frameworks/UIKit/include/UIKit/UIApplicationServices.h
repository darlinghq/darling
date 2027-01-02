/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#ifndef UIKIT_UIAPPLICATIONSERVICES_H
#define UIKIT_UIAPPLICATIONSERVICES_H

#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIApplication.h>
#import <UIKit/UIDevice.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIUserNotificationSettings.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSUInteger UIBackgroundTaskIdentifier NS_TYPED_ENUM;
UIKIT_EXTERN const UIBackgroundTaskIdentifier UIBackgroundTaskInvalid;
UIKIT_EXTERN const NSTimeInterval UIMinimumKeepAliveTimeout;
UIKIT_EXTERN const NSTimeInterval UIApplicationBackgroundFetchIntervalMinimum;
UIKIT_EXTERN const NSTimeInterval UIApplicationBackgroundFetchIntervalNever;
UIKIT_EXTERN NSRunLoopMode const UITrackingRunLoopMode;

typedef NS_ENUM(NSInteger, UIBackgroundRefreshStatus) {
	UIBackgroundRefreshStatusRestricted,
	UIBackgroundRefreshStatusDenied,
	UIBackgroundRefreshStatusAvailable,
};

typedef NS_ENUM(NSUInteger, UIBackgroundFetchResult) {
	UIBackgroundFetchResultNewData,
	UIBackgroundFetchResultNoData,
	UIBackgroundFetchResultFailed,
};

typedef NS_ENUM(NSInteger, UIStatusBarStyle) {
	UIStatusBarStyleDefault = 0,
	UIStatusBarStyleLightContent = 1,
	UIStatusBarStyleDarkContent = 3,
	UIStatusBarStyleBlackTranslucent = 1,
	UIStatusBarStyleBlackOpaque = 2,
};

typedef NS_ENUM(NSInteger, UIStatusBarAnimation) {
	UIStatusBarAnimationNone,
	UIStatusBarAnimationFade,
	UIStatusBarAnimationSlide,
};

#ifndef UIKIT_UIUSERINTERFACELAYOUTDIRECTION_DEFINED
#define UIKIT_UIUSERINTERFACELAYOUTDIRECTION_DEFINED
typedef NS_ENUM(NSInteger, UIUserInterfaceLayoutDirection) {
	UIUserInterfaceLayoutDirectionLeftToRight,
	UIUserInterfaceLayoutDirectionRightToLeft,
};
#endif

UIKIT_EXTERN NSNotificationName const UIApplicationWillChangeStatusBarOrientationNotification;
UIKIT_EXTERN NSNotificationName const UIApplicationDidChangeStatusBarOrientationNotification;
UIKIT_EXTERN NSNotificationName const UIApplicationWillChangeStatusBarFrameNotification;
UIKIT_EXTERN NSNotificationName const UIApplicationDidChangeStatusBarFrameNotification;
UIKIT_EXTERN NSString *const UIApplicationStatusBarOrientationUserInfoKey;
UIKIT_EXTERN NSString *const UIApplicationStatusBarFrameUserInfoKey;
UIKIT_EXTERN NSExceptionName const UIApplicationInvalidInterfaceOrientationException;
UIKIT_EXTERN UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsLocalNotificationKey;
UIKIT_EXTERN UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsEventAttributionKey;
UIKIT_EXTERN UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsUserActivityDictionaryKey;
UIKIT_EXTERN NSString *const UIApplicationOpenDefaultApplicationsSettingsURLString;

@class UIWindow, UIApplicationShortcutItem, UIUserNotificationSettings;

@interface UIApplication (UIApplicationServices)
@property (nullable, nonatomic, readonly) UIWindow *keyWindow;
- (BOOL)canOpenURL:(NSURL *)url;
- (BOOL)openURL:(NSURL *)url;
- (void)openURL:(NSURL *)url options:(NSDictionary<UIApplicationOpenExternalURLOptionsKey, id> *)options completionHandler:(void (^ _Nullable)(BOOL success))completion;

@property (nonatomic) NSInteger applicationIconBadgeNumber;
@property (nullable, nonatomic, copy) NSArray<UIApplicationShortcutItem *> *shortcutItems;

@property (nonatomic, readonly) NSTimeInterval backgroundTimeRemaining;
- (UIBackgroundTaskIdentifier)beginBackgroundTaskWithExpirationHandler:(void (^ _Nullable)(void))handler;
- (UIBackgroundTaskIdentifier)beginBackgroundTaskWithName:(nullable NSString *)name expirationHandler:(void (^ _Nullable)(void))handler;
- (void)endBackgroundTask:(UIBackgroundTaskIdentifier)identifier;
- (void)setMinimumBackgroundFetchInterval:(NSTimeInterval)interval;
@property (nonatomic, readonly) UIBackgroundRefreshStatus backgroundRefreshStatus;
@property (nonatomic, readonly, getter=isProtectedDataAvailable) BOOL protectedDataAvailable;

- (void)registerForRemoteNotifications;
- (void)unregisterForRemoteNotifications;
@property (nonatomic, readonly, getter=isRegisteredForRemoteNotifications) BOOL registeredForRemoteNotifications;
- (void)registerForRemoteNotificationTypes:(UIRemoteNotificationType)types;
- (UIRemoteNotificationType)enabledRemoteNotificationTypes;
- (void)registerUserNotificationSettings:(UIUserNotificationSettings *)settings;
@property (nullable, nonatomic, readonly) UIUserNotificationSettings *currentUserNotificationSettings;

- (void)beginReceivingRemoteControlEvents;
- (void)endReceivingRemoteControlEvents;

@property (nonatomic, readonly) BOOL supportsAlternateIcons;
@property (nullable, nonatomic, readonly) NSString *alternateIconName;
- (void)setAlternateIconName:(nullable NSString *)name completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;

@property (nonatomic, readonly) UIUserInterfaceLayoutDirection userInterfaceLayoutDirection;
@property (nonatomic, readonly) NSString *preferredContentSizeCategory;
@property (nonatomic) BOOL applicationSupportsShakeToEdit;


/* A Mac window has no status bar. */
@property (nonatomic) UIStatusBarStyle statusBarStyle;
@property (nonatomic, getter=isStatusBarHidden) BOOL statusBarHidden;
@property (nonatomic, readonly) CGRect statusBarFrame;
@property (nonatomic) UIInterfaceOrientation statusBarOrientation;
@property (nonatomic, readonly) NSTimeInterval statusBarOrientationAnimationDuration;
@property (nonatomic, getter=isNetworkActivityIndicatorVisible) BOOL networkActivityIndicatorVisible;
- (void)setStatusBarHidden:(BOOL)hidden withAnimation:(UIStatusBarAnimation)animation;
- (void)setStatusBarHidden:(BOOL)hidden animated:(BOOL)animated;
- (void)setStatusBarStyle:(UIStatusBarStyle)style animated:(BOOL)animated;
- (UIInterfaceOrientationMask)supportedInterfaceOrientationsForWindow:(nullable UIWindow *)window;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIAPPLICATIONSERVICES_H */
