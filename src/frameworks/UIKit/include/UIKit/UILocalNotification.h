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
#ifndef UIKIT_UILOCALNOTIFICATION_H
#define UIKIT_UILOCALNOTIFICATION_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIApplication.h>
#import <UIKit/UIApplicationServices.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

@class CLRegion;

UIKIT_EXTERN NSString *const UILocalNotificationDefaultSoundName;

@interface UILocalNotification : NSObject <NSCopying, NSCoding>
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property (nullable, nonatomic, copy) NSDate *fireDate;
@property (nullable, nonatomic, copy) NSTimeZone *timeZone;
@property (nonatomic) NSCalendarUnit repeatInterval;
@property (nullable, nonatomic, copy) NSCalendar *repeatCalendar;
@property (nullable, nonatomic, copy) CLRegion *region;
@property (nonatomic) BOOL regionTriggersOnce;
@property (nullable, nonatomic, copy) NSString *alertBody;
@property (nonatomic) BOOL hasAction;
@property (nullable, nonatomic, copy) NSString *alertAction;
@property (nullable, nonatomic, copy) NSString *alertLaunchImage;
@property (nullable, nonatomic, copy) NSString *alertTitle;
@property (nullable, nonatomic, copy) NSString *soundName;
@property (nonatomic) NSInteger applicationIconBadgeNumber;
@property (nullable, nonatomic, copy) NSDictionary *userInfo;
@property (nullable, nonatomic, copy) NSString *category;
@end

@interface UIApplication (UILocalNotifications)
- (void)presentLocalNotificationNow:(UILocalNotification *)notification;
- (void)scheduleLocalNotification:(UILocalNotification *)notification;
- (void)cancelLocalNotification:(UILocalNotification *)notification;
- (void)cancelAllLocalNotifications;
@property (nullable, nonatomic, copy) NSArray<UILocalNotification *> *scheduledLocalNotifications;
@end

typedef NSString *UIApplicationExtensionPointIdentifier NS_TYPED_ENUM;
UIKIT_EXTERN UIApplicationExtensionPointIdentifier const UIApplicationKeyboardExtensionPointIdentifier;
UIKIT_EXTERN UIApplicationOpenExternalURLOptionsKey const UIApplicationOpenExternalURLOptionsEventAttributionKey;

@interface UIApplication (UIKitDeprecatedServices)
- (void)setNewsstandIconImage:(nullable UIImage *)image;
- (void)setStatusBarOrientation:(UIInterfaceOrientation)orientation animated:(BOOL)animated;
/* A Mac does not suspend a process: the handler never runs.  NO when the
 * timeout is below UIMinimumKeepAliveTimeout. */
- (BOOL)setKeepAliveTimeout:(NSTimeInterval)timeout handler:(void (^ _Nullable)(void))keepAliveHandler;
- (void)clearKeepAliveTimeout;
@property (nonatomic, getter=isProximitySensingEnabled) BOOL proximitySensingEnabled;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILOCALNOTIFICATION_H */
