/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef USER_NOTIFICATIONS_SETTINGS_H
#define USER_NOTIFICATIONS_SETTINGS_H

#import <Foundation/Foundation.h>

#ifndef UNSETTINGS_EXPORT
#define UNSETTINGS_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
extern UNSETTINGS_EXPORT NSString *const UNNotificationSourceFilterDefault;
extern UNSETTINGS_EXPORT NSString *const UNNotificationSourceFilterEnabled;
extern UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderAlphabetical;
extern UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderDefault;
extern UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderWeeklyNotificationAverage;
extern UNSETTINGS_EXPORT NSString *const UNUserNotificationSettingsServiceName;
extern UNSETTINGS_EXPORT NSString *const _UNNotificationSourceFilterAll;
extern UNSETTINGS_EXPORT NSString *const _UNNotificationSourceFilterForwardingCapable;

/* GUESS: exact type, symbol kind, and value unknown; revisit if bound or called. */
extern UNSETTINGS_EXPORT const double UserNotificationsSettingsVersionNumber;
extern UNSETTINGS_EXPORT const unsigned char UserNotificationsSettingsVersionString[];

UNSETTINGS_EXPORT
@interface UNNotificationMuteAssertion : NSObject
@end

UNSETTINGS_EXPORT
@interface UNNotificationSourceMuteAssertion : UNNotificationMuteAssertion
@end

UNSETTINGS_EXPORT
@interface UNNotificationThreadsMuteAssertion : UNNotificationMuteAssertion
@end

UNSETTINGS_EXPORT
@interface UNNotificationSettingsCenter : NSObject
@end

@interface UNNotificationSettingsCenter (Darling)
+ (instancetype)currentNotificationSettingsCenter;
@end

UNSETTINGS_EXPORT
@interface UNNotificationSource : NSObject
@end

UNSETTINGS_EXPORT
@interface UNNotificationSourceSettings : NSObject
@end

UNSETTINGS_EXPORT
@interface UNNotificationSystemSettings : NSObject {
@protected
	/* GUESS: 12 8-byte slots match LP64 instanceSize 104 (8 + 12 * 8); exact types,
	   order, ownership, signedness, mutability, nullability, and access modifier unknown. */
	id _announcementCarPlaySetting;
	id _announcementHeadphonesSetting;
	id _announcementSetting;
	id _modifiedSettings;
	id _notificationListDisplayStyleSetting;
	id _prioritizationSetting;
	id _remoteNotificationsSetting;
	id _scheduledDeliverySetting;
	id _scheduledDeliveryShowNextSummarySetting;
	id _scheduledDeliveryTimes;
	id _showPreviewsSetting;
	id _summarizationSetting;
}
@end

UNSETTINGS_EXPORT
@interface UNMutableNotificationSystemSettings : UNNotificationSystemSettings
@end

UNSETTINGS_EXPORT
@interface UNNotificationTopicSettings : NSObject
@end

UNSETTINGS_EXPORT
@interface UNSystemPreferencesServiceConnection : NSObject
@end

UNSETTINGS_EXPORT
@interface UNUserNotificationSettingsService : NSObject
@end

UNSETTINGS_EXPORT
@interface UNUserNotificationSettingsServiceConnection : NSObject
@end

#endif
