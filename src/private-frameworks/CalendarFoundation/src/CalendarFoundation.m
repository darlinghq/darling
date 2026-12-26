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

static inline void CalendarFoundationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARFOUNDATION_FWD_CLASS(Cls) \
	CALENDARFOUNDATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarFoundationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarFoundationForwardInvocation(self, inv); } \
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
CALENDARFOUNDATION_FWD_CLASS(CalChronometry)
CALENDARFOUNDATION_FWD_CLASS(CalCompatibility)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceDeserializationResult)
CALENDARFOUNDATION_FWD_CLASS(CalConferencePersistence)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceURLDetector)
CALENDARFOUNDATION_FWD_CLASS(CalConferenceUtilities)
CALENDARFOUNDATION_FWD_CLASS(CalContactsProvider)
CALENDARFOUNDATION_FWD_CLASS(CalCrashReporter)
CALENDARFOUNDATION_FWD_CLASS(CalDarwinNotificationListener)
CALENDARFOUNDATION_FWD_CLASS(CalDateLocalization)
CALENDARFOUNDATION_FWD_CLASS(CalDateRange)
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
CALENDARFOUNDATION_FWD_CLASS(CalMemorySensor)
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
CALENDARFOUNDATION_FWD_CLASS(CalWellKnownPaths)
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
