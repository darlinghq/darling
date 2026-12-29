/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <UserNotificationsSettings/UserNotificationsSettings.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "UserNotificationsSettings.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
UNSETTINGS_EXPORT NSString *const UNNotificationSourceFilterDefault = @"UNNotificationSourceFilterDefault";
UNSETTINGS_EXPORT NSString *const UNNotificationSourceFilterEnabled = @"UNNotificationSourceFilterEnabled";
UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderAlphabetical = @"UNNotificationSourceSortOrderAlphabetical";
UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderDefault = @"UNNotificationSourceSortOrderDefault";
UNSETTINGS_EXPORT NSString *const UNNotificationSourceSortOrderWeeklyNotificationAverage = @"UNNotificationSourceSortOrderWeeklyNotificationAverage";
UNSETTINGS_EXPORT NSString *const UNUserNotificationSettingsServiceName = @"com.apple.usernotifications.usernotificationsettingsservice";
UNSETTINGS_EXPORT NSString *const _UNNotificationSourceFilterAll = @"_UNNotificationSourceFilterAll";
UNSETTINGS_EXPORT NSString *const _UNNotificationSourceFilterForwardingCapable = @"UNNotificationSourceFilterForwardingCapable";

/* GUESS: type, kind, and value unknown; placeholders match current version 1.0.0. */
UNSETTINGS_EXPORT const double UserNotificationsSettingsVersionNumber = 1.0;
UNSETTINGS_EXPORT const unsigned char UserNotificationsSettingsVersionString[] = "UserNotificationsSettings-1.0";

#define UNSETTINGS_FWD_CLASS(Cls) \
	UNSETTINGS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

UNSETTINGS_FWD_CLASS(UNMutableNotificationSystemSettings)
UNSETTINGS_FWD_CLASS(UNNotificationMuteAssertion)
UNSETTINGS_FWD_CLASS(UNNotificationSettingsCenter)

@implementation UNNotificationSettingsCenter (Darling)
+ (instancetype)currentNotificationSettingsCenter
{
	return DarlingStubSharedObject(self);
}
@end
UNSETTINGS_FWD_CLASS(UNNotificationSource)
UNSETTINGS_FWD_CLASS(UNNotificationSourceMuteAssertion)
UNSETTINGS_FWD_CLASS(UNNotificationSourceSettings)
UNSETTINGS_FWD_CLASS(UNNotificationSystemSettings)
UNSETTINGS_FWD_CLASS(UNNotificationThreadsMuteAssertion)
UNSETTINGS_FWD_CLASS(UNNotificationTopicSettings)
UNSETTINGS_FWD_CLASS(UNSystemPreferencesServiceConnection)
UNSETTINGS_FWD_CLASS(UNUserNotificationSettingsService)
UNSETTINGS_FWD_CLASS(UNUserNotificationSettingsServiceConnection)
