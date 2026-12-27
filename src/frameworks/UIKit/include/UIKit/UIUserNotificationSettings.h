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
#ifndef UIKIT_UIUSERNOTIFICATIONSETTINGS_H
#define UIKIT_UIUSERNOTIFICATIONSETTINGS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSUInteger, UIUserNotificationType) {
	UIUserNotificationTypeNone    = 0,
	UIUserNotificationTypeBadge   = 1 << 0,
	UIUserNotificationTypeSound   = 1 << 1,
	UIUserNotificationTypeAlert   = 1 << 2,
};

typedef NS_OPTIONS(NSUInteger, UIRemoteNotificationType) {
	UIRemoteNotificationTypeNone    = 0,
	UIRemoteNotificationTypeBadge   = 1 << 0,
	UIRemoteNotificationTypeSound   = 1 << 1,
	UIRemoteNotificationTypeAlert   = 1 << 2,
	UIRemoteNotificationTypeNewsstandContentAvailability = 1 << 3,
};

/* Deprecated since iOS 10 in favour of the User Notifications framework. */
@interface UIUserNotificationSettings : NSObject
+ (instancetype)settingsForTypes:(UIUserNotificationType)types categories:(nullable NSSet *)categories;
@property (nonatomic, readonly) UIUserNotificationType types;
@property (nullable, nonatomic, readonly, copy) NSSet *categories;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIUSERNOTIFICATIONSETTINGS_H */
