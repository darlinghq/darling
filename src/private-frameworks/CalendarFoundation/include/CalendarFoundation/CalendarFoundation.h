/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARFOUNDATION_H
#define CALENDARFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef CALENDARFOUNDATION_EXPORT
#define CALENDARFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

CALENDARFOUNDATION_EXPORT extern NSString * const CALAMPMFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDateWithoutYearFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDayOfWeekFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDayOfWeekWithAbbrevDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDayOfWeekWithDayOfMonthFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDayOfWeekWithFullDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevDayOfWeekWithFullDateWithoutYearFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevMonthFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALAbbrevMonthWithDay;
CALENDARFOUNDATION_EXPORT extern NSString * const CALDayOfMonthFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALDefaultAllDayAlarmOffset;
CALENDARFOUNDATION_EXPORT extern NSString * const CALDefaultFirstDayOfWeek;
CALENDARFOUNDATION_EXPORT extern NSString * const CALDefaultTimedAlarmOffset;
CALENDARFOUNDATION_EXPORT extern NSString * const CALEnableHardPocketsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CALEnabledInspectorPocketsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullDateAndTimeFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullDateWithoutYearFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullDayOfWeekFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullMonthFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullMonthWithDay;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullTimeFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullYearFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALFullYearMonth;
CALENDARFOUNDATION_EXPORT extern NSString * const CALHourFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALHourMinutesWithoutAMPMFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALHourWithoutAMPMFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALLongDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALLongDayOfWeekAbbrevDateWithoutYearFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALLongDayOfWeekWithDayOfMonthFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefAddHolidayCalendar;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefCrashImmediatelyUponException;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefDefaultAlarmsEnabled;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefDisplayBirthdaysCalendar;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefLastTruthFileMigrationVersion;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefOverlayCalendarIdentifier;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPreferences_overlayCalendarChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CALPrefiCalVersionKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CALShortDateAndTimeFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALShortDateFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CALShortMonthWithDay;
CALENDARFOUNDATION_EXPORT extern NSString * const CALShortTimeFormat;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountActiveChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountAuthenticatedChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountCreationDateChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountCredentialChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountDescriptionChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountEnabledDataclassesChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountIdentifierChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountIdentifierKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountOwningBundleIDChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountParentAccountIdentifierChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVAttachmentDownloadHasTakenPlace;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVCollectionSetName;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVLocalDataMigrationHasTakenPlace;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVPrincipalIsManuallyConfigured;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVPrincipalPath;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVSkipCredentialVerification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVSyncHasTakenPlace;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVUseKerberos;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyCalDAVWebServicesRecordGUID;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyDelegatePrincipalIsWriteable;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyDelegatePrincipalTitle;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyExchangeUseExternalURL;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyMainPrincipalUID;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyPrincipalIsDelegate;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyPrincipals;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyPushDisabled;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountPropertyRefreshInterval;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountProvisionedDataclassesChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountSupportsAuthenticationChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountTypeChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountUsernameChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountVisibleChangedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalAccountsCredentialsChanged;
CALENDARFOUNDATION_EXPORT extern NSString * const CalBlockListCacheUpdatedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalBlockListUpdatedEmailsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalBlockListUpdatedPhonesKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalChronometryTodayChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalContactsProviderHistoryToken;
CALENDARFOUNDATION_EXPORT extern NSString * const CalDAVQueueOperationEndedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalDAVSessionDebugFailedOperationsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalDAVSessionDebugOperationsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalDAVSessionDebugQueueStoppedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalDAVSessionErrorNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalExchangeErrorDomain;
CALENDARFOUNDATION_EXPORT extern NSString * const CalExchangeQueueOperationEndedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalExchangeSessionDebugOfflineKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalExchangeSessionDebugOperationsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalExchangeSessionErrorNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalFoundationPreferencesNotification_DefaultEventDuration;
CALENDARFOUNDATION_EXPORT extern NSString * const CalGregorianGMTCalendarKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalHolidayAccountEnabledChanged;
CALENDARFOUNDATION_EXPORT extern NSString * const CalLocationAuthorizationBundleIdentifierKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalLocationAuthorizationBundleKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalLocationAuthorizationChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalLocationErrorDomain;
CALENDARFOUNDATION_EXPORT extern NSString * const CalLocationPredictionErrorDomain;
CALENDARFOUNDATION_EXPORT extern NSString * const CalMeCardChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalOAuth2Type;
CALENDARFOUNDATION_EXPORT extern NSString * const CalOAuthType;
CALENDARFOUNDATION_EXPORT extern NSString * const CalRouteType_Bicycle;
CALENDARFOUNDATION_EXPORT extern NSString * const CalRouteType_Driving;
CALENDARFOUNDATION_EXPORT extern NSString * const CalRouteType_Transit;
CALENDARFOUNDATION_EXPORT extern NSString * const CalRouteType_Walking;
CALENDARFOUNDATION_EXPORT extern NSString * const CalSessionDebugErrorKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalSessionDebugIntervalKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalSessionDebugStatusKey;
CALENDARFOUNDATION_EXPORT extern NSString * const CalSubscriptionSessionErrorNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const CalendarAgentOSXBundleID;
CALENDARFOUNDATION_EXPORT extern NSString * const CalendarOSXBundleID;
CALENDARFOUNDATION_EXPORT extern NSString * const QueueChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const QueueStartedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const QueueStoppedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const RemindersOSXBundleID;
CALENDARFOUNDATION_EXPORT extern NSString * const URLForNoMail;
CALENDARFOUNDATION_EXPORT extern NSString * const URLForNoTel;
CALENDARFOUNDATION_EXPORT extern NSString * const URLSchemeEmailAddress;
CALENDARFOUNDATION_EXPORT extern NSString * const URLSchemePhoneNumber;
CALENDARFOUNDATION_EXPORT extern NSString * const iCalInvitationNotificationsDisabledKey;
CALENDARFOUNDATION_EXPORT extern NSString * const iCalSharedCalendarNotificationsDisabledKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalAttachmentContainerName;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalBirthdayDefaultAlarmChangedNote;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalCalendarBundleIdentifier;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalCalendarDatabaseFileName;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalCalendarGroupContainerIdentifier;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVCalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVCalendarConstraintsNoComments;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVCalendarConstraintsNoSchedule;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVCalendarConstraintsNoScheduleNoComments;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVMainPrincipalUID;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVMobileAccountIsDelegate;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVPrincipalsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalDAVSubscribedCalendars;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalMockCalendarDataContainerDirectoryName;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalReminderMigrationAuthor;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalSignificantTimeChangeNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalSystemTimeZoneKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZoneChangedNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZoneCityArrayPrefKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZoneKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZonePrefAutoKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZonePrefChosenKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCalTimeZonePrefKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kCompactMonthEventIntegerBased;
CALENDARFOUNDATION_EXPORT extern NSString * const kCompactMonthEventUseAllSpace;
CALENDARFOUNDATION_EXPORT extern NSString * const kCompactMonthShowEventsSummaryDividers;
CALENDARFOUNDATION_EXPORT extern NSString * const kCompactMonthSortSummaryWithTime;
CALENDARFOUNDATION_EXPORT extern NSString * const kDAAccountHostKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kDAAccountIgnoreAuthenticatedProperty;
CALENDARFOUNDATION_EXPORT extern NSString * const kDAAccountUseSSLKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kEAS12CalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kEAS14CalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kEAS161CalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kEAS16CalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kEAS25CalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kEKEventSuggestedEventIsEligibleForNotification;
CALENDARFOUNDATION_EXPORT extern NSString * const kEKEventSuggestedEventSavedFromSyncKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kEventEditorStyle;
CALENDARFOUNDATION_EXPORT extern NSString * const kEventInspectorStyle;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangeMainPrincipalKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangePrincipalIsDelegateKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangePrincipalMailboxKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangePrincipalNameKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangePrincipalTitleKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kExchangePrincipalsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kFutureLimitedCalDAVCalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kFutureLimitedCalDAVCalendarConstraintsNoComments;
CALENDARFOUNDATION_EXPORT extern NSString * const kFutureLimitedCalDAVCalendarConstraintsNoSchedule;
CALENDARFOUNDATION_EXPORT extern NSString * const kFutureLimitedCalDAVCalendarConstraintsNoScheduleNoComments;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAPSEnv;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAPSSubscriptionURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAPSTopic;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountCalendarHomeURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountDropBoxURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountInboxCTag;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountInboxURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountNotificationCollectionCTag;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountNotificationCollectionURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVAccountOutboxURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVCalendarHomePushKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVCanCreateCalendars;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVDefaultCalendarURL;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVFullName;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVIsDelegate;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVIsEnabled;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVIsExpandPropertyReportSupported;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVIsWritable;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVNotificationsURLString;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVPreferredCalendarUserAddresses;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVPreferredCalendarUserAddressesPerCalendar;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVPrincipalPath;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVPrincipalUID;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVPushTransports;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVQuotaFreeBytes;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVSupportedCalendarComponentSets;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVSupportsCalendarUserSearch;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVSupportsFreebusy;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVSupportsPush;
CALENDARFOUNDATION_EXPORT extern NSString * const kMobileCalDAVSupportsSyncToken;
CALENDARFOUNDATION_EXPORT extern NSString * const kPreferenceDomain;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalAutomaticallyPublishChangesKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalCalendarNameKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalFilterAlarmsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalFilterAttachmentsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalFilterAttendeesKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalFilterTitleAndNotesKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kPubCalPublishedLocalCalendarUUIDKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kREMAppBundleIdentifier;
CALENDARFOUNDATION_EXPORT extern NSString * const kReminderColorProviderIdentifier;
CALENDARFOUNDATION_EXPORT extern NSString * const kSourceIdUniqueIdEventIdentifierSeparator;
CALENDARFOUNDATION_EXPORT extern NSString * const kSpotlightBundleID;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalCalDAVURLKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalCalendarConstraints;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalFilterAlarmsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalFilterAttachmentsKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalFilterTasksKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalInsecureConnectionApprovedKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalIsManagedByServerKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalRefreshIntervalKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalShouldRemoveAlarms;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalSubscriptionURLKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalTitleKey;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalURLSanitized;
CALENDARFOUNDATION_EXPORT extern NSString * const kSubCalUseFTP;

/* GUESS: signatures unknown. */
CALENDARFOUNDATION_EXPORT void *CALMajorVersionNumberFromVersion(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeAddGregorianUnits(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetAbsoluteTimeInCalTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetAbsoluteTimeInTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetDayOfWeek(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetDaysInMonth(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetDaysInYear(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetGregorianDate(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetGregorianDateForWeek(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetGregorianDateWithFallbackToDefaultTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetTimeForStartOfDay(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetWeekOfYear(void);
CALENDARFOUNDATION_EXPORT void *CalAbsoluteTimeGetWeeksInYear(void);
CALENDARFOUNDATION_EXPORT void *CalAddStateCaptureBlock(void);
CALENDARFOUNDATION_EXPORT void *CalAnalyticsIsEventUsed(void);
CALENDARFOUNDATION_EXPORT void *CalAnalyticsSendEvent(void);
CALENDARFOUNDATION_EXPORT void *CalAnalyticsSendEventLazy(void);
CALENDARFOUNDATION_EXPORT void *CalAnalyticsTimeIntervalFromMachTimes(void);
CALENDARFOUNDATION_EXPORT void *CalAppNameForBundleID(void);
CALENDARFOUNDATION_EXPORT void *CalApproximateContinuousTime(void);
CALENDARFOUNDATION_EXPORT void *CalBooleanAsString(void);
CALENDARFOUNDATION_EXPORT void *CalCFTimeZoneCopyCalTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalCachedObjectForKeyWithCalculateBlock(void);
CALENDARFOUNDATION_EXPORT void *CalColorStringRepresentation(void);
CALENDARFOUNDATION_EXPORT void *CalColorsAreAlmostEqual(void);
CALENDARFOUNDATION_EXPORT void *CalContinuousIntervalToNSTimeInterval(void);
CALENDARFOUNDATION_EXPORT void *CalContinuousTime(void);
CALENDARFOUNDATION_EXPORT void *CalConvertNSIntegerToNSUInteger(void);
CALENDARFOUNDATION_EXPORT void *CalConvertNSUIntegerToNSInteger(void);
CALENDARFOUNDATION_EXPORT void *CalCopyCalendar(void);
CALENDARFOUNDATION_EXPORT void *CalCopyDefaultTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalCopyDefaultTimeZoneSetting(void);
CALENDARFOUNDATION_EXPORT void *CalCopySystemTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalCopyTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalDateTimeGetAbsoluteTime(void);
CALENDARFOUNDATION_EXPORT void *CalDateTimeGetGregorianDate(void);
CALENDARFOUNDATION_EXPORT void *CalDateTimeRelease(void);
CALENDARFOUNDATION_EXPORT void *CalDateTimeSetTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalDefaultTimeZoneSettingIsAutomatic(void);
CALENDARFOUNDATION_EXPORT void *CalDefaultTimeZoneSettingIsImplicit(void);
CALENDARFOUNDATION_EXPORT void *CalDescriptionForCalVirtualConferenceSource(void);
CALENDARFOUNDATION_EXPORT void *CalDoNotCallThisInitializer(void);
CALENDARFOUNDATION_EXPORT BOOL CalEqualObjects(id a, id b);
CALENDARFOUNDATION_EXPORT BOOL CalEqualStrings(NSString *a, NSString *b);
CALENDARFOUNDATION_EXPORT void *CalFlagForProfilingEnd(void);
CALENDARFOUNDATION_EXPORT void *CalFlagForProfilingPoint(void);
CALENDARFOUNDATION_EXPORT void *CalFlagForProfilingStart(void);
CALENDARFOUNDATION_EXPORT NSString *CalGenerateQualifiedIdentifierWithClassAndSubdomain(Class cls, NSString *subdomain);
CALENDARFOUNDATION_EXPORT void *CalGenerateRandomDispatchQueueName(void);
CALENDARFOUNDATION_EXPORT NSString *CalGenerateUUID(void);
CALENDARFOUNDATION_EXPORT void *CalGetFloatingTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalGetRGBAFromString(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateAddDays(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateAddUnits(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateCopyDateTime(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateEqualToGregorianDate(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetAbsoluteTime(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetAbsoluteTimeWithFallbackToDefaultTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetDayOfWeek(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetDaysInMonth(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetExtremities(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetGregorianDateForDay(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetGregorianDateForEndOfDay(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetGregorianDateForMonth(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetGregorianDateForYear(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateGetNull(void);
CALENDARFOUNDATION_EXPORT void *CalGregorianDateIsExtreme(void);
CALENDARFOUNDATION_EXPORT void *CalIsReminderBridgeEnabled(void);
CALENDARFOUNDATION_EXPORT void *CalMonotonicTime(void);
CALENDARFOUNDATION_EXPORT void *CalNSTimeIntervalToContinuousInterval(void);
CALENDARFOUNDATION_EXPORT void *CalPerfLogEnd(void);
CALENDARFOUNDATION_EXPORT void *CalPerfLogPoint(void);
CALENDARFOUNDATION_EXPORT void *CalPerfLogStart(void);
CALENDARFOUNDATION_EXPORT void *CalRedactURLString(void);
CALENDARFOUNDATION_EXPORT void *CalRoundDoubleToNearestMultiple(void);
CALENDARFOUNDATION_EXPORT void *CalRoundToNearestMultiple(void);
CALENDARFOUNDATION_EXPORT void *CalRoundWithSigFigs(void);
CALENDARFOUNDATION_EXPORT void *CalSetDefaultTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalSetForceReminderBridgeEnabled(void);
CALENDARFOUNDATION_EXPORT void *CalSetSystemTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalSubclassShouldImplement(void);
CALENDARFOUNDATION_EXPORT void *CalTemporaryDirectory(void);
CALENDARFOUNDATION_EXPORT void *CalTimeIntervalConvertToNanoSeconds(void);
CALENDARFOUNDATION_EXPORT void *CalTimeSetOverride(void);
CALENDARFOUNDATION_EXPORT void *CalTimeZoneCopyCFTimeZone(void);
CALENDARFOUNDATION_EXPORT void *CalUnimplemented(void);
CALENDARFOUNDATION_EXPORT void *CalUnsignedIntDiff(void);
CALENDARFOUNDATION_EXPORT void *CalXPCErrorTypeAsString(void);
CALENDARFOUNDATION_EXPORT void *CalendarFoundationPerformBlockOnSharedContactStore(void);
CALENDARFOUNDATION_EXPORT void *CurrentLocaleExpectsMultipleFamilyNames(void);
CALENDARFOUNDATION_EXPORT void *CurrentLocaleExpectsSurnameFirst(void);
CALENDARFOUNDATION_EXPORT void *DisplayNameStringForIdentityWithProperties(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeAddGregorianDuration(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeAddGregorianUnits(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetAbsoluteTimeInTimeZone(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetDayOfWeek(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetDayOfYear(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetDifferenceAsGregorianUnits(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetGregorianDate(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetGregorianDateForWeekStart(void);
CALENDARFOUNDATION_EXPORT void *EKAbsoluteTimeGetWeekOfYear(void);
CALENDARFOUNDATION_EXPORT void *EKAddGregorianUnits(void);
CALENDARFOUNDATION_EXPORT void *EKCachedTimeZoneWithName(void);
CALENDARFOUNDATION_EXPORT void *EKDateComponentsGetDate(void);
CALENDARFOUNDATION_EXPORT void *EKDateGetDateComponents(void);
CALENDARFOUNDATION_EXPORT void *EKGetApexDefaultCalendarColors(void);
CALENDARFOUNDATION_EXPORT void *EKGetBrightonCalendarColors(void);
CALENDARFOUNDATION_EXPORT void *EKGetDefaultCalendarColors(void);
CALENDARFOUNDATION_EXPORT void *EKGetFacebookCalendarColor(void);
CALENDARFOUNDATION_EXPORT void *EKGetSnowLeopardDefaultCalendarColors(void);
CALENDARFOUNDATION_EXPORT void *EKGetWildcatDefaultCalendarColors(void);
CALENDARFOUNDATION_EXPORT void *EKGregorianComponentsGetAbsoluteTime(void);
CALENDARFOUNDATION_EXPORT void *EKGregorianDateGetAbsoluteTime(void);
CALENDARFOUNDATION_EXPORT void *EKGregorianDateGetAbsoluteTimeWithCFTimeZone(void);
CALENDARFOUNDATION_EXPORT void *EKSymbolicColorToRGBMapping(void);
CALENDARFOUNDATION_EXPORT void *EKWeakLinkClass(void);
CALENDARFOUNDATION_EXPORT void *EKWeakLinkStringConstant(void);
CALENDARFOUNDATION_EXPORT void *EKWeakLinkSymbol(void);
CALENDARFOUNDATION_EXPORT void *GetStaticAutoUpdatingCurrentLocale(void);
CALENDARFOUNDATION_EXPORT void *NSDateFromICSValueInTimeZone(void);
CALENDARFOUNDATION_EXPORT void *UnzipArchive(void);
CALENDARFOUNDATION_EXPORT void *_CalCompareDates(void);
CALENDARFOUNDATION_EXPORT void *_CalCopyTimeZone(void);
CALENDARFOUNDATION_EXPORT void *_CalTimeZoneForceUpdate(void);
CALENDARFOUNDATION_EXPORT void *_GetFormatAnd_d_FieldRangeFor_EEEd(void);
CALENDARFOUNDATION_EXPORT void *__CalSystemRootDirectory(void);
CALENDARFOUNDATION_EXPORT void *doURLsEmailsPhoneNumbersMatch(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_account_migration_failed(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_account_refresh_2(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_account_types(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_all_day_user_defined_height(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_calendaragent_memory_usage(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_deep_refresh_2(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_detached_with_bad_etag(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_groups_created_local_group(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_groups_has_local_group_with_data(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_navigation_swipe_lag(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_old_feature_usage(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_proactive_pseudoevent(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_proactive_pseudoevent_allday(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_proactive_pseudoevent_private(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_pseudo_event_deletions(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_pseudoeventconfirmations(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_put_failure(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_queue_got_stuck(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_reminders_scheme_usage(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_suggestions(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_disabled(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_event_disabled(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_hypothesis_display_value(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_notification_action(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_suggested_event(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_time_to_leave_travel_notification_display_value(void);
CALENDARFOUNDATION_EXPORT void *mt_log_calendar_traveltime(void);
CALENDARFOUNDATION_EXPORT void *mt_log_proactive_CalendarEventTTL_calendarEventTypes(void);
CALENDARFOUNDATION_EXPORT void *mt_log_ranked_list(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminder_app_used(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminder_creation_v2(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminders_connected_icloud_to_car(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminders_creation(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminders_geofence(void);
CALENDARFOUNDATION_EXPORT void *mt_log_reminders_notification_action(void);
CALENDARFOUNDATION_EXPORT void *mt_log_usage(void);
CALENDARFOUNDATION_EXPORT void *timezonesAreEquivalent(void);

CALENDARFOUNDATION_EXPORT NSInteger CALPreferenceMajorVersion(void);

@interface NSDate (CalendarFoundation)
+ (NSDate *)CalSimulatedDateForNow;
@end

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CALENDARFOUNDATION_EXPORT extern const void *CALPreferenceMajorVersion_WeekStartMigration;
CALENDARFOUNDATION_EXPORT extern const void *CALWIDGET_MAX_DAYS_PER_ENTRY;
CALENDARFOUNDATION_EXPORT extern const double CalTimeInterval_OneDayInSeconds;
CALENDARFOUNDATION_EXPORT extern const double CalTimeInterval_OneHourInSeconds;
CALENDARFOUNDATION_EXPORT extern const double CalTimeInterval_OneMinuteInSeconds;
CALENDARFOUNDATION_EXPORT extern const double CalTimeInterval_OneWeekInSeconds;
CALENDARFOUNDATION_EXPORT extern const char *const kAlarmStream;
CALENDARFOUNDATION_EXPORT extern const char *const kAlarmStreamDateKey;
CALENDARFOUNDATION_EXPORT extern const unsigned char kCalDateDistantFuture[32];
CALENDARFOUNDATION_EXPORT extern const unsigned char kCalDateDistantPast[32];
CALENDARFOUNDATION_EXPORT extern const unsigned char kCalDateInvalid[32];
CALENDARFOUNDATION_EXPORT extern const char *const kCalDayStrings[8];
CALENDARFOUNDATION_EXPORT extern const unsigned char kCalRecurrenceByDayItemArrayCallbacks[64];
CALENDARFOUNDATION_EXPORT extern const void *kCalTimeSensitiveIntervalForFocus;

CALENDARFOUNDATION_EXPORT @interface CalABCReporter : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAccountErrorSeverity : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAccountUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAccountsProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAccumulatingQueue : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAppleConferenceFormat : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAsyncBlockQueue : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalAttachmentUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalBlockListWrapper : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCFPreferencesStore : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCalendarConstraints : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCancelableDispatchBlock : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCancelablePerformSelector : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCancelableRunLoopPerformBlock : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCancellableSearch : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCancellationTokenSource : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalChangeHistoryCollector : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalChronometry : NSObject
+ (NSCalendar *)activeCalendar;
- (NSCalendar *)activeCalendar;
@end
CALENDARFOUNDATION_EXPORT @interface CalCompatibility : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceDeserializationResult : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferencePersistence : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceURLDetector : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceUtilities : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalContactsProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCrashReporter : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDarwinNotificationListener : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDateLocalization : NSObject
+ (BOOL)uses24HourTime;
- (BOOL)uses24HourTime;
@end
// From startDate up to, but not including, endDate. Accepts nil dates and an end before the start.
CALENDARFOUNDATION_EXPORT @interface CalDateRange : NSObject <NSCopying, NSSecureCoding> {
@private
	NSDate *_startDate, *_endDate;
}
@property (nonatomic, readonly, copy) NSDate *startDate;
@property (nonatomic, readonly, copy) NSDate *endDate;
@property (nonatomic, readonly) NSTimeInterval duration;
+ (instancetype)rangeWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate;
- (instancetype)initWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate;
- (instancetype)initWithStartDate:(NSDate *)startDate duration:(NSTimeInterval)duration;
- (BOOL)containsDate:(NSDate *)date;
@end
CALENDARFOUNDATION_EXPORT @interface CalDefaultDictionary : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDefaults : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDescriptionBuilder : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDeviceLockObserver : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDisjointDateRange : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDispatchQueueAsyncBlockPerformer : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDistributedNotificationCenter : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDistributedNotificationHandler : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalEmailProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalEntitlementsVerifier : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalFileSensor : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalFloatingDateHelper : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalFoundationBundle : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalFoundationLogSubsystem : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalFoundationPreferences : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalGeocoder : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalGoogleConferenceFormat : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalGrantedDelegate : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalHolidayAccountUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalIdleTimer : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalInMemoryBlockList : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLazyCreateUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLimitingQueue : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocalizedCalendarTitles : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocation : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationAuthorization : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationAuthorizationStatus : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationBundle : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationManager : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationManagerDelegate : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalLocationPrediction : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalMemorySensor : NSObject
- (instancetype)initWithMonitorInterval:(NSTimeInterval)interval;
@end
CALENDARFOUNDATION_EXPORT @interface CalMessageTracer : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalMockCalendarDataContainerInfo : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalMockCalendarDataContainerProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalMockPreferenceStore : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalNSDateProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalNWideQueue : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalOpenFileURLWrapper : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalPerformSelectorAsyncBlockPerformer : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalPersonNameComponentsFormatter : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalPersonaUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalPreferences : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalProxyUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalRateLimitingQueue : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalRecurrenceDayOfWeek : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalRecurrenceGenerator : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalRecurrenceRuleDescriptionGenerator : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalRoute : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalScriptSecurityPolicy : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSigTermCancellableTask : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSignalSensor : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSpotlightPendingSearch : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSpotlightQueryController : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSpotlightQueryResult : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalStopwatch : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalStructuredDataArchiver : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSubscribedCalendarAccountUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSubscribedCalendarExternalRepresentation : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSuggestionsProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalSystemInformation : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalTimeIntervalLocalization : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalUMCalendarDataContainerInfo : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalUMCalendarDataContainerProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalVirtualConference : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalVirtualConferenceJoinMethod : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalWeakWrapperProxyObject : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalWellKnownPaths : NSObject
+ (NSString *)calendarFileHandlerPath;
- (NSString *)calendarFileHandlerPath;
@end
CALENDARFOUNDATION_EXPORT @interface CalWidgetUtils : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalendarColors : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CaliCalendarAnonymizer : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CaliCalendarPRODID : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKCalendarDate : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKFoundInAppsEventTracker : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKSuggestionsServiceLogger : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKTTLEventTracker : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKTimeZone : NSObject @end
CALENDARFOUNDATION_EXPORT @interface StateData : NSObject @end
CALENDARFOUNDATION_EXPORT @interface EKMutableCalendarDate : EKCalendarDate @end

#endif
