// CFLAGS: -Isrc/private-frameworks/CalendarFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalendarFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CalendarFoundation.framework (MRC). */

#if !defined(__LP64__)
#error "calendarfoundation.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CalendarFoundation/CalendarFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "calendarfoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CalendarFoundation.framework/Versions/A/CalendarFoundation";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CALAMPMFormat", "_CALAbbrevDateFormat", "_CALAbbrevDateWithoutYearFormat", "_CALAbbrevDayOfWeekFormat", "_CALAbbrevDayOfWeekWithAbbrevDateFormat",
	"_CALAbbrevDayOfWeekWithDayOfMonthFormat", "_CALAbbrevDayOfWeekWithFullDateFormat", "_CALAbbrevDayOfWeekWithFullDateWithoutYearFormat",
	"_CALAbbrevMonthFormat", "_CALAbbrevMonthWithDay", "_CALDayOfMonthFormat", "_CALDefaultAllDayAlarmOffset", "_CALDefaultFirstDayOfWeek",
	"_CALDefaultTimedAlarmOffset", "_CALEnableHardPocketsKey", "_CALEnabledInspectorPocketsKey", "_CALFullDateAndTimeFormat", "_CALFullDateFormat",
	"_CALFullDateWithoutYearFormat", "_CALFullDayOfWeekFormat", "_CALFullMonthFormat", "_CALFullMonthWithDay", "_CALFullTimeFormat", "_CALFullYearFormat",
	"_CALFullYearMonth", "_CALHourFormat", "_CALHourMinutesWithoutAMPMFormat", "_CALHourWithoutAMPMFormat", "_CALLongDateFormat",
	"_CALLongDayOfWeekAbbrevDateWithoutYearFormat", "_CALLongDayOfWeekWithDayOfMonthFormat", "_CALMajorVersionNumberFromVersion",
	"_CALPrefAddHolidayCalendar", "_CALPrefCrashImmediatelyUponException", "_CALPrefDefaultAlarmsEnabled", "_CALPrefDisplayBirthdaysCalendar",
	"_CALPrefLastTruthFileMigrationVersion", "_CALPrefOverlayCalendarIdentifier", "_CALPreferenceMajorVersion",
	"_CALPreferenceMajorVersion_WeekStartMigration", "_CALPreferences_overlayCalendarChangedNotification", "_CALPrefiCalVersionKey",
	"_CALShortDateAndTimeFormat", "_CALShortDateFormat", "_CALShortMonthWithDay", "_CALShortTimeFormat", "_CALWIDGET_MAX_DAYS_PER_ENTRY",
	"_CalAbsoluteTimeAddGregorianUnits", "_CalAbsoluteTimeGetAbsoluteTimeInCalTimeZone", "_CalAbsoluteTimeGetAbsoluteTimeInTimeZone",
	"_CalAbsoluteTimeGetDayOfWeek", "_CalAbsoluteTimeGetDaysInMonth", "_CalAbsoluteTimeGetDaysInYear", "_CalAbsoluteTimeGetGregorianDate",
	"_CalAbsoluteTimeGetGregorianDateForWeek", "_CalAbsoluteTimeGetGregorianDateWithFallbackToDefaultTimeZone", "_CalAbsoluteTimeGetTimeForStartOfDay",
	"_CalAbsoluteTimeGetWeekOfYear", "_CalAbsoluteTimeGetWeeksInYear", "_CalAccountActiveChangedKey", "_CalAccountAuthenticatedChangedKey",
	"_CalAccountChangedNotification", "_CalAccountCreationDateChangedKey", "_CalAccountCredentialChangedKey", "_CalAccountDescriptionChangedKey",
	"_CalAccountEnabledDataclassesChangedKey", "_CalAccountIdentifierChangedKey", "_CalAccountIdentifierKey", "_CalAccountOwningBundleIDChangedKey",
	"_CalAccountParentAccountIdentifierChangedKey", "_CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace",
	"_CalAccountPropertyCalDAVCollectionSetName", "_CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace",
	"_CalAccountPropertyCalDAVPrincipalIsManuallyConfigured", "_CalAccountPropertyCalDAVPrincipalPath",
	"_CalAccountPropertyCalDAVSkipCredentialVerification", "_CalAccountPropertyCalDAVSyncHasTakenPlace", "_CalAccountPropertyCalDAVUseKerberos",
	"_CalAccountPropertyCalDAVWebServicesRecordGUID", "_CalAccountPropertyDelegatePrincipalIsWriteable", "_CalAccountPropertyDelegatePrincipalTitle",
	"_CalAccountPropertyExchangeUseExternalURL", "_CalAccountPropertyMainPrincipalUID", "_CalAccountPropertyPrincipalIsDelegate",
	"_CalAccountPropertyPrincipals", "_CalAccountPropertyPushDisabled", "_CalAccountPropertyRefreshInterval",
	"_CalAccountProvisionedDataclassesChangedKey", "_CalAccountSupportsAuthenticationChangedKey", "_CalAccountTypeChangedKey",
	"_CalAccountUsernameChangedKey", "_CalAccountVisibleChangedKey", "_CalAccountsCredentialsChanged", "_CalAddStateCaptureBlock",
	"_CalAnalyticsIsEventUsed", "_CalAnalyticsSendEvent", "_CalAnalyticsSendEventLazy", "_CalAnalyticsTimeIntervalFromMachTimes", "_CalAppNameForBundleID",
	"_CalApproximateContinuousTime", "_CalBlockListCacheUpdatedNotification", "_CalBlockListUpdatedEmailsKey", "_CalBlockListUpdatedPhonesKey",
	"_CalBooleanAsString", "_CalCFTimeZoneCopyCalTimeZone", "_CalCachedObjectForKeyWithCalculateBlock", "_CalChronometryTodayChangedNotification",
	"_CalColorStringRepresentation", "_CalColorsAreAlmostEqual", "_CalContactsProviderHistoryToken", "_CalContinuousIntervalToNSTimeInterval",
	"_CalContinuousTime", "_CalConvertNSIntegerToNSUInteger", "_CalConvertNSUIntegerToNSInteger", "_CalCopyCalendar", "_CalCopyDefaultTimeZone",
	"_CalCopyDefaultTimeZoneSetting", "_CalCopySystemTimeZone", "_CalCopyTimeZone", "_CalDAVQueueOperationEndedNotification",
	"_CalDAVSessionDebugFailedOperationsKey", "_CalDAVSessionDebugOperationsKey", "_CalDAVSessionDebugQueueStoppedKey", "_CalDAVSessionErrorNotification",
	"_CalDateTimeGetAbsoluteTime", "_CalDateTimeGetGregorianDate", "_CalDateTimeRelease", "_CalDateTimeSetTimeZone",
	"_CalDefaultTimeZoneSettingIsAutomatic", "_CalDefaultTimeZoneSettingIsImplicit", "_CalDescriptionForCalVirtualConferenceSource",
	"_CalDoNotCallThisInitializer", "_CalEqualObjects", "_CalEqualStrings", "_CalExchangeErrorDomain", "_CalExchangeQueueOperationEndedNotification",
	"_CalExchangeSessionDebugOfflineKey", "_CalExchangeSessionDebugOperationsKey", "_CalExchangeSessionErrorNotification", "_CalFlagForProfilingEnd",
	"_CalFlagForProfilingPoint", "_CalFlagForProfilingStart", "_CalFoundationPreferencesNotification_DefaultEventDuration",
	"_CalGenerateQualifiedIdentifierWithClassAndSubdomain", "_CalGenerateRandomDispatchQueueName", "_CalGenerateUUID", "_CalGetFloatingTimeZone",
	"_CalGetRGBAFromString", "_CalGregorianDateAddDays", "_CalGregorianDateAddUnits", "_CalGregorianDateCopyDateTime",
	"_CalGregorianDateEqualToGregorianDate", "_CalGregorianDateGetAbsoluteTime", "_CalGregorianDateGetAbsoluteTimeWithFallbackToDefaultTimeZone",
	"_CalGregorianDateGetDayOfWeek", "_CalGregorianDateGetDaysInMonth", "_CalGregorianDateGetExtremities", "_CalGregorianDateGetGregorianDateForDay",
	"_CalGregorianDateGetGregorianDateForEndOfDay", "_CalGregorianDateGetGregorianDateForMonth", "_CalGregorianDateGetGregorianDateForYear",
	"_CalGregorianDateGetNull", "_CalGregorianDateIsExtreme", "_CalGregorianGMTCalendarKey", "_CalHolidayAccountEnabledChanged",
	"_CalIsReminderBridgeEnabled", "_CalLocationAuthorizationBundleIdentifierKey", "_CalLocationAuthorizationBundleKey",
	"_CalLocationAuthorizationChangedNotification", "_CalLocationErrorDomain", "_CalLocationPredictionErrorDomain", "_CalMeCardChangedNotification",
	"_CalMonotonicTime", "_CalNSTimeIntervalToContinuousInterval", "_CalOAuth2Type", "_CalOAuthType", "_CalPerfLogEnd", "_CalPerfLogPoint",
	"_CalPerfLogStart", "_CalRedactURLString", "_CalRoundDoubleToNearestMultiple", "_CalRoundToNearestMultiple", "_CalRoundWithSigFigs",
	"_CalRouteType_Bicycle", "_CalRouteType_Driving", "_CalRouteType_Transit", "_CalRouteType_Walking", "_CalSessionDebugErrorKey",
	"_CalSessionDebugIntervalKey", "_CalSessionDebugStatusKey", "_CalSetDefaultTimeZone", "_CalSetForceReminderBridgeEnabled", "_CalSetSystemTimeZone",
	"_CalSubclassShouldImplement", "_CalSubscriptionSessionErrorNotification", "_CalTemporaryDirectory", "_CalTimeIntervalConvertToNanoSeconds",
	"_CalTimeInterval_OneDayInSeconds", "_CalTimeInterval_OneHourInSeconds", "_CalTimeInterval_OneMinuteInSeconds", "_CalTimeInterval_OneWeekInSeconds",
	"_CalTimeSetOverride", "_CalTimeZoneCopyCFTimeZone", "_CalUnimplemented", "_CalUnsignedIntDiff", "_CalXPCErrorTypeAsString",
	"_CalendarAgentOSXBundleID", "_CalendarFoundationPerformBlockOnSharedContactStore", "_CalendarOSXBundleID", "_CurrentLocaleExpectsMultipleFamilyNames",
	"_CurrentLocaleExpectsSurnameFirst", "_DisplayNameStringForIdentityWithProperties", "_EKAbsoluteTimeAddGregorianDuration",
	"_EKAbsoluteTimeAddGregorianUnits", "_EKAbsoluteTimeGetAbsoluteTimeInTimeZone", "_EKAbsoluteTimeGetDayOfWeek", "_EKAbsoluteTimeGetDayOfYear",
	"_EKAbsoluteTimeGetDifferenceAsGregorianUnits", "_EKAbsoluteTimeGetGregorianDate", "_EKAbsoluteTimeGetGregorianDateForWeekStart",
	"_EKAbsoluteTimeGetWeekOfYear", "_EKAddGregorianUnits", "_EKCachedTimeZoneWithName", "_EKDateComponentsGetDate", "_EKDateGetDateComponents",
	"_EKGetApexDefaultCalendarColors", "_EKGetBrightonCalendarColors", "_EKGetDefaultCalendarColors", "_EKGetFacebookCalendarColor",
	"_EKGetSnowLeopardDefaultCalendarColors", "_EKGetWildcatDefaultCalendarColors", "_EKGregorianComponentsGetAbsoluteTime",
	"_EKGregorianDateGetAbsoluteTime", "_EKGregorianDateGetAbsoluteTimeWithCFTimeZone", "_EKSymbolicColorToRGBMapping", "_EKWeakLinkClass",
	"_EKWeakLinkStringConstant", "_EKWeakLinkSymbol", "_GetStaticAutoUpdatingCurrentLocale", "_NSDateFromICSValueInTimeZone",
	"_OBJC_CLASS_$_CalABCReporter", "_OBJC_CLASS_$_CalAccountErrorSeverity", "_OBJC_CLASS_$_CalAccountUtils", "_OBJC_CLASS_$_CalAccountsProvider",
	"_OBJC_CLASS_$_CalAccumulatingQueue", "_OBJC_CLASS_$_CalAppleConferenceFormat", "_OBJC_CLASS_$_CalAsyncBlockQueue", "_OBJC_CLASS_$_CalAttachmentUtils",
	"_OBJC_CLASS_$_CalBlockListWrapper", "_OBJC_CLASS_$_CalCFPreferencesStore", "_OBJC_CLASS_$_CalCalendarConstraints",
	"_OBJC_CLASS_$_CalCancelableDispatchBlock", "_OBJC_CLASS_$_CalCancelablePerformSelector", "_OBJC_CLASS_$_CalCancelableRunLoopPerformBlock",
	"_OBJC_CLASS_$_CalCancellableSearch", "_OBJC_CLASS_$_CalCancellationTokenSource", "_OBJC_CLASS_$_CalChangeHistoryCollector",
	"_OBJC_CLASS_$_CalChronometry", "_OBJC_CLASS_$_CalCompatibility", "_OBJC_CLASS_$_CalConferenceDeserializationResult",
	"_OBJC_CLASS_$_CalConferencePersistence", "_OBJC_CLASS_$_CalConferenceURLDetector", "_OBJC_CLASS_$_CalConferenceUtilities",
	"_OBJC_CLASS_$_CalContactsProvider", "_OBJC_CLASS_$_CalCrashReporter", "_OBJC_CLASS_$_CalDarwinNotificationListener",
	"_OBJC_CLASS_$_CalDateLocalization", "_OBJC_CLASS_$_CalDateRange", "_OBJC_CLASS_$_CalDefaultDictionary", "_OBJC_CLASS_$_CalDefaults",
	"_OBJC_CLASS_$_CalDescriptionBuilder", "_OBJC_CLASS_$_CalDeviceLockObserver", "_OBJC_CLASS_$_CalDisjointDateRange",
	"_OBJC_CLASS_$_CalDispatchQueueAsyncBlockPerformer", "_OBJC_CLASS_$_CalDistributedNotificationCenter",
	"_OBJC_CLASS_$_CalDistributedNotificationHandler", "_OBJC_CLASS_$_CalEmailProvider", "_OBJC_CLASS_$_CalEntitlementsVerifier",
	"_OBJC_CLASS_$_CalFileSensor", "_OBJC_CLASS_$_CalFloatingDateHelper", "_OBJC_CLASS_$_CalFoundationBundle", "_OBJC_CLASS_$_CalFoundationLogSubsystem",
	"_OBJC_CLASS_$_CalFoundationPreferences", "_OBJC_CLASS_$_CalGeocoder", "_OBJC_CLASS_$_CalGoogleConferenceFormat", "_OBJC_CLASS_$_CalGrantedDelegate",
	"_OBJC_CLASS_$_CalHolidayAccountUtils", "_OBJC_CLASS_$_CalIdleTimer", "_OBJC_CLASS_$_CalInMemoryBlockList", "_OBJC_CLASS_$_CalLazyCreateUtils",
	"_OBJC_CLASS_$_CalLimitingQueue", "_OBJC_CLASS_$_CalLocalizedCalendarTitles", "_OBJC_CLASS_$_CalLocation", "_OBJC_CLASS_$_CalLocationAuthorization",
	"_OBJC_CLASS_$_CalLocationAuthorizationStatus", "_OBJC_CLASS_$_CalLocationBundle", "_OBJC_CLASS_$_CalLocationManager",
	"_OBJC_CLASS_$_CalLocationManagerDelegate", "_OBJC_CLASS_$_CalLocationPrediction", "_OBJC_CLASS_$_CalMemorySensor", "_OBJC_CLASS_$_CalMessageTracer",
	"_OBJC_CLASS_$_CalMockCalendarDataContainerInfo", "_OBJC_CLASS_$_CalMockCalendarDataContainerProvider", "_OBJC_CLASS_$_CalMockPreferenceStore",
	"_OBJC_CLASS_$_CalNSDateProvider", "_OBJC_CLASS_$_CalNWideQueue", "_OBJC_CLASS_$_CalOpenFileURLWrapper",
	"_OBJC_CLASS_$_CalPerformSelectorAsyncBlockPerformer", "_OBJC_CLASS_$_CalPersonNameComponentsFormatter", "_OBJC_CLASS_$_CalPersonaUtils",
	"_OBJC_CLASS_$_CalPreferences", "_OBJC_CLASS_$_CalProxyUtils", "_OBJC_CLASS_$_CalRateLimitingQueue", "_OBJC_CLASS_$_CalRecurrenceDayOfWeek",
	"_OBJC_CLASS_$_CalRecurrenceGenerator", "_OBJC_CLASS_$_CalRecurrenceRuleDescriptionGenerator", "_OBJC_CLASS_$_CalRoute",
	"_OBJC_CLASS_$_CalScriptSecurityPolicy", "_OBJC_CLASS_$_CalSigTermCancellableTask", "_OBJC_CLASS_$_CalSignalSensor",
	"_OBJC_CLASS_$_CalSpotlightPendingSearch", "_OBJC_CLASS_$_CalSpotlightQueryController", "_OBJC_CLASS_$_CalSpotlightQueryResult",
	"_OBJC_CLASS_$_CalStopwatch", "_OBJC_CLASS_$_CalStructuredDataArchiver", "_OBJC_CLASS_$_CalSubscribedCalendarAccountUtils",
	"_OBJC_CLASS_$_CalSubscribedCalendarExternalRepresentation", "_OBJC_CLASS_$_CalSuggestionsProvider", "_OBJC_CLASS_$_CalSystemInformation",
	"_OBJC_CLASS_$_CalTimeIntervalLocalization", "_OBJC_CLASS_$_CalUMCalendarDataContainerInfo", "_OBJC_CLASS_$_CalUMCalendarDataContainerProvider",
	"_OBJC_CLASS_$_CalVirtualConference", "_OBJC_CLASS_$_CalVirtualConferenceJoinMethod", "_OBJC_CLASS_$_CalWeakWrapperProxyObject",
	"_OBJC_CLASS_$_CalWellKnownPaths", "_OBJC_CLASS_$_CalWidgetUtils", "_OBJC_CLASS_$_CalendarColors", "_OBJC_CLASS_$_CaliCalendarAnonymizer",
	"_OBJC_CLASS_$_CaliCalendarPRODID", "_OBJC_CLASS_$_EKCalendarDate", "_OBJC_CLASS_$_EKFoundInAppsEventTracker", "_OBJC_CLASS_$_EKMutableCalendarDate",
	"_OBJC_CLASS_$_EKSuggestionsServiceLogger", "_OBJC_CLASS_$_EKTTLEventTracker", "_OBJC_CLASS_$_EKTimeZone", "_OBJC_CLASS_$_StateData",
	"_OBJC_METACLASS_$_CalABCReporter", "_OBJC_METACLASS_$_CalAccountErrorSeverity", "_OBJC_METACLASS_$_CalAccountUtils",
	"_OBJC_METACLASS_$_CalAccountsProvider", "_OBJC_METACLASS_$_CalAccumulatingQueue", "_OBJC_METACLASS_$_CalAppleConferenceFormat",
	"_OBJC_METACLASS_$_CalAsyncBlockQueue", "_OBJC_METACLASS_$_CalAttachmentUtils", "_OBJC_METACLASS_$_CalBlockListWrapper",
	"_OBJC_METACLASS_$_CalCFPreferencesStore", "_OBJC_METACLASS_$_CalCalendarConstraints", "_OBJC_METACLASS_$_CalCancelableDispatchBlock",
	"_OBJC_METACLASS_$_CalCancelablePerformSelector", "_OBJC_METACLASS_$_CalCancelableRunLoopPerformBlock", "_OBJC_METACLASS_$_CalCancellableSearch",
	"_OBJC_METACLASS_$_CalCancellationTokenSource", "_OBJC_METACLASS_$_CalChangeHistoryCollector", "_OBJC_METACLASS_$_CalChronometry",
	"_OBJC_METACLASS_$_CalCompatibility", "_OBJC_METACLASS_$_CalConferenceDeserializationResult", "_OBJC_METACLASS_$_CalConferencePersistence",
	"_OBJC_METACLASS_$_CalConferenceURLDetector", "_OBJC_METACLASS_$_CalConferenceUtilities", "_OBJC_METACLASS_$_CalContactsProvider",
	"_OBJC_METACLASS_$_CalCrashReporter", "_OBJC_METACLASS_$_CalDarwinNotificationListener", "_OBJC_METACLASS_$_CalDateLocalization",
	"_OBJC_METACLASS_$_CalDateRange", "_OBJC_METACLASS_$_CalDefaultDictionary", "_OBJC_METACLASS_$_CalDefaults", "_OBJC_METACLASS_$_CalDescriptionBuilder",
	"_OBJC_METACLASS_$_CalDeviceLockObserver", "_OBJC_METACLASS_$_CalDisjointDateRange", "_OBJC_METACLASS_$_CalDispatchQueueAsyncBlockPerformer",
	"_OBJC_METACLASS_$_CalDistributedNotificationCenter", "_OBJC_METACLASS_$_CalDistributedNotificationHandler", "_OBJC_METACLASS_$_CalEmailProvider",
	"_OBJC_METACLASS_$_CalEntitlementsVerifier", "_OBJC_METACLASS_$_CalFileSensor", "_OBJC_METACLASS_$_CalFloatingDateHelper",
	"_OBJC_METACLASS_$_CalFoundationBundle", "_OBJC_METACLASS_$_CalFoundationLogSubsystem", "_OBJC_METACLASS_$_CalFoundationPreferences",
	"_OBJC_METACLASS_$_CalGeocoder", "_OBJC_METACLASS_$_CalGoogleConferenceFormat", "_OBJC_METACLASS_$_CalGrantedDelegate",
	"_OBJC_METACLASS_$_CalHolidayAccountUtils", "_OBJC_METACLASS_$_CalIdleTimer", "_OBJC_METACLASS_$_CalInMemoryBlockList",
	"_OBJC_METACLASS_$_CalLazyCreateUtils", "_OBJC_METACLASS_$_CalLimitingQueue", "_OBJC_METACLASS_$_CalLocalizedCalendarTitles",
	"_OBJC_METACLASS_$_CalLocation", "_OBJC_METACLASS_$_CalLocationAuthorization", "_OBJC_METACLASS_$_CalLocationAuthorizationStatus",
	"_OBJC_METACLASS_$_CalLocationBundle", "_OBJC_METACLASS_$_CalLocationManager", "_OBJC_METACLASS_$_CalLocationManagerDelegate",
	"_OBJC_METACLASS_$_CalLocationPrediction", "_OBJC_METACLASS_$_CalMemorySensor", "_OBJC_METACLASS_$_CalMessageTracer",
	"_OBJC_METACLASS_$_CalMockCalendarDataContainerInfo", "_OBJC_METACLASS_$_CalMockCalendarDataContainerProvider",
	"_OBJC_METACLASS_$_CalMockPreferenceStore", "_OBJC_METACLASS_$_CalNSDateProvider", "_OBJC_METACLASS_$_CalNWideQueue",
	"_OBJC_METACLASS_$_CalOpenFileURLWrapper", "_OBJC_METACLASS_$_CalPerformSelectorAsyncBlockPerformer",
	"_OBJC_METACLASS_$_CalPersonNameComponentsFormatter", "_OBJC_METACLASS_$_CalPersonaUtils", "_OBJC_METACLASS_$_CalPreferences",
	"_OBJC_METACLASS_$_CalProxyUtils", "_OBJC_METACLASS_$_CalRateLimitingQueue", "_OBJC_METACLASS_$_CalRecurrenceDayOfWeek",
	"_OBJC_METACLASS_$_CalRecurrenceGenerator", "_OBJC_METACLASS_$_CalRecurrenceRuleDescriptionGenerator", "_OBJC_METACLASS_$_CalRoute",
	"_OBJC_METACLASS_$_CalScriptSecurityPolicy", "_OBJC_METACLASS_$_CalSigTermCancellableTask", "_OBJC_METACLASS_$_CalSignalSensor",
	"_OBJC_METACLASS_$_CalSpotlightPendingSearch", "_OBJC_METACLASS_$_CalSpotlightQueryController", "_OBJC_METACLASS_$_CalSpotlightQueryResult",
	"_OBJC_METACLASS_$_CalStopwatch", "_OBJC_METACLASS_$_CalStructuredDataArchiver", "_OBJC_METACLASS_$_CalSubscribedCalendarAccountUtils",
	"_OBJC_METACLASS_$_CalSubscribedCalendarExternalRepresentation", "_OBJC_METACLASS_$_CalSuggestionsProvider", "_OBJC_METACLASS_$_CalSystemInformation",
	"_OBJC_METACLASS_$_CalTimeIntervalLocalization", "_OBJC_METACLASS_$_CalUMCalendarDataContainerInfo",
	"_OBJC_METACLASS_$_CalUMCalendarDataContainerProvider", "_OBJC_METACLASS_$_CalVirtualConference", "_OBJC_METACLASS_$_CalVirtualConferenceJoinMethod",
	"_OBJC_METACLASS_$_CalWeakWrapperProxyObject", "_OBJC_METACLASS_$_CalWellKnownPaths", "_OBJC_METACLASS_$_CalWidgetUtils",
	"_OBJC_METACLASS_$_CalendarColors", "_OBJC_METACLASS_$_CaliCalendarAnonymizer", "_OBJC_METACLASS_$_CaliCalendarPRODID",
	"_OBJC_METACLASS_$_EKCalendarDate", "_OBJC_METACLASS_$_EKFoundInAppsEventTracker", "_OBJC_METACLASS_$_EKMutableCalendarDate",
	"_OBJC_METACLASS_$_EKSuggestionsServiceLogger", "_OBJC_METACLASS_$_EKTTLEventTracker", "_OBJC_METACLASS_$_EKTimeZone", "_OBJC_METACLASS_$_StateData",
	"_QueueChangedNotification", "_QueueStartedNotification", "_QueueStoppedNotification", "_RemindersOSXBundleID", "_URLForNoMail", "_URLForNoTel",
	"_URLSchemeEmailAddress", "_URLSchemePhoneNumber", "_UnzipArchive", "__CalCompareDates", "__CalCopyTimeZone", "__CalTimeZoneForceUpdate",
	"__GetFormatAnd_d_FieldRangeFor_EEEd", "___CalSystemRootDirectory", "_doURLsEmailsPhoneNumbersMatch", "_iCalInvitationNotificationsDisabledKey",
	"_iCalSharedCalendarNotificationsDisabledKey", "_kAlarmStream", "_kAlarmStreamDateKey", "_kCalAttachmentContainerName",
	"_kCalBirthdayDefaultAlarmChangedNote", "_kCalCalendarBundleIdentifier", "_kCalCalendarDatabaseFileName", "_kCalCalendarGroupContainerIdentifier",
	"_kCalDAVCalendarConstraints", "_kCalDAVCalendarConstraintsNoComments", "_kCalDAVCalendarConstraintsNoSchedule",
	"_kCalDAVCalendarConstraintsNoScheduleNoComments", "_kCalDAVMainPrincipalUID", "_kCalDAVMobileAccountIsDelegate", "_kCalDAVPrincipalsKey",
	"_kCalDAVSubscribedCalendars", "_kCalDateDistantFuture", "_kCalDateDistantPast", "_kCalDateInvalid", "_kCalDayStrings",
	"_kCalMockCalendarDataContainerDirectoryName", "_kCalRecurrenceByDayItemArrayCallbacks", "_kCalReminderMigrationAuthor",
	"_kCalSignificantTimeChangeNotification", "_kCalSystemTimeZoneKey", "_kCalTimeSensitiveIntervalForFocus", "_kCalTimeZoneChangedNotification",
	"_kCalTimeZoneCityArrayPrefKey", "_kCalTimeZoneKey", "_kCalTimeZonePrefAutoKey", "_kCalTimeZonePrefChosenKey", "_kCalTimeZonePrefKey",
	"_kCompactMonthEventIntegerBased", "_kCompactMonthEventUseAllSpace", "_kCompactMonthShowEventsSummaryDividers", "_kCompactMonthSortSummaryWithTime",
	"_kDAAccountHostKey", "_kDAAccountIgnoreAuthenticatedProperty", "_kDAAccountUseSSLKey", "_kEAS12CalendarConstraints", "_kEAS14CalendarConstraints",
	"_kEAS161CalendarConstraints", "_kEAS16CalendarConstraints", "_kEAS25CalendarConstraints", "_kEKEventSuggestedEventIsEligibleForNotification",
	"_kEKEventSuggestedEventSavedFromSyncKey", "_kEventEditorStyle", "_kEventInspectorStyle", "_kExchangeMainPrincipalKey",
	"_kExchangePrincipalIsDelegateKey", "_kExchangePrincipalMailboxKey", "_kExchangePrincipalNameKey", "_kExchangePrincipalTitleKey",
	"_kExchangePrincipalsKey", "_kFutureLimitedCalDAVCalendarConstraints", "_kFutureLimitedCalDAVCalendarConstraintsNoComments",
	"_kFutureLimitedCalDAVCalendarConstraintsNoSchedule", "_kFutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments", "_kMobileCalDAVAPSEnv",
	"_kMobileCalDAVAPSSubscriptionURL", "_kMobileCalDAVAPSTopic", "_kMobileCalDAVAccountCalendarHomeURL", "_kMobileCalDAVAccountDropBoxURL",
	"_kMobileCalDAVAccountInboxCTag", "_kMobileCalDAVAccountInboxURL", "_kMobileCalDAVAccountNotificationCollectionCTag",
	"_kMobileCalDAVAccountNotificationCollectionURL", "_kMobileCalDAVAccountOutboxURL", "_kMobileCalDAVCalendarHomePushKey",
	"_kMobileCalDAVCanCreateCalendars", "_kMobileCalDAVDefaultCalendarURL", "_kMobileCalDAVFullName", "_kMobileCalDAVIsDelegate",
	"_kMobileCalDAVIsEnabled", "_kMobileCalDAVIsExpandPropertyReportSupported", "_kMobileCalDAVIsWritable", "_kMobileCalDAVNotificationsURLString",
	"_kMobileCalDAVPreferredCalendarUserAddresses", "_kMobileCalDAVPreferredCalendarUserAddressesPerCalendar", "_kMobileCalDAVPrincipalPath",
	"_kMobileCalDAVPrincipalUID", "_kMobileCalDAVPushTransports", "_kMobileCalDAVQuotaFreeBytes", "_kMobileCalDAVSupportedCalendarComponentSets",
	"_kMobileCalDAVSupportsCalendarUserSearch", "_kMobileCalDAVSupportsFreebusy", "_kMobileCalDAVSupportsPush", "_kMobileCalDAVSupportsSyncToken",
	"_kPreferenceDomain", "_kPubCalAutomaticallyPublishChangesKey", "_kPubCalCalendarNameKey", "_kPubCalFilterAlarmsKey", "_kPubCalFilterAttachmentsKey",
	"_kPubCalFilterAttendeesKey", "_kPubCalFilterTitleAndNotesKey", "_kPubCalPublishedLocalCalendarUUIDKey", "_kREMAppBundleIdentifier",
	"_kReminderColorProviderIdentifier", "_kSourceIdUniqueIdEventIdentifierSeparator", "_kSpotlightBundleID", "_kSubCalCalDAVURLKey",
	"_kSubCalCalendarConstraints", "_kSubCalFilterAlarmsKey", "_kSubCalFilterAttachmentsKey", "_kSubCalFilterTasksKey",
	"_kSubCalInsecureConnectionApprovedKey", "_kSubCalIsManagedByServerKey", "_kSubCalRefreshIntervalKey", "_kSubCalShouldRemoveAlarms",
	"_kSubCalSubscriptionURLKey", "_kSubCalTitleKey", "_kSubCalURLSanitized", "_kSubCalUseFTP", "_mt_log_calendar_account_migration_failed",
	"_mt_log_calendar_account_refresh_2", "_mt_log_calendar_account_types", "_mt_log_calendar_all_day_user_defined_height",
	"_mt_log_calendar_calendaragent_memory_usage", "_mt_log_calendar_deep_refresh_2", "_mt_log_calendar_detached_with_bad_etag",
	"_mt_log_calendar_groups_created_local_group", "_mt_log_calendar_groups_has_local_group_with_data", "_mt_log_calendar_navigation_swipe_lag",
	"_mt_log_calendar_old_feature_usage", "_mt_log_calendar_proactive_pseudoevent", "_mt_log_calendar_proactive_pseudoevent_allday",
	"_mt_log_calendar_proactive_pseudoevent_private", "_mt_log_calendar_pseudo_event_deletions", "_mt_log_calendar_pseudoeventconfirmations",
	"_mt_log_calendar_put_failure", "_mt_log_calendar_queue_got_stuck", "_mt_log_calendar_reminders_scheme_usage", "_mt_log_calendar_suggestions",
	"_mt_log_calendar_time_to_leave_disabled", "_mt_log_calendar_time_to_leave_event_disabled", "_mt_log_calendar_time_to_leave_hypothesis_display_value",
	"_mt_log_calendar_time_to_leave_notification_action", "_mt_log_calendar_time_to_leave_suggested_event",
	"_mt_log_calendar_time_to_leave_travel_notification_display_value", "_mt_log_calendar_traveltime",
	"_mt_log_proactive_CalendarEventTTL_calendarEventTypes", "_mt_log_ranked_list", "_mt_log_reminder_app_used", "_mt_log_reminder_creation_v2",
	"_mt_log_reminders_connected_icloud_to_car", "_mt_log_reminders_creation", "_mt_log_reminders_geofence", "_mt_log_reminders_notification_action",
	"_mt_log_usage", "_timezonesAreEquivalent",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CALAMPMFormat", "CALAMPMFormat"}, {"CALAbbrevDateFormat", "CALAbbrevDateFormat"},
	{"CALAbbrevDateWithoutYearFormat", "CALAbbrevDateWithoutYearFormat"}, {"CALAbbrevDayOfWeekFormat", "CALAbbrevDayOfWeekFormat"},
	{"CALAbbrevDayOfWeekWithAbbrevDateFormat", "CALAbbrevDayOfWeekWithAbbrevDateFormat"},
	{"CALAbbrevDayOfWeekWithDayOfMonthFormat", "CALAbbrevDayOfWeekWithDayOfMonthFormat"},
	{"CALAbbrevDayOfWeekWithFullDateFormat", "CALAbbrevDayOfWeekWithFullDateFormat"},
	{"CALAbbrevDayOfWeekWithFullDateWithoutYearFormat", "CALAbbrevDayOfWeekWithFullDateWithoutYearFormat"},
	{"CALAbbrevMonthFormat", "CALAbbrevMonthFormat"}, {"CALAbbrevMonthWithDay", "CALAbbrevMonthWithDay"}, {"CALDayOfMonthFormat", "CALDayOfMonthFormat"},
	{"CALDefaultAllDayAlarmOffset", "DefaultAllDayAlarmOffset"}, {"CALDefaultFirstDayOfWeek", "first day of week"},
	{"CALDefaultTimedAlarmOffset", "DefaultTimedAlarmOffset"}, {"CALEnableHardPocketsKey", "HardPocketEnabled"},
	{"CALEnabledInspectorPocketsKey", "InspectorPocketsEnabled"}, {"CALFullDateAndTimeFormat", "CALFullDateAndTimeFormat"},
	{"CALFullDateFormat", "CALFullDateFormat"}, {"CALFullDateWithoutYearFormat", "CALFullDateWithoutYearFormat"},
	{"CALFullDayOfWeekFormat", "CALFullDayOfWeekFormat"}, {"CALFullMonthFormat", "CALFullMonthFormat"}, {"CALFullMonthWithDay", "CALFullMonthWithDay"},
	{"CALFullTimeFormat", "CALFullTimeFormat"}, {"CALFullYearFormat", "CALFullYearFormat"}, {"CALFullYearMonth", "CALFullYearMonth"},
	{"CALHourFormat", "CALHourFormat"}, {"CALHourMinutesWithoutAMPMFormat", "CALHourMinutesWithoutAMPMFormat"},
	{"CALHourWithoutAMPMFormat", "CALHourWithoutAMPMFormat"}, {"CALLongDateFormat", "CALLongDateFormat"},
	{"CALLongDayOfWeekAbbrevDateWithoutYearFormat", "CALLongDayOfWeekAbbrevDateWithoutYearFormat"},
	{"CALLongDayOfWeekWithDayOfMonthFormat", "CALLongDayOfWeekWithDayOfMonthFormat"}, {"CALPrefAddHolidayCalendar", "add holiday calendar"},
	{"CALPrefCrashImmediatelyUponException", "CALPrefCrashImmediatelyUponException"}, {"CALPrefDefaultAlarmsEnabled", "Add default alarms"},
	{"CALPrefDisplayBirthdaysCalendar", "display birthdays calendar"}, {"CALPrefLastTruthFileMigrationVersion", "CALPrefLastTruthFileMigrationVersion"},
	{"CALPrefOverlayCalendarIdentifier", "CALPrefOverlayCalendarIdentifier"},
	{"CALPreferences_overlayCalendarChangedNotification", "CALPreferences_overlayCalendarChangedNotification"}, {"CALPrefiCalVersionKey", "iCal version"},
	{"CALShortDateAndTimeFormat", "CALShortDateAndTimeFormat"}, {"CALShortDateFormat", "CALShortDateFormat"},
	{"CALShortMonthWithDay", "CALShortMonthWithDay"}, {"CALShortTimeFormat", "CALShortTimeFormat"}, {"CalAccountActiveChangedKey", "active"},
	{"CalAccountAuthenticatedChangedKey", "authenticated"}, {"CalAccountChangedNotification", "CalAccountChangedNotification"},
	{"CalAccountCreationDateChangedKey", "creationDate"}, {"CalAccountCredentialChangedKey", "credential"},
	{"CalAccountDescriptionChangedKey", "accountDescription"}, {"CalAccountEnabledDataclassesChangedKey", "enabledDataclasses"},
	{"CalAccountIdentifierChangedKey", "identifier"}, {"CalAccountIdentifierKey", "CalAccountIdentifierKey"},
	{"CalAccountOwningBundleIDChangedKey", "owningBundleID"}, {"CalAccountParentAccountIdentifierChangedKey", "parentAccountIdentifier"},
	{"CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace", "CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace"},
	{"CalAccountPropertyCalDAVCollectionSetName", "kCalDAVCollectionSetName"},
	{"CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace", "CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace"},
	{"CalAccountPropertyCalDAVPrincipalIsManuallyConfigured", "kCalDAVPrincipalIsManuallyConfigured"},
	{"CalAccountPropertyCalDAVPrincipalPath", "PrincipalPath"},
	{"CalAccountPropertyCalDAVSkipCredentialVerification", "CalAccountPropertyCalDAVSkipCredentialVerification"},
	{"CalAccountPropertyCalDAVSyncHasTakenPlace", "CalAccountPropertyCalDAVSyncHasTakenPlace"},
	{"CalAccountPropertyCalDAVUseKerberos", "kCalDAVUseKerberos"}, {"CalAccountPropertyCalDAVWebServicesRecordGUID", "kCalDAVWebServicesRecordGUID"},
	{"CalAccountPropertyDelegatePrincipalIsWriteable", "kCalDAVDelegatePrincipalIsWriteableKey"},
	{"CalAccountPropertyDelegatePrincipalTitle", "kCalDAVDelegatePrincipalTitleKey"},
	{"CalAccountPropertyExchangeUseExternalURL", "CalAccountPropertyExchangeUseExternalURL"},
	{"CalAccountPropertyMainPrincipalUID", "kCalDAVMainPrincipalUIDKey"}, {"CalAccountPropertyPrincipalIsDelegate", "kCalDAVPrincipalIsDelegate"},
	{"CalAccountPropertyPrincipals", "kCalDAVPrincipalsKey"}, {"CalAccountPropertyPushDisabled", "kCalDAVPushDisabled"},
	{"CalAccountPropertyRefreshInterval", "kCalDAVRefreshIntervalKey"}, {"CalAccountProvisionedDataclassesChangedKey", "provisionedDataclasses"},
	{"CalAccountSupportsAuthenticationChangedKey", "supportsAuthentication"}, {"CalAccountTypeChangedKey", "accountType"},
	{"CalAccountUsernameChangedKey", "username"}, {"CalAccountVisibleChangedKey", "visible"},
	{"CalAccountsCredentialsChanged", "CalAccountsCredentialsChanged"}, {"CalBlockListCacheUpdatedNotification", "CalBlockListCacheUpdatedNotification"},
	{"CalBlockListUpdatedEmailsKey", "emails"}, {"CalBlockListUpdatedPhonesKey", "phones"},
	{"CalChronometryTodayChangedNotification", "CalChronometryTodayChangedNotification"},
	{"CalContactsProviderHistoryToken", "CalContactsProviderHistoryToken"},
	{"CalDAVQueueOperationEndedNotification", "CalDAVQueueOperationEndedNotification"},
	{"CalDAVSessionDebugFailedOperationsKey", "CalDAVSessionDebugFailedOperations"}, {"CalDAVSessionDebugOperationsKey", "CalDAVSessionDebugOperations"},
	{"CalDAVSessionDebugQueueStoppedKey", "CalDAVSessionDebugQueueStopped"}, {"CalDAVSessionErrorNotification", "CalDAVQueueOperationErrorNotification"},
	{"CalExchangeErrorDomain", "CalExchangeErrorDomain"}, {"CalExchangeQueueOperationEndedNotification", "CalExchangeQueueOperationEndedNotification"},
	{"CalExchangeSessionDebugOfflineKey", "CalExchangeSessionDebugOffline"}, {"CalExchangeSessionDebugOperationsKey", "CalExchangeSessionDebugOperations"},
	{"CalExchangeSessionErrorNotification", "CalExchangeSessionErrorNotification"},
	{"CalFoundationPreferencesNotification_DefaultEventDuration", "com.apple.mobilecal.preference.notification.defaultEventDuration"},
	{"CalGregorianGMTCalendarKey", "CalGregorianGMTCalendarKey"}, {"CalHolidayAccountEnabledChanged", "CalHolidayAccountEnabledChanged"},
	{"CalLocationAuthorizationBundleIdentifierKey", "CalLocationAuthorizationBundleIdentifierKey"},
	{"CalLocationAuthorizationBundleKey", "CalLocationAuthorizationBundleKey"},
	{"CalLocationAuthorizationChangedNotification", "CalLocationAuthorizationChangedNotification"}, {"CalLocationErrorDomain", "CalLocationErrorDomain"},
	{"CalLocationPredictionErrorDomain", "CalLocationPredictionErrorDomain"}, {"CalMeCardChangedNotification", "CalMeCardChangedNotification"},
	{"CalOAuth2Type", "oauth2"}, {"CalOAuthType", "oauth"}, {"CalRouteType_Bicycle", "BICYCLE"}, {"CalRouteType_Driving", "CAR"},
	{"CalRouteType_Transit", "TRANSIT"}, {"CalRouteType_Walking", "WALKING"}, {"CalSessionDebugErrorKey", "CalSessionDebugError"},
	{"CalSessionDebugIntervalKey", "CalSessionDebugInterval"}, {"CalSessionDebugStatusKey", "CalSessionDebugStatus"},
	{"CalSubscriptionSessionErrorNotification", "CalSubscriptionErrorNotification"}, {"CalendarAgentOSXBundleID", "com.apple.CalendarAgent"},
	{"CalendarOSXBundleID", "com.apple.iCal"}, {"QueueChangedNotification", "QueueChangedNotification"},
	{"QueueStartedNotification", "QueueStartedNotification"}, {"QueueStoppedNotification", "QueueStoppedNotification"},
	{"RemindersOSXBundleID", "com.apple.reminders"}, {"URLForNoMail", "invalid:nomail"}, {"URLForNoTel", "invalid:notel"},
	{"URLSchemeEmailAddress", "mailto"}, {"URLSchemePhoneNumber", "tel"}, {"iCalInvitationNotificationsDisabledKey", "Disable invitation alerts"},
	{"iCalSharedCalendarNotificationsDisabledKey", "Disable shared calendar alerts"}, {"kCalAttachmentContainerName", "Attachments"},
	{"kCalBirthdayDefaultAlarmChangedNote", "kCalBirthdayDefaultAlarmChangedNote"}, {"kCalCalendarBundleIdentifier", "com.apple.iCal"},
	{"kCalCalendarDatabaseFileName", "Calendar.sqlitedb"}, {"kCalCalendarGroupContainerIdentifier", "group.com.apple.calendar"},
	{"kCalDAVCalendarConstraints", "CalDAVCalendarConstraints"}, {"kCalDAVCalendarConstraintsNoComments", "CalDAVCalendarConstraintsNoComments"},
	{"kCalDAVCalendarConstraintsNoSchedule", "CalDAVCalendarConstraintsNoSchedule"},
	{"kCalDAVCalendarConstraintsNoScheduleNoComments", "CalDAVCalendarConstraintsNoScheduleNoComments"},
	{"kCalDAVMainPrincipalUID", "CalDAVMainPrincipalUID"}, {"kCalDAVMobileAccountIsDelegate", "CalDAVMobileAccountIsDelegate"},
	{"kCalDAVPrincipalsKey", "CalDAVPrincipals"}, {"kCalDAVSubscribedCalendars", "SubscribedCalendars"},
	{"kCalMockCalendarDataContainerDirectoryName", "CalendarDataContainer"}, {"kCalReminderMigrationAuthor", "CalReminderMigration"},
	{"kCalSignificantTimeChangeNotification", "SignificantTimeChangeNotification"}, {"kCalSystemTimeZoneKey", "CalSystemTimeZoneKey"},
	{"kCalTimeZoneChangedNotification", "CalTimeZoneChangedNotification"}, {"kCalTimeZoneCityArrayPrefKey", "TimeZoneCityArray"},
	{"kCalTimeZoneKey", "CalTimeZoneKey"}, {"kCalTimeZonePrefAutoKey", "ViewedTimeZoneAutomatic"}, {"kCalTimeZonePrefChosenKey", "ViewedTimeZoneChosen"},
	{"kCalTimeZonePrefKey", "ViewedTimeZone"}, {"kCompactMonthEventIntegerBased", "kCompactMonthEventIntegerBased"},
	{"kCompactMonthEventUseAllSpace", "kCompactMonthEventUseAllSpace"},
	{"kCompactMonthShowEventsSummaryDividers", "kCompactMonthShowEventsSummaryDividers"},
	{"kCompactMonthSortSummaryWithTime", "kCompactMonthSortSummaryWithTime"}, {"kDAAccountHostKey", "DAAccountHost"},
	{"kDAAccountIgnoreAuthenticatedProperty", "DAAccountIgnoreAuthenticatedProperty"}, {"kDAAccountUseSSLKey", "DAAccountUseSSL"},
	{"kEAS12CalendarConstraints", "EAS12CalendarConstraints"}, {"kEAS14CalendarConstraints", "EAS14CalendarConstraints"},
	{"kEAS161CalendarConstraints", "EAS161CalendarConstraints"}, {"kEAS16CalendarConstraints", "EAS16CalendarConstraints"},
	{"kEAS25CalendarConstraints", "EAS25CalendarConstraints"},
	{"kEKEventSuggestedEventIsEligibleForNotification", "EKEventSuggestedEventIsEligibleForNotification"},
	{"kEKEventSuggestedEventSavedFromSyncKey", "EKEventSuggestedEventSavedFromSyncKey"}, {"kEventEditorStyle", "kEventEditorStyle"},
	{"kEventInspectorStyle", "kEventInspectorStyle"}, {"kExchangeMainPrincipalKey", "kCalDAVMainPrincipalUIDKey"},
	{"kExchangePrincipalIsDelegateKey", "Delegate"}, {"kExchangePrincipalMailboxKey", "Mailbox"}, {"kExchangePrincipalNameKey", "ACPropertyFullName"},
	{"kExchangePrincipalTitleKey", "kCalDAVDelegatePrincipalTitleKey"}, {"kExchangePrincipalsKey", "kCalDAVPrincipalsKey"},
	{"kFutureLimitedCalDAVCalendarConstraints", "FutureLimitedCalDAVCalendarConstraints"},
	{"kFutureLimitedCalDAVCalendarConstraintsNoComments", "FutureLimitedCalDAVCalendarConstraintsNoComments"},
	{"kFutureLimitedCalDAVCalendarConstraintsNoSchedule", "FutureLimitedCalDAVCalendarConstraintsNoSchedule"},
	{"kFutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments", "FutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments"},
	{"kMobileCalDAVAPSEnv", "APSEnv"}, {"kMobileCalDAVAPSSubscriptionURL", "APSSubscriptionURL"}, {"kMobileCalDAVAPSTopic", "APSTopic"},
	{"kMobileCalDAVAccountCalendarHomeURL", "CalendarHomeURL"}, {"kMobileCalDAVAccountDropBoxURL", "DropBoxURL"},
	{"kMobileCalDAVAccountInboxCTag", "InboxCTag"}, {"kMobileCalDAVAccountInboxURL", "InboxURL"},
	{"kMobileCalDAVAccountNotificationCollectionCTag", "NotificationCollectionCTag"},
	{"kMobileCalDAVAccountNotificationCollectionURL", "NotificationCollectionURL"}, {"kMobileCalDAVAccountOutboxURL", "OutboxURL"},
	{"kMobileCalDAVCalendarHomePushKey", "CalendarHomePushKey"}, {"kMobileCalDAVCanCreateCalendars", "CanCreateCalendars"},
	{"kMobileCalDAVDefaultCalendarURL", "DefaultCalendarURL"}, {"kMobileCalDAVFullName", "FullName"}, {"kMobileCalDAVIsDelegate", "Delegate"},
	{"kMobileCalDAVIsEnabled", "Enabled"}, {"kMobileCalDAVIsExpandPropertyReportSupported", "ExpandPropertyReportSupported"},
	{"kMobileCalDAVIsWritable", "Writable"}, {"kMobileCalDAVNotificationsURLString", "NotificationsURLString"},
	{"kMobileCalDAVPreferredCalendarUserAddresses", "PreferredCalendarUserAddresses"},
	{"kMobileCalDAVPreferredCalendarUserAddressesPerCalendar", "PreferredCalendarUserAddressesPerCalendar"},
	{"kMobileCalDAVPrincipalPath", "PrincipalPath"}, {"kMobileCalDAVPrincipalUID", "UID"}, {"kMobileCalDAVPushTransports", "PushTransports"},
	{"kMobileCalDAVQuotaFreeBytes", "QuotaFreeBytes"}, {"kMobileCalDAVSupportedCalendarComponentSets", "SupportedCalendarComponentSets"},
	{"kMobileCalDAVSupportsCalendarUserSearch", "SupportsCalendarUserSearch"}, {"kMobileCalDAVSupportsFreebusy", "SupportsFreebusy"},
	{"kMobileCalDAVSupportsPush", "SupportsPush"}, {"kMobileCalDAVSupportsSyncToken", "SupportsSyncToken"}, {"kPreferenceDomain", "com.apple.iCal"},
	{"kPubCalAutomaticallyPublishChangesKey", "AutomaticallyPublishChanges"}, {"kPubCalCalendarNameKey", "CalendarName"},
	{"kPubCalFilterAlarmsKey", "FilterAlarms"}, {"kPubCalFilterAttachmentsKey", "FilterAttachments"}, {"kPubCalFilterAttendeesKey", "FilterAttendees"},
	{"kPubCalFilterTitleAndNotesKey", "FilterTitleAndNotes"}, {"kPubCalPublishedLocalCalendarUUIDKey", "LocalCalendarUUID"},
	{"kREMAppBundleIdentifier", "com.apple.reminders"}, {"kReminderColorProviderIdentifier", "com.apple.reminders"},
	{"kSourceIdUniqueIdEventIdentifierSeparator", ":"}, {"kSpotlightBundleID", "com.apple.CalendarUI"}, {"kSubCalCalDAVURLKey", "SubCalCalDAVURL"},
	{"kSubCalCalendarConstraints", "SubCalCalendarConstraints"}, {"kSubCalFilterAlarmsKey", "com.apple.ical.urlsubscribe.filteralarms"},
	{"kSubCalFilterAttachmentsKey", "FilterAttachments"}, {"kSubCalFilterTasksKey", "com.apple.ical.urlsubscribe.filtertasks"},
	{"kSubCalInsecureConnectionApprovedKey", "SubCalInsecureConnectionApproved"}, {"kSubCalIsManagedByServerKey", "isManagedByServer"},
	{"kSubCalRefreshIntervalKey", "RefreshInterval"}, {"kSubCalShouldRemoveAlarms", "SubCalShouldRemoveAlarms"},
	{"kSubCalSubscriptionURLKey", "subscription_url"}, {"kSubCalTitleKey", "title"}, {"kSubCalURLSanitized", "URLSanitized"},
	{"kSubCalUseFTP", "SubCalUseFTP"},
};

static const char *const kFunctions[] = {
	"CALMajorVersionNumberFromVersion", "CalAbsoluteTimeAddGregorianUnits", "CalAbsoluteTimeGetAbsoluteTimeInCalTimeZone",
	"CalAbsoluteTimeGetAbsoluteTimeInTimeZone", "CalAbsoluteTimeGetDayOfWeek", "CalAbsoluteTimeGetDaysInMonth", "CalAbsoluteTimeGetDaysInYear",
	"CalAbsoluteTimeGetGregorianDate", "CalAbsoluteTimeGetGregorianDateForWeek", "CalAbsoluteTimeGetGregorianDateWithFallbackToDefaultTimeZone",
	"CalAbsoluteTimeGetTimeForStartOfDay", "CalAbsoluteTimeGetWeekOfYear", "CalAbsoluteTimeGetWeeksInYear", "CalAddStateCaptureBlock",
	"CalAnalyticsIsEventUsed", "CalAnalyticsSendEvent", "CalAnalyticsSendEventLazy", "CalAnalyticsTimeIntervalFromMachTimes", "CalAppNameForBundleID",
	"CalApproximateContinuousTime", "CalBooleanAsString", "CalCFTimeZoneCopyCalTimeZone", "CalCachedObjectForKeyWithCalculateBlock",
	"CalColorStringRepresentation", "CalColorsAreAlmostEqual", "CalContinuousIntervalToNSTimeInterval", "CalContinuousTime",
	"CalConvertNSIntegerToNSUInteger", "CalConvertNSUIntegerToNSInteger", "CalCopyCalendar", "CalCopyDefaultTimeZone", "CalCopyDefaultTimeZoneSetting",
	"CalCopySystemTimeZone", "CalCopyTimeZone", "CalDateTimeGetAbsoluteTime", "CalDateTimeGetGregorianDate", "CalDateTimeRelease",
	"CalDateTimeSetTimeZone", "CalDefaultTimeZoneSettingIsAutomatic", "CalDefaultTimeZoneSettingIsImplicit",
	"CalDescriptionForCalVirtualConferenceSource", "CalDoNotCallThisInitializer", "CalFlagForProfilingEnd", "CalFlagForProfilingPoint",
	"CalFlagForProfilingStart", "CalGenerateRandomDispatchQueueName", "CalGetFloatingTimeZone", "CalGetRGBAFromString", "CalGregorianDateAddDays",
	"CalGregorianDateAddUnits", "CalGregorianDateCopyDateTime", "CalGregorianDateEqualToGregorianDate", "CalGregorianDateGetAbsoluteTime",
	"CalGregorianDateGetAbsoluteTimeWithFallbackToDefaultTimeZone", "CalGregorianDateGetDayOfWeek", "CalGregorianDateGetDaysInMonth",
	"CalGregorianDateGetExtremities", "CalGregorianDateGetGregorianDateForDay", "CalGregorianDateGetGregorianDateForEndOfDay",
	"CalGregorianDateGetGregorianDateForMonth", "CalGregorianDateGetGregorianDateForYear", "CalGregorianDateGetNull", "CalGregorianDateIsExtreme",
	"CalIsReminderBridgeEnabled", "CalMonotonicTime", "CalNSTimeIntervalToContinuousInterval", "CalPerfLogEnd", "CalPerfLogPoint", "CalPerfLogStart",
	"CalRedactURLString", "CalRoundDoubleToNearestMultiple", "CalRoundToNearestMultiple", "CalRoundWithSigFigs", "CalSetDefaultTimeZone",
	"CalSetForceReminderBridgeEnabled", "CalSetSystemTimeZone", "CalSubclassShouldImplement", "CalTemporaryDirectory",
	"CalTimeIntervalConvertToNanoSeconds", "CalTimeSetOverride", "CalTimeZoneCopyCFTimeZone", "CalUnimplemented", "CalUnsignedIntDiff",
	"CalXPCErrorTypeAsString", "CalendarFoundationPerformBlockOnSharedContactStore", "CurrentLocaleExpectsMultipleFamilyNames",
	"CurrentLocaleExpectsSurnameFirst", "DisplayNameStringForIdentityWithProperties", "EKAbsoluteTimeAddGregorianDuration",
	"EKAbsoluteTimeAddGregorianUnits", "EKAbsoluteTimeGetAbsoluteTimeInTimeZone", "EKAbsoluteTimeGetDayOfWeek", "EKAbsoluteTimeGetDayOfYear",
	"EKAbsoluteTimeGetDifferenceAsGregorianUnits", "EKAbsoluteTimeGetGregorianDate", "EKAbsoluteTimeGetGregorianDateForWeekStart",
	"EKAbsoluteTimeGetWeekOfYear", "EKAddGregorianUnits", "EKCachedTimeZoneWithName", "EKDateComponentsGetDate", "EKDateGetDateComponents",
	"EKGetApexDefaultCalendarColors", "EKGetBrightonCalendarColors", "EKGetDefaultCalendarColors", "EKGetFacebookCalendarColor",
	"EKGetSnowLeopardDefaultCalendarColors", "EKGetWildcatDefaultCalendarColors", "EKGregorianComponentsGetAbsoluteTime",
	"EKGregorianDateGetAbsoluteTime", "EKGregorianDateGetAbsoluteTimeWithCFTimeZone", "EKSymbolicColorToRGBMapping", "EKWeakLinkClass",
	"EKWeakLinkStringConstant", "EKWeakLinkSymbol", "GetStaticAutoUpdatingCurrentLocale", "NSDateFromICSValueInTimeZone", "UnzipArchive",
	"_CalCompareDates", "_CalCopyTimeZone", "_CalTimeZoneForceUpdate", "_GetFormatAnd_d_FieldRangeFor_EEEd", "__CalSystemRootDirectory",
	"doURLsEmailsPhoneNumbersMatch", "mt_log_calendar_account_migration_failed", "mt_log_calendar_account_refresh_2", "mt_log_calendar_account_types",
	"mt_log_calendar_all_day_user_defined_height", "mt_log_calendar_calendaragent_memory_usage", "mt_log_calendar_deep_refresh_2",
	"mt_log_calendar_detached_with_bad_etag", "mt_log_calendar_groups_created_local_group", "mt_log_calendar_groups_has_local_group_with_data",
	"mt_log_calendar_navigation_swipe_lag", "mt_log_calendar_old_feature_usage", "mt_log_calendar_proactive_pseudoevent",
	"mt_log_calendar_proactive_pseudoevent_allday", "mt_log_calendar_proactive_pseudoevent_private", "mt_log_calendar_pseudo_event_deletions",
	"mt_log_calendar_pseudoeventconfirmations", "mt_log_calendar_put_failure", "mt_log_calendar_queue_got_stuck",
	"mt_log_calendar_reminders_scheme_usage", "mt_log_calendar_suggestions", "mt_log_calendar_time_to_leave_disabled",
	"mt_log_calendar_time_to_leave_event_disabled", "mt_log_calendar_time_to_leave_hypothesis_display_value",
	"mt_log_calendar_time_to_leave_notification_action", "mt_log_calendar_time_to_leave_suggested_event",
	"mt_log_calendar_time_to_leave_travel_notification_display_value", "mt_log_calendar_traveltime",
	"mt_log_proactive_CalendarEventTTL_calendarEventTypes", "mt_log_ranked_list", "mt_log_reminder_app_used", "mt_log_reminder_creation_v2",
	"mt_log_reminders_connected_icloud_to_car", "mt_log_reminders_creation", "mt_log_reminders_geofence", "mt_log_reminders_notification_action",
	"mt_log_usage", "timezonesAreEquivalent",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 107,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"EKMutableCalendarDate", "EKCalendarDate"},
};

static int check_implemented_functions(void)
{
	int f = 0;
	struct { id a, b; BOOL eq; } p[] = {
		{nil, nil, YES}, {nil, @"abc", NO}, {@"abc", nil, NO}, {@"abc", [NSMutableString stringWithString:@"abc"], YES},
		{@"abc", @"ABC", NO}, {@"abc", @"abd", NO}, {nil, @"", NO}, {@"", nil, NO}, {@1, @1.0, YES}, {@1, @2, NO},
	};
	for (size_t i = 0; i < sizeof(p) / sizeof(p[0]); ++i) {
		if (CalEqualObjects(p[i].a, p[i].b) != p[i].eq) { fprintf(stderr, "FAIL CalEqualObjects %zu\n", i); ++f; }
		if (i < 8 && CalEqualStrings(p[i].a, p[i].b) != p[i].eq) { fprintf(stderr, "FAIL CalEqualStrings %zu\n", i); ++f; }
	}
	NSString *u = CalGenerateUUID();
	if (![[[[NSUUID alloc] initWithUUIDString:u] autorelease] isKindOfClass:[NSUUID class]] || ![u isEqual:[u uppercaseString]] ||
	    [u isEqual:CalGenerateUUID()]) { fprintf(stderr, "FAIL CalGenerateUUID\n"); ++f; }
	NSString *q = [NSString stringWithFormat:@"%@.NSObject", [[NSBundle mainBundle] bundleIdentifier]];
	if (![CalGenerateQualifiedIdentifierWithClassAndSubdomain([NSObject class], nil) isEqual:q] ||
	    ![CalGenerateQualifiedIdentifierWithClassAndSubdomain([NSObject class], @"") isEqual:q] ||
	    ![CalGenerateQualifiedIdentifierWithClassAndSubdomain([NSObject class], @"sub") isEqual:[q stringByAppendingString:@".sub"]]) { fprintf(stderr, "FAIL qualified identifier\n"); ++f; }
	if (CalTimeInterval_OneMinuteInSeconds != 60 || CalTimeInterval_OneHourInSeconds != 60 * 60 ||
	    CalTimeInterval_OneDayInSeconds != 24 * 60 * 60 || CalTimeInterval_OneWeekInSeconds != 7 * 24 * 60 * 60) { fprintf(stderr, "FAIL time intervals\n"); ++f; }
	return f;
}

static int check_date_range(void)
{
	int f = 0;
#define WANT(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL date range: %s\n", #__VA_ARGS__); ++f; } } while (0)
	NSDate *a = [NSDate dateWithTimeIntervalSince1970:1000], *b = [NSDate dateWithTimeIntervalSince1970:4600];
	CalDateRange *r = [[[CalDateRange alloc] initWithStartDate:a endDate:b] autorelease];
	WANT([[r startDate] isEqual:a] && [[r endDate] isEqual:b] && [r duration] == 3600);
	WANT(![r containsDate:[a dateByAddingTimeInterval:-1]] && [r containsDate:a] && [r containsDate:[b dateByAddingTimeInterval:-1]]);
	WANT(![r containsDate:b] && ![r containsDate:nil]);
	CalDateRange *same = [[[CalDateRange alloc] initWithStartDate:a duration:3600] autorelease];
	WANT([r isEqual:same] && [r hash] == [same hash] && [[[r copy] autorelease] isEqual:r]);
	CalDateRange *reversed = [[[CalDateRange alloc] initWithStartDate:b endDate:a] autorelease];
	WANT([[reversed startDate] isEqual:b] && [[reversed endDate] isEqual:a] && ![reversed isEqual:r]);
	CalDateRange *open = [[[CalDateRange alloc] initWithStartDate:a endDate:nil] autorelease];
	WANT([open duration] == 0 && ![open containsDate:b] && [reversed duration] == -3600);
	CalDateRange *later = [[[CalDateRange alloc] initWithStartDate:[a dateByAddingTimeInterval:1] endDate:b] autorelease];
	WANT(![later isEqual:r] && ![r isEqual:@"x"] && [later hash] != [r hash]);
	WANT([[open startDate] isEqual:a] && ![open endDate] && ![open isEqual:r] && ![r isEqual:open]);
	WANT([[r description] isEqualToString:[NSString stringWithFormat:@"%@ - %@", a, b]]);
	for (CalDateRange *x in @[r, open]) {
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject:x];
		NSKeyedUnarchiver *u = [[[NSKeyedUnarchiver alloc] initForReadingWithData:data] autorelease];
		[u setRequiresSecureCoding:YES];
		WANT([[u decodeObjectOfClass:[CalDateRange class] forKey:NSKeyedArchiveRootObjectKey] isEqual:x]);
	}
	WANT([CalDateRange supportsSecureCoding]);
	WANT([CalDateRange conformsToProtocol:@protocol(NSCopying)] && [CalDateRange conformsToProtocol:@protocol(NSSecureCoding)]);
#undef WANT
	return f;
}

static int check_c_strings(void)
{
	const struct { const char *name, *val, *want; } s[] = {
		{"kAlarmStream", kAlarmStream, "com.apple.alarm"},
		{"kAlarmStreamDateKey", kAlarmStreamDateKey, "Date"},
		{"kCalDayStrings[0]", kCalDayStrings[0], "SU"},
		{"kCalDayStrings[1]", kCalDayStrings[1], "MO"},
		{"kCalDayStrings[2]", kCalDayStrings[2], "TU"},
		{"kCalDayStrings[3]", kCalDayStrings[3], "WE"},
		{"kCalDayStrings[4]", kCalDayStrings[4], "TH"},
		{"kCalDayStrings[5]", kCalDayStrings[5], "FR"},
		{"kCalDayStrings[6]", kCalDayStrings[6], "SA"},
	};
	int f = 0;
	for (size_t i = 0; i < sizeof(s) / sizeof(s[0]); ++i)
		if (!s[i].val || strcmp(s[i].val, s[i].want) != 0) { fprintf(stderr, "FAIL C string %s\n", s[i].name); ++f; }
	if (kCalDayStrings[7]) { fprintf(stderr, "FAIL end of kCalDayStrings\n"); ++f; }
	return f;
}

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0 && strcmp(name, "CalDateRange") != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"calfPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"calfPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"calfPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"calfPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"calfClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"calfClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"calfClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"calfClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		f += check_implemented_functions();
		f += check_c_strings();
		f += check_date_range();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL calendarfoundation_test: %d\n", f); return 1; }
		printf("PASS: calendarfoundation_test\n");
		return 0;
	}
}
