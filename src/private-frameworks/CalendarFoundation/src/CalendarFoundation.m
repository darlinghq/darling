/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarFoundation/CalendarFoundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALENDARFOUNDATION_EXPORT NSString * const CALAMPMFormat = @"CALAMPMFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDateFormat = @"CALAbbrevDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDateWithoutYearFormat = @"CALAbbrevDateWithoutYearFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDayOfWeekFormat = @"CALAbbrevDayOfWeekFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDayOfWeekWithAbbrevDateFormat = @"CALAbbrevDayOfWeekWithAbbrevDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDayOfWeekWithDayOfMonthFormat = @"CALAbbrevDayOfWeekWithDayOfMonthFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDayOfWeekWithFullDateFormat = @"CALAbbrevDayOfWeekWithFullDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevDayOfWeekWithFullDateWithoutYearFormat = @"CALAbbrevDayOfWeekWithFullDateWithoutYearFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevMonthFormat = @"CALAbbrevMonthFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALAbbrevMonthWithDay = @"CALAbbrevMonthWithDay";
CALENDARFOUNDATION_EXPORT NSString * const CALDayOfMonthFormat = @"CALDayOfMonthFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALDefaultAllDayAlarmOffset = @"DefaultAllDayAlarmOffset";
CALENDARFOUNDATION_EXPORT NSString * const CALDefaultFirstDayOfWeek = @"first day of week";
CALENDARFOUNDATION_EXPORT NSString * const CALDefaultTimedAlarmOffset = @"DefaultTimedAlarmOffset";
CALENDARFOUNDATION_EXPORT NSString * const CALEnableHardPocketsKey = @"HardPocketEnabled";
CALENDARFOUNDATION_EXPORT NSString * const CALEnabledInspectorPocketsKey = @"InspectorPocketsEnabled";
CALENDARFOUNDATION_EXPORT NSString * const CALFullDateAndTimeFormat = @"CALFullDateAndTimeFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullDateFormat = @"CALFullDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullDateWithoutYearFormat = @"CALFullDateWithoutYearFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullDayOfWeekFormat = @"CALFullDayOfWeekFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullMonthFormat = @"CALFullMonthFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullMonthWithDay = @"CALFullMonthWithDay";
CALENDARFOUNDATION_EXPORT NSString * const CALFullTimeFormat = @"CALFullTimeFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullYearFormat = @"CALFullYearFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALFullYearMonth = @"CALFullYearMonth";
CALENDARFOUNDATION_EXPORT NSString * const CALHourFormat = @"CALHourFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALHourMinutesWithoutAMPMFormat = @"CALHourMinutesWithoutAMPMFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALHourWithoutAMPMFormat = @"CALHourWithoutAMPMFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALLongDateFormat = @"CALLongDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALLongDayOfWeekAbbrevDateWithoutYearFormat = @"CALLongDayOfWeekAbbrevDateWithoutYearFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALLongDayOfWeekWithDayOfMonthFormat = @"CALLongDayOfWeekWithDayOfMonthFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefAddHolidayCalendar = @"add holiday calendar";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefCrashImmediatelyUponException = @"CALPrefCrashImmediatelyUponException";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefDefaultAlarmsEnabled = @"Add default alarms";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefDisplayBirthdaysCalendar = @"display birthdays calendar";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefLastTruthFileMigrationVersion = @"CALPrefLastTruthFileMigrationVersion";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefOverlayCalendarIdentifier = @"CALPrefOverlayCalendarIdentifier";
CALENDARFOUNDATION_EXPORT NSString * const CALPreferences_overlayCalendarChangedNotification = @"CALPreferences_overlayCalendarChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CALPrefiCalVersionKey = @"iCal version";
CALENDARFOUNDATION_EXPORT NSString * const CALShortDateAndTimeFormat = @"CALShortDateAndTimeFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALShortDateFormat = @"CALShortDateFormat";
CALENDARFOUNDATION_EXPORT NSString * const CALShortMonthWithDay = @"CALShortMonthWithDay";
CALENDARFOUNDATION_EXPORT NSString * const CALShortTimeFormat = @"CALShortTimeFormat";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountActiveChangedKey = @"active";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountAuthenticatedChangedKey = @"authenticated";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountChangedNotification = @"CalAccountChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountCreationDateChangedKey = @"creationDate";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountCredentialChangedKey = @"credential";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountDescriptionChangedKey = @"accountDescription";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountEnabledDataclassesChangedKey = @"enabledDataclasses";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountIdentifierChangedKey = @"identifier";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountIdentifierKey = @"CalAccountIdentifierKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountOwningBundleIDChangedKey = @"owningBundleID";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountParentAccountIdentifierChangedKey = @"parentAccountIdentifier";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace = @"CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVCollectionSetName = @"kCalDAVCollectionSetName";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace = @"CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVPrincipalIsManuallyConfigured = @"kCalDAVPrincipalIsManuallyConfigured";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVPrincipalPath = @"PrincipalPath";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVSkipCredentialVerification = @"CalAccountPropertyCalDAVSkipCredentialVerification";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVSyncHasTakenPlace = @"CalAccountPropertyCalDAVSyncHasTakenPlace";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVUseKerberos = @"kCalDAVUseKerberos";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyCalDAVWebServicesRecordGUID = @"kCalDAVWebServicesRecordGUID";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyDelegatePrincipalIsWriteable = @"kCalDAVDelegatePrincipalIsWriteableKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyDelegatePrincipalTitle = @"kCalDAVDelegatePrincipalTitleKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyExchangeUseExternalURL = @"CalAccountPropertyExchangeUseExternalURL";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyMainPrincipalUID = @"kCalDAVMainPrincipalUIDKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyPrincipalIsDelegate = @"kCalDAVPrincipalIsDelegate";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyPrincipals = @"kCalDAVPrincipalsKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyPushDisabled = @"kCalDAVPushDisabled";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountPropertyRefreshInterval = @"kCalDAVRefreshIntervalKey";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountProvisionedDataclassesChangedKey = @"provisionedDataclasses";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountSupportsAuthenticationChangedKey = @"supportsAuthentication";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountTypeChangedKey = @"accountType";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountUsernameChangedKey = @"username";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountVisibleChangedKey = @"visible";
CALENDARFOUNDATION_EXPORT NSString * const CalAccountsCredentialsChanged = @"CalAccountsCredentialsChanged";
CALENDARFOUNDATION_EXPORT NSString * const CalBlockListCacheUpdatedNotification = @"CalBlockListCacheUpdatedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalBlockListUpdatedEmailsKey = @"emails";
CALENDARFOUNDATION_EXPORT NSString * const CalBlockListUpdatedPhonesKey = @"phones";
CALENDARFOUNDATION_EXPORT NSString * const CalChronometryTodayChangedNotification = @"CalChronometryTodayChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalContactsProviderHistoryToken = @"CalContactsProviderHistoryToken";
CALENDARFOUNDATION_EXPORT NSString * const CalDAVQueueOperationEndedNotification = @"CalDAVQueueOperationEndedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalDAVSessionDebugFailedOperationsKey = @"CalDAVSessionDebugFailedOperations";
CALENDARFOUNDATION_EXPORT NSString * const CalDAVSessionDebugOperationsKey = @"CalDAVSessionDebugOperations";
CALENDARFOUNDATION_EXPORT NSString * const CalDAVSessionDebugQueueStoppedKey = @"CalDAVSessionDebugQueueStopped";
CALENDARFOUNDATION_EXPORT NSString * const CalDAVSessionErrorNotification = @"CalDAVQueueOperationErrorNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalExchangeErrorDomain = @"CalExchangeErrorDomain";
CALENDARFOUNDATION_EXPORT NSString * const CalExchangeQueueOperationEndedNotification = @"CalExchangeQueueOperationEndedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalExchangeSessionDebugOfflineKey = @"CalExchangeSessionDebugOffline";
CALENDARFOUNDATION_EXPORT NSString * const CalExchangeSessionDebugOperationsKey = @"CalExchangeSessionDebugOperations";
CALENDARFOUNDATION_EXPORT NSString * const CalExchangeSessionErrorNotification = @"CalExchangeSessionErrorNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalFoundationPreferencesNotification_DefaultEventDuration = @"com.apple.mobilecal.preference.notification.defaultEventDuration";
CALENDARFOUNDATION_EXPORT NSString * const CalGregorianGMTCalendarKey = @"CalGregorianGMTCalendarKey";
CALENDARFOUNDATION_EXPORT NSString * const CalHolidayAccountEnabledChanged = @"CalHolidayAccountEnabledChanged";
CALENDARFOUNDATION_EXPORT NSString * const CalLocationAuthorizationBundleIdentifierKey = @"CalLocationAuthorizationBundleIdentifierKey";
CALENDARFOUNDATION_EXPORT NSString * const CalLocationAuthorizationBundleKey = @"CalLocationAuthorizationBundleKey";
CALENDARFOUNDATION_EXPORT NSString * const CalLocationAuthorizationChangedNotification = @"CalLocationAuthorizationChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalLocationErrorDomain = @"CalLocationErrorDomain";
CALENDARFOUNDATION_EXPORT NSString * const CalLocationPredictionErrorDomain = @"CalLocationPredictionErrorDomain";
CALENDARFOUNDATION_EXPORT NSString * const CalMeCardChangedNotification = @"CalMeCardChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalOAuth2Type = @"oauth2";
CALENDARFOUNDATION_EXPORT NSString * const CalOAuthType = @"oauth";
CALENDARFOUNDATION_EXPORT NSString * const CalRouteType_Bicycle = @"BICYCLE";
CALENDARFOUNDATION_EXPORT NSString * const CalRouteType_Driving = @"CAR";
CALENDARFOUNDATION_EXPORT NSString * const CalRouteType_Transit = @"TRANSIT";
CALENDARFOUNDATION_EXPORT NSString * const CalRouteType_Walking = @"WALKING";
CALENDARFOUNDATION_EXPORT NSString * const CalSessionDebugErrorKey = @"CalSessionDebugError";
CALENDARFOUNDATION_EXPORT NSString * const CalSessionDebugIntervalKey = @"CalSessionDebugInterval";
CALENDARFOUNDATION_EXPORT NSString * const CalSessionDebugStatusKey = @"CalSessionDebugStatus";
CALENDARFOUNDATION_EXPORT NSString * const CalSubscriptionSessionErrorNotification = @"CalSubscriptionErrorNotification";
CALENDARFOUNDATION_EXPORT NSString * const CalendarAgentOSXBundleID = @"com.apple.CalendarAgent";
CALENDARFOUNDATION_EXPORT NSString * const CalendarOSXBundleID = @"com.apple.iCal";
CALENDARFOUNDATION_EXPORT NSString * const QueueChangedNotification = @"QueueChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const QueueStartedNotification = @"QueueStartedNotification";
CALENDARFOUNDATION_EXPORT NSString * const QueueStoppedNotification = @"QueueStoppedNotification";
CALENDARFOUNDATION_EXPORT NSString * const RemindersOSXBundleID = @"com.apple.reminders";
CALENDARFOUNDATION_EXPORT NSString * const URLForNoMail = @"invalid:nomail";
CALENDARFOUNDATION_EXPORT NSString * const URLForNoTel = @"invalid:notel";
CALENDARFOUNDATION_EXPORT NSString * const URLSchemeEmailAddress = @"mailto";
CALENDARFOUNDATION_EXPORT NSString * const URLSchemePhoneNumber = @"tel";
CALENDARFOUNDATION_EXPORT NSString * const iCalInvitationNotificationsDisabledKey = @"Disable invitation alerts";
CALENDARFOUNDATION_EXPORT NSString * const iCalSharedCalendarNotificationsDisabledKey = @"Disable shared calendar alerts";
CALENDARFOUNDATION_EXPORT NSString * const kCalAttachmentContainerName = @"Attachments";
CALENDARFOUNDATION_EXPORT NSString * const kCalBirthdayDefaultAlarmChangedNote = @"kCalBirthdayDefaultAlarmChangedNote";
CALENDARFOUNDATION_EXPORT NSString * const kCalCalendarBundleIdentifier = @"com.apple.iCal";
CALENDARFOUNDATION_EXPORT NSString * const kCalCalendarDatabaseFileName = @"Calendar.sqlitedb";
CALENDARFOUNDATION_EXPORT NSString * const kCalCalendarGroupContainerIdentifier = @"group.com.apple.calendar";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVCalendarConstraints = @"CalDAVCalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVCalendarConstraintsNoComments = @"CalDAVCalendarConstraintsNoComments";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVCalendarConstraintsNoSchedule = @"CalDAVCalendarConstraintsNoSchedule";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVCalendarConstraintsNoScheduleNoComments = @"CalDAVCalendarConstraintsNoScheduleNoComments";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVMainPrincipalUID = @"CalDAVMainPrincipalUID";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVMobileAccountIsDelegate = @"CalDAVMobileAccountIsDelegate";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVPrincipalsKey = @"CalDAVPrincipals";
CALENDARFOUNDATION_EXPORT NSString * const kCalDAVSubscribedCalendars = @"SubscribedCalendars";
CALENDARFOUNDATION_EXPORT NSString * const kCalMockCalendarDataContainerDirectoryName = @"CalendarDataContainer";
CALENDARFOUNDATION_EXPORT NSString * const kCalReminderMigrationAuthor = @"CalReminderMigration";
CALENDARFOUNDATION_EXPORT NSString * const kCalSignificantTimeChangeNotification = @"SignificantTimeChangeNotification";
CALENDARFOUNDATION_EXPORT NSString * const kCalSystemTimeZoneKey = @"CalSystemTimeZoneKey";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZoneChangedNotification = @"CalTimeZoneChangedNotification";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZoneCityArrayPrefKey = @"TimeZoneCityArray";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZoneKey = @"CalTimeZoneKey";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZonePrefAutoKey = @"ViewedTimeZoneAutomatic";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZonePrefChosenKey = @"ViewedTimeZoneChosen";
CALENDARFOUNDATION_EXPORT NSString * const kCalTimeZonePrefKey = @"ViewedTimeZone";
CALENDARFOUNDATION_EXPORT NSString * const kCompactMonthEventIntegerBased = @"kCompactMonthEventIntegerBased";
CALENDARFOUNDATION_EXPORT NSString * const kCompactMonthEventUseAllSpace = @"kCompactMonthEventUseAllSpace";
CALENDARFOUNDATION_EXPORT NSString * const kCompactMonthShowEventsSummaryDividers = @"kCompactMonthShowEventsSummaryDividers";
CALENDARFOUNDATION_EXPORT NSString * const kCompactMonthSortSummaryWithTime = @"kCompactMonthSortSummaryWithTime";
CALENDARFOUNDATION_EXPORT NSString * const kDAAccountHostKey = @"DAAccountHost";
CALENDARFOUNDATION_EXPORT NSString * const kDAAccountIgnoreAuthenticatedProperty = @"DAAccountIgnoreAuthenticatedProperty";
CALENDARFOUNDATION_EXPORT NSString * const kDAAccountUseSSLKey = @"DAAccountUseSSL";
CALENDARFOUNDATION_EXPORT NSString * const kEAS12CalendarConstraints = @"EAS12CalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kEAS14CalendarConstraints = @"EAS14CalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kEAS161CalendarConstraints = @"EAS161CalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kEAS16CalendarConstraints = @"EAS16CalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kEAS25CalendarConstraints = @"EAS25CalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kEKEventSuggestedEventIsEligibleForNotification = @"EKEventSuggestedEventIsEligibleForNotification";
CALENDARFOUNDATION_EXPORT NSString * const kEKEventSuggestedEventSavedFromSyncKey = @"EKEventSuggestedEventSavedFromSyncKey";
CALENDARFOUNDATION_EXPORT NSString * const kEventEditorStyle = @"kEventEditorStyle";
CALENDARFOUNDATION_EXPORT NSString * const kEventInspectorStyle = @"kEventInspectorStyle";
CALENDARFOUNDATION_EXPORT NSString * const kExchangeMainPrincipalKey = @"kCalDAVMainPrincipalUIDKey";
CALENDARFOUNDATION_EXPORT NSString * const kExchangePrincipalIsDelegateKey = @"Delegate";
CALENDARFOUNDATION_EXPORT NSString * const kExchangePrincipalMailboxKey = @"Mailbox";
CALENDARFOUNDATION_EXPORT NSString * const kExchangePrincipalNameKey = @"ACPropertyFullName";
CALENDARFOUNDATION_EXPORT NSString * const kExchangePrincipalTitleKey = @"kCalDAVDelegatePrincipalTitleKey";
CALENDARFOUNDATION_EXPORT NSString * const kExchangePrincipalsKey = @"kCalDAVPrincipalsKey";
CALENDARFOUNDATION_EXPORT NSString * const kFutureLimitedCalDAVCalendarConstraints = @"FutureLimitedCalDAVCalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kFutureLimitedCalDAVCalendarConstraintsNoComments = @"FutureLimitedCalDAVCalendarConstraintsNoComments";
CALENDARFOUNDATION_EXPORT NSString * const kFutureLimitedCalDAVCalendarConstraintsNoSchedule = @"FutureLimitedCalDAVCalendarConstraintsNoSchedule";
CALENDARFOUNDATION_EXPORT NSString * const kFutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments = @"FutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAPSEnv = @"APSEnv";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAPSSubscriptionURL = @"APSSubscriptionURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAPSTopic = @"APSTopic";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountCalendarHomeURL = @"CalendarHomeURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountDropBoxURL = @"DropBoxURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountInboxCTag = @"InboxCTag";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountInboxURL = @"InboxURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountNotificationCollectionCTag = @"NotificationCollectionCTag";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountNotificationCollectionURL = @"NotificationCollectionURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVAccountOutboxURL = @"OutboxURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVCalendarHomePushKey = @"CalendarHomePushKey";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVCanCreateCalendars = @"CanCreateCalendars";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVDefaultCalendarURL = @"DefaultCalendarURL";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVFullName = @"FullName";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVIsDelegate = @"Delegate";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVIsEnabled = @"Enabled";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVIsExpandPropertyReportSupported = @"ExpandPropertyReportSupported";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVIsWritable = @"Writable";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVNotificationsURLString = @"NotificationsURLString";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVPreferredCalendarUserAddresses = @"PreferredCalendarUserAddresses";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVPreferredCalendarUserAddressesPerCalendar = @"PreferredCalendarUserAddressesPerCalendar";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVPrincipalPath = @"PrincipalPath";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVPrincipalUID = @"UID";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVPushTransports = @"PushTransports";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVQuotaFreeBytes = @"QuotaFreeBytes";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVSupportedCalendarComponentSets = @"SupportedCalendarComponentSets";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVSupportsCalendarUserSearch = @"SupportsCalendarUserSearch";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVSupportsFreebusy = @"SupportsFreebusy";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVSupportsPush = @"SupportsPush";
CALENDARFOUNDATION_EXPORT NSString * const kMobileCalDAVSupportsSyncToken = @"SupportsSyncToken";
CALENDARFOUNDATION_EXPORT NSString * const kPreferenceDomain = @"com.apple.iCal";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalAutomaticallyPublishChangesKey = @"AutomaticallyPublishChanges";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalCalendarNameKey = @"CalendarName";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalFilterAlarmsKey = @"FilterAlarms";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalFilterAttachmentsKey = @"FilterAttachments";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalFilterAttendeesKey = @"FilterAttendees";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalFilterTitleAndNotesKey = @"FilterTitleAndNotes";
CALENDARFOUNDATION_EXPORT NSString * const kPubCalPublishedLocalCalendarUUIDKey = @"LocalCalendarUUID";
CALENDARFOUNDATION_EXPORT NSString * const kREMAppBundleIdentifier = @"com.apple.reminders";
CALENDARFOUNDATION_EXPORT NSString * const kReminderColorProviderIdentifier = @"com.apple.reminders";
CALENDARFOUNDATION_EXPORT NSString * const kSourceIdUniqueIdEventIdentifierSeparator = @":";
CALENDARFOUNDATION_EXPORT NSString * const kSpotlightBundleID = @"com.apple.CalendarUI";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalCalDAVURLKey = @"SubCalCalDAVURL";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalCalendarConstraints = @"SubCalCalendarConstraints";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalFilterAlarmsKey = @"com.apple.ical.urlsubscribe.filteralarms";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalFilterAttachmentsKey = @"FilterAttachments";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalFilterTasksKey = @"com.apple.ical.urlsubscribe.filtertasks";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalInsecureConnectionApprovedKey = @"SubCalInsecureConnectionApproved";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalIsManagedByServerKey = @"isManagedByServer";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalRefreshIntervalKey = @"RefreshInterval";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalShouldRemoveAlarms = @"SubCalShouldRemoveAlarms";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalSubscriptionURLKey = @"subscription_url";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalTitleKey = @"title";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalURLSanitized = @"URLSanitized";
CALENDARFOUNDATION_EXPORT NSString * const kSubCalUseFTP = @"SubCalUseFTP";

@implementation NSDate (CalendarFoundation)
// GUESS: there is no way to set a simulated date, so this is the current date.
+ (NSDate *)CalSimulatedDateForNow { return [NSDate date]; }
@end

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define CALENDARFOUNDATION_STUB_FN(fn) CALENDARFOUNDATION_EXPORT void *fn(void) { return NULL; }
CALENDARFOUNDATION_STUB_FN(CALMajorVersionNumberFromVersion)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeAddGregorianUnits)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetAbsoluteTimeInCalTimeZone)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetAbsoluteTimeInTimeZone)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetDayOfWeek)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetDaysInMonth)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetDaysInYear)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetGregorianDate)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetGregorianDateForWeek)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetGregorianDateWithFallbackToDefaultTimeZone)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetTimeForStartOfDay)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetWeekOfYear)
CALENDARFOUNDATION_STUB_FN(CalAbsoluteTimeGetWeeksInYear)
CALENDARFOUNDATION_STUB_FN(CalAddStateCaptureBlock)
CALENDARFOUNDATION_STUB_FN(CalAnalyticsIsEventUsed)
CALENDARFOUNDATION_STUB_FN(CalAnalyticsSendEvent)
CALENDARFOUNDATION_STUB_FN(CalAnalyticsSendEventLazy)
CALENDARFOUNDATION_STUB_FN(CalAnalyticsTimeIntervalFromMachTimes)
CALENDARFOUNDATION_STUB_FN(CalAppNameForBundleID)
CALENDARFOUNDATION_STUB_FN(CalApproximateContinuousTime)
CALENDARFOUNDATION_STUB_FN(CalBooleanAsString)
CALENDARFOUNDATION_STUB_FN(CalCFTimeZoneCopyCalTimeZone)
CALENDARFOUNDATION_STUB_FN(CalCachedObjectForKeyWithCalculateBlock)
CALENDARFOUNDATION_STUB_FN(CalColorStringRepresentation)
CALENDARFOUNDATION_STUB_FN(CalColorsAreAlmostEqual)
CALENDARFOUNDATION_STUB_FN(CalContinuousIntervalToNSTimeInterval)
CALENDARFOUNDATION_STUB_FN(CalContinuousTime)
CALENDARFOUNDATION_STUB_FN(CalConvertNSIntegerToNSUInteger)
CALENDARFOUNDATION_STUB_FN(CalConvertNSUIntegerToNSInteger)
CALENDARFOUNDATION_STUB_FN(CalCopyCalendar)
CALENDARFOUNDATION_STUB_FN(CalCopyDefaultTimeZone)
CALENDARFOUNDATION_STUB_FN(CalCopyDefaultTimeZoneSetting)
CALENDARFOUNDATION_STUB_FN(CalCopySystemTimeZone)
CALENDARFOUNDATION_STUB_FN(CalCopyTimeZone)
CALENDARFOUNDATION_STUB_FN(CalDateTimeGetAbsoluteTime)
CALENDARFOUNDATION_STUB_FN(CalDateTimeGetGregorianDate)
CALENDARFOUNDATION_STUB_FN(CalDateTimeRelease)
CALENDARFOUNDATION_STUB_FN(CalDateTimeSetTimeZone)
CALENDARFOUNDATION_STUB_FN(CalDefaultTimeZoneSettingIsAutomatic)
CALENDARFOUNDATION_STUB_FN(CalDefaultTimeZoneSettingIsImplicit)
CALENDARFOUNDATION_STUB_FN(CalDescriptionForCalVirtualConferenceSource)
CALENDARFOUNDATION_STUB_FN(CalDoNotCallThisInitializer)
CALENDARFOUNDATION_STUB_FN(CalFlagForProfilingEnd)
CALENDARFOUNDATION_STUB_FN(CalFlagForProfilingPoint)
CALENDARFOUNDATION_STUB_FN(CalFlagForProfilingStart)
CALENDARFOUNDATION_STUB_FN(CalGenerateRandomDispatchQueueName)
CALENDARFOUNDATION_STUB_FN(CalGetFloatingTimeZone)
CALENDARFOUNDATION_STUB_FN(CalGetRGBAFromString)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateAddDays)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateAddUnits)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateCopyDateTime)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateEqualToGregorianDate)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetAbsoluteTime)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetAbsoluteTimeWithFallbackToDefaultTimeZone)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetDayOfWeek)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetDaysInMonth)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetExtremities)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetGregorianDateForDay)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetGregorianDateForEndOfDay)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetGregorianDateForMonth)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetGregorianDateForYear)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateGetNull)
CALENDARFOUNDATION_STUB_FN(CalGregorianDateIsExtreme)
CALENDARFOUNDATION_STUB_FN(CalIsReminderBridgeEnabled)
CALENDARFOUNDATION_STUB_FN(CalMonotonicTime)
CALENDARFOUNDATION_STUB_FN(CalNSTimeIntervalToContinuousInterval)
CALENDARFOUNDATION_STUB_FN(CalPerfLogEnd)
CALENDARFOUNDATION_STUB_FN(CalPerfLogPoint)
CALENDARFOUNDATION_STUB_FN(CalPerfLogStart)
CALENDARFOUNDATION_STUB_FN(CalRedactURLString)
CALENDARFOUNDATION_STUB_FN(CalRoundDoubleToNearestMultiple)
CALENDARFOUNDATION_STUB_FN(CalRoundToNearestMultiple)
CALENDARFOUNDATION_STUB_FN(CalRoundWithSigFigs)
CALENDARFOUNDATION_STUB_FN(CalSetDefaultTimeZone)
CALENDARFOUNDATION_STUB_FN(CalSetForceReminderBridgeEnabled)
CALENDARFOUNDATION_STUB_FN(CalSetSystemTimeZone)
CALENDARFOUNDATION_STUB_FN(CalSubclassShouldImplement)
CALENDARFOUNDATION_STUB_FN(CalTemporaryDirectory)
CALENDARFOUNDATION_STUB_FN(CalTimeIntervalConvertToNanoSeconds)
CALENDARFOUNDATION_STUB_FN(CalTimeSetOverride)
CALENDARFOUNDATION_STUB_FN(CalTimeZoneCopyCFTimeZone)
CALENDARFOUNDATION_STUB_FN(CalUnimplemented)
CALENDARFOUNDATION_STUB_FN(CalUnsignedIntDiff)
CALENDARFOUNDATION_STUB_FN(CalXPCErrorTypeAsString)
CALENDARFOUNDATION_STUB_FN(CalendarFoundationPerformBlockOnSharedContactStore)
CALENDARFOUNDATION_STUB_FN(CurrentLocaleExpectsMultipleFamilyNames)
CALENDARFOUNDATION_STUB_FN(CurrentLocaleExpectsSurnameFirst)
CALENDARFOUNDATION_STUB_FN(DisplayNameStringForIdentityWithProperties)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeAddGregorianDuration)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeAddGregorianUnits)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetAbsoluteTimeInTimeZone)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetDayOfWeek)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetDayOfYear)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetDifferenceAsGregorianUnits)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetGregorianDate)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetGregorianDateForWeekStart)
CALENDARFOUNDATION_STUB_FN(EKAbsoluteTimeGetWeekOfYear)
CALENDARFOUNDATION_STUB_FN(EKAddGregorianUnits)
CALENDARFOUNDATION_STUB_FN(EKCachedTimeZoneWithName)
CALENDARFOUNDATION_STUB_FN(EKDateComponentsGetDate)
CALENDARFOUNDATION_STUB_FN(EKDateGetDateComponents)
CALENDARFOUNDATION_STUB_FN(EKGetApexDefaultCalendarColors)
CALENDARFOUNDATION_STUB_FN(EKGetBrightonCalendarColors)
CALENDARFOUNDATION_STUB_FN(EKGetDefaultCalendarColors)
CALENDARFOUNDATION_STUB_FN(EKGetFacebookCalendarColor)
CALENDARFOUNDATION_STUB_FN(EKGetSnowLeopardDefaultCalendarColors)
CALENDARFOUNDATION_STUB_FN(EKGetWildcatDefaultCalendarColors)
CALENDARFOUNDATION_STUB_FN(EKGregorianComponentsGetAbsoluteTime)
CALENDARFOUNDATION_STUB_FN(EKGregorianDateGetAbsoluteTime)
CALENDARFOUNDATION_STUB_FN(EKGregorianDateGetAbsoluteTimeWithCFTimeZone)
CALENDARFOUNDATION_STUB_FN(EKSymbolicColorToRGBMapping)
CALENDARFOUNDATION_STUB_FN(EKWeakLinkClass)
CALENDARFOUNDATION_STUB_FN(EKWeakLinkStringConstant)
CALENDARFOUNDATION_STUB_FN(EKWeakLinkSymbol)
CALENDARFOUNDATION_STUB_FN(GetStaticAutoUpdatingCurrentLocale)
CALENDARFOUNDATION_STUB_FN(NSDateFromICSValueInTimeZone)
CALENDARFOUNDATION_STUB_FN(UnzipArchive)
CALENDARFOUNDATION_STUB_FN(_CalCompareDates)
CALENDARFOUNDATION_STUB_FN(_CalCopyTimeZone)
CALENDARFOUNDATION_STUB_FN(_CalTimeZoneForceUpdate)
CALENDARFOUNDATION_STUB_FN(_GetFormatAnd_d_FieldRangeFor_EEEd)
CALENDARFOUNDATION_STUB_FN(__CalSystemRootDirectory)
CALENDARFOUNDATION_STUB_FN(doURLsEmailsPhoneNumbersMatch)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_account_migration_failed)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_account_refresh_2)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_account_types)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_all_day_user_defined_height)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_calendaragent_memory_usage)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_deep_refresh_2)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_detached_with_bad_etag)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_groups_created_local_group)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_groups_has_local_group_with_data)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_navigation_swipe_lag)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_old_feature_usage)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_proactive_pseudoevent)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_proactive_pseudoevent_allday)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_proactive_pseudoevent_private)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_pseudo_event_deletions)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_pseudoeventconfirmations)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_put_failure)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_queue_got_stuck)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_reminders_scheme_usage)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_suggestions)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_disabled)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_event_disabled)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_hypothesis_display_value)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_notification_action)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_suggested_event)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_time_to_leave_travel_notification_display_value)
CALENDARFOUNDATION_STUB_FN(mt_log_calendar_traveltime)
CALENDARFOUNDATION_STUB_FN(mt_log_proactive_CalendarEventTTL_calendarEventTypes)
CALENDARFOUNDATION_STUB_FN(mt_log_ranked_list)
CALENDARFOUNDATION_STUB_FN(mt_log_reminder_app_used)
CALENDARFOUNDATION_STUB_FN(mt_log_reminder_creation_v2)
CALENDARFOUNDATION_STUB_FN(mt_log_reminders_connected_icloud_to_car)
CALENDARFOUNDATION_STUB_FN(mt_log_reminders_creation)
CALENDARFOUNDATION_STUB_FN(mt_log_reminders_geofence)
CALENDARFOUNDATION_STUB_FN(mt_log_reminders_notification_action)
CALENDARFOUNDATION_STUB_FN(mt_log_usage)
CALENDARFOUNDATION_STUB_FN(timezonesAreEquivalent)

// Results as seen in a guest probe.
CALENDARFOUNDATION_EXPORT BOOL CalEqualObjects(id a, id b) { return a == b || [a isEqual:b]; }
CALENDARFOUNDATION_EXPORT BOOL CalEqualStrings(NSString *a, NSString *b) { return a == b || [a isEqualToString:b]; }
CALENDARFOUNDATION_EXPORT NSString *CalGenerateUUID(void) { return [[NSUUID UUID] UUIDString]; }
CALENDARFOUNDATION_EXPORT NSString *CalGenerateQualifiedIdentifierWithClassAndSubdomain(Class cls, NSString *subdomain)
{
	// GUESS: the first part is the main bundle's identifier. It was "(null)" in the probe, which had no bundle.
	NSString *s = [NSString stringWithFormat:@"%@.%@", [[NSBundle mainBundle] bundleIdentifier], NSStringFromClass(cls)];
	return [subdomain length] ? [s stringByAppendingFormat:@".%@", subdomain] : s;
}
#undef CALENDARFOUNDATION_STUB_FN

// A run showed that this is called. GUESS: it returns an integer major version; zero is what an unset preference reads as.
CALENDARFOUNDATION_EXPORT NSInteger CALPreferenceMajorVersion(void) { return 0; }

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CALENDARFOUNDATION_EXPORT const void *CALPreferenceMajorVersion_WeekStartMigration = NULL;
CALENDARFOUNDATION_EXPORT const void *CALWIDGET_MAX_DAYS_PER_ENTRY = NULL;
CALENDARFOUNDATION_EXPORT const double CalTimeInterval_OneDayInSeconds = 86400.0;
CALENDARFOUNDATION_EXPORT const double CalTimeInterval_OneHourInSeconds = 3600.0;
CALENDARFOUNDATION_EXPORT const double CalTimeInterval_OneMinuteInSeconds = 60.0;
CALENDARFOUNDATION_EXPORT const double CalTimeInterval_OneWeekInSeconds = 604800.0;
CALENDARFOUNDATION_EXPORT const char *const kAlarmStream = "com.apple.alarm";
CALENDARFOUNDATION_EXPORT const char *const kAlarmStreamDateKey = "Date";
CALENDARFOUNDATION_EXPORT const unsigned char kCalDateDistantFuture[32] = {0};
CALENDARFOUNDATION_EXPORT const unsigned char kCalDateDistantPast[32] = {0};
CALENDARFOUNDATION_EXPORT const unsigned char kCalDateInvalid[32] = {0};
CALENDARFOUNDATION_EXPORT const char *const kCalDayStrings[8] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"}; // GUESS: all but the first
CALENDARFOUNDATION_EXPORT const unsigned char kCalRecurrenceByDayItemArrayCallbacks[64] = {0};
CALENDARFOUNDATION_EXPORT const void *kCalTimeSensitiveIntervalForFocus = NULL;

static inline void CalendarFoundationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARFOUNDATION_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarFoundationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarFoundationForwardInvocation(self, inv); }
#define CALENDARFOUNDATION_FWD_CLASS(Cls) \
	CALENDARFOUNDATION_EXPORT @implementation Cls \
	CALENDARFOUNDATION_FWD_METHODS \
	@end

CALENDARFOUNDATION_FWD_CLASS(CalABCReporter)
CALENDARFOUNDATION_FWD_CLASS(CalAccountErrorSeverity)
CALENDARFOUNDATION_FWD_CLASS(CalAccountUtils)
CALENDARFOUNDATION_FWD_CLASS(CalAccountsProvider)
CALENDARFOUNDATION_FWD_CLASS(CalAccumulatingQueue)
CALENDARFOUNDATION_FWD_CLASS(CalAppleConferenceFormat)
CALENDARFOUNDATION_FWD_CLASS(CalAsyncBlockQueue)
CALENDARFOUNDATION_FWD_CLASS(CalAttachmentUtils)
CALENDARFOUNDATION_FWD_CLASS(CalBlockListWrapper)
CALENDARFOUNDATION_FWD_CLASS(CalCFPreferencesStore)
CALENDARFOUNDATION_FWD_CLASS(CalCalendarConstraints)
CALENDARFOUNDATION_FWD_CLASS(CalCancelableDispatchBlock)
CALENDARFOUNDATION_FWD_CLASS(CalCancelablePerformSelector)
CALENDARFOUNDATION_FWD_CLASS(CalCancelableRunLoopPerformBlock)
CALENDARFOUNDATION_FWD_CLASS(CalCancellableSearch)
CALENDARFOUNDATION_FWD_CLASS(CalCancellationTokenSource)
CALENDARFOUNDATION_FWD_CLASS(CalChangeHistoryCollector)
// GUESS: returns the autoupdating current calendar; no active-calendar override state is tracked.
CALENDARFOUNDATION_EXPORT @implementation CalChronometry
+ (NSCalendar *)activeCalendar { return [NSCalendar autoupdatingCurrentCalendar]; }
- (NSCalendar *)activeCalendar { return [[self class] activeCalendar]; }

CALENDARFOUNDATION_FWD_METHODS
@end
CALENDARFOUNDATION_FWD_CLASS(CalCompatibility)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceDeserializationResult)
CALENDARFOUNDATION_FWD_CLASS(CalConferencePersistence)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceURLDetector)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceUtilities)
CALENDARFOUNDATION_FWD_CLASS(CalContactsProvider)
CALENDARFOUNDATION_FWD_CLASS(CalCrashReporter)
CALENDARFOUNDATION_FWD_CLASS(CalDarwinNotificationListener)
// GUESS: class and instance methods, here and in CalWellKnownPaths; the stub log showed only the class name.
@implementation CalDateLocalization
+ (BOOL)uses24HourTime
{
	NSString *hour = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:[NSLocale currentLocale]];
	return [hour rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"Hk"]].length != 0;
}
- (BOOL)uses24HourTime { return [[self class] uses24HourTime]; }

CALENDARFOUNDATION_FWD_METHODS
@end
@implementation CalDateRange
@synthesize startDate = _startDate, endDate = _endDate;

+ (instancetype)rangeWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate
{
	return [[[self alloc] initWithStartDate:startDate endDate:endDate] autorelease];
}
- (instancetype)initWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate
{
	if ((self = [super init])) {
		_startDate = [startDate copy];
		_endDate = [endDate copy];
	}
	return self;
}
- (instancetype)initWithStartDate:(NSDate *)startDate duration:(NSTimeInterval)duration
{
	return [self initWithStartDate:startDate endDate:[startDate dateByAddingTimeInterval:duration]];
}
- (void)dealloc { [_startDate release]; [_endDate release]; [super dealloc]; }
- (NSTimeInterval)duration { return _startDate && _endDate ? [_endDate timeIntervalSinceDate:_startDate] : 0; }
- (BOOL)containsDate:(NSDate *)date
{
	return _startDate && _endDate && [date compare:_startDate] != NSOrderedAscending && [date compare:_endDate] == NSOrderedAscending;
}
- (BOOL)isEqual:(id)other
{
	if (other == self) return YES;
	if (![other isKindOfClass:[CalDateRange class]]) return NO;
	NSDate *start = [other startDate], *end = [other endDate];
	return (start == _startDate || [start isEqual:_startDate]) && (end == _endDate || [end isEqual:_endDate]);
}
- (NSUInteger)hash { return [_startDate hash] ^ [_endDate hash] << 1; }
- (NSString *)description { return [NSString stringWithFormat:@"%@ - %@", _startDate, _endDate]; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
+ (BOOL)supportsSecureCoding { return YES; }
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_startDate forKey:@"startDate"];
	[coder encodeObject:_endDate forKey:@"endDate"];
}
- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithStartDate:[coder decodeObjectOfClass:[NSDate class] forKey:@"startDate"]
		endDate:[coder decodeObjectOfClass:[NSDate class] forKey:@"endDate"]];
}

CALENDARFOUNDATION_FWD_METHODS
@end
CALENDARFOUNDATION_FWD_CLASS(CalDefaultDictionary)
CALENDARFOUNDATION_FWD_CLASS(CalDefaults)
CALENDARFOUNDATION_FWD_CLASS(CalDescriptionBuilder)
CALENDARFOUNDATION_FWD_CLASS(CalDeviceLockObserver)
CALENDARFOUNDATION_FWD_CLASS(CalDisjointDateRange)
CALENDARFOUNDATION_FWD_CLASS(CalDispatchQueueAsyncBlockPerformer)
CALENDARFOUNDATION_FWD_CLASS(CalDistributedNotificationCenter)
CALENDARFOUNDATION_FWD_CLASS(CalDistributedNotificationHandler)
CALENDARFOUNDATION_FWD_CLASS(CalEmailProvider)
CALENDARFOUNDATION_FWD_CLASS(CalEntitlementsVerifier)
CALENDARFOUNDATION_FWD_CLASS(CalFileSensor)
CALENDARFOUNDATION_FWD_CLASS(CalFloatingDateHelper)
CALENDARFOUNDATION_FWD_CLASS(CalFoundationBundle)
CALENDARFOUNDATION_FWD_CLASS(CalFoundationLogSubsystem)
CALENDARFOUNDATION_FWD_CLASS(CalFoundationPreferences)
CALENDARFOUNDATION_FWD_CLASS(CalGeocoder)
CALENDARFOUNDATION_FWD_CLASS(CalGoogleConferenceFormat)
CALENDARFOUNDATION_FWD_CLASS(CalGrantedDelegate)
CALENDARFOUNDATION_FWD_CLASS(CalHolidayAccountUtils)
CALENDARFOUNDATION_FWD_CLASS(CalIdleTimer)
CALENDARFOUNDATION_FWD_CLASS(CalInMemoryBlockList)
CALENDARFOUNDATION_FWD_CLASS(CalLazyCreateUtils)
CALENDARFOUNDATION_FWD_CLASS(CalLimitingQueue)
CALENDARFOUNDATION_FWD_CLASS(CalLocalizedCalendarTitles)
CALENDARFOUNDATION_FWD_CLASS(CalLocation)
CALENDARFOUNDATION_FWD_CLASS(CalLocationAuthorization)
CALENDARFOUNDATION_FWD_CLASS(CalLocationAuthorizationStatus)
CALENDARFOUNDATION_FWD_CLASS(CalLocationBundle)
CALENDARFOUNDATION_FWD_CLASS(CalLocationManager)
CALENDARFOUNDATION_FWD_CLASS(CalLocationManagerDelegate)
CALENDARFOUNDATION_FWD_CLASS(CalLocationPrediction)
// GUESS: parameter type is NSTimeInterval and ignored; runs no memory-pressure monitor.
CALENDARFOUNDATION_EXPORT @implementation CalMemorySensor
- (instancetype)initWithMonitorInterval:(NSTimeInterval)interval
{
	(void)interval;
	return [super init];
}

CALENDARFOUNDATION_FWD_METHODS
@end
CALENDARFOUNDATION_FWD_CLASS(CalMessageTracer)
CALENDARFOUNDATION_FWD_CLASS(CalMockCalendarDataContainerInfo)
CALENDARFOUNDATION_FWD_CLASS(CalMockCalendarDataContainerProvider)
CALENDARFOUNDATION_FWD_CLASS(CalMockPreferenceStore)
CALENDARFOUNDATION_FWD_CLASS(CalNSDateProvider)
CALENDARFOUNDATION_FWD_CLASS(CalNWideQueue)
CALENDARFOUNDATION_FWD_CLASS(CalOpenFileURLWrapper)
CALENDARFOUNDATION_FWD_CLASS(CalPerformSelectorAsyncBlockPerformer)
CALENDARFOUNDATION_FWD_CLASS(CalPersonNameComponentsFormatter)
CALENDARFOUNDATION_FWD_CLASS(CalPersonaUtils)
CALENDARFOUNDATION_FWD_CLASS(CalPreferences)
CALENDARFOUNDATION_FWD_CLASS(CalProxyUtils)
CALENDARFOUNDATION_FWD_CLASS(CalRateLimitingQueue)
CALENDARFOUNDATION_FWD_CLASS(CalRecurrenceDayOfWeek)
CALENDARFOUNDATION_FWD_CLASS(CalRecurrenceGenerator)
CALENDARFOUNDATION_FWD_CLASS(CalRecurrenceRuleDescriptionGenerator)
CALENDARFOUNDATION_FWD_CLASS(CalRoute)
CALENDARFOUNDATION_FWD_CLASS(CalScriptSecurityPolicy)
CALENDARFOUNDATION_FWD_CLASS(CalSigTermCancellableTask)
CALENDARFOUNDATION_FWD_CLASS(CalSignalSensor)
CALENDARFOUNDATION_FWD_CLASS(CalSpotlightPendingSearch)
CALENDARFOUNDATION_FWD_CLASS(CalSpotlightQueryController)
CALENDARFOUNDATION_FWD_CLASS(CalSpotlightQueryResult)
CALENDARFOUNDATION_FWD_CLASS(CalStopwatch)
CALENDARFOUNDATION_FWD_CLASS(CalStructuredDataArchiver)
CALENDARFOUNDATION_FWD_CLASS(CalSubscribedCalendarAccountUtils)
CALENDARFOUNDATION_FWD_CLASS(CalSubscribedCalendarExternalRepresentation)
CALENDARFOUNDATION_FWD_CLASS(CalSuggestionsProvider)
CALENDARFOUNDATION_FWD_CLASS(CalSystemInformation)
CALENDARFOUNDATION_FWD_CLASS(CalTimeIntervalLocalization)
CALENDARFOUNDATION_FWD_CLASS(CalUMCalendarDataContainerInfo)
CALENDARFOUNDATION_FWD_CLASS(CalUMCalendarDataContainerProvider)
CALENDARFOUNDATION_FWD_CLASS(CalVirtualConference)
CALENDARFOUNDATION_FWD_CLASS(CalVirtualConferenceJoinMethod)
CALENDARFOUNDATION_FWD_CLASS(CalWeakWrapperProxyObject)
// GUESS: the path of the helper's bundle, not of the executable in it.
@implementation CalWellKnownPaths
+ (NSString *)calendarFileHandlerPath { return @"/System/Library/CoreServices/CalendarFileHandler.app"; }
- (NSString *)calendarFileHandlerPath { return [[self class] calendarFileHandlerPath]; }

CALENDARFOUNDATION_FWD_METHODS
@end
CALENDARFOUNDATION_FWD_CLASS(CalWidgetUtils)
CALENDARFOUNDATION_FWD_CLASS(CalendarColors)
CALENDARFOUNDATION_FWD_CLASS(CaliCalendarAnonymizer)
CALENDARFOUNDATION_FWD_CLASS(CaliCalendarPRODID)
CALENDARFOUNDATION_FWD_CLASS(EKCalendarDate)
CALENDARFOUNDATION_FWD_CLASS(EKFoundInAppsEventTracker)
CALENDARFOUNDATION_FWD_CLASS(EKSuggestionsServiceLogger)
CALENDARFOUNDATION_FWD_CLASS(EKTTLEventTracker)
CALENDARFOUNDATION_FWD_CLASS(EKTimeZone)
CALENDARFOUNDATION_FWD_CLASS(StateData)
CALENDARFOUNDATION_FWD_CLASS(EKMutableCalendarDate)

#undef CALENDARFOUNDATION_FWD_CLASS
#undef CALENDARFOUNDATION_FWD_METHODS
