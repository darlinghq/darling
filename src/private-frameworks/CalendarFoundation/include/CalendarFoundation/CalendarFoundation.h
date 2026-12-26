/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARFOUNDATION_H
#define CALENDARFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef CALENDARFOUNDATION_EXPORT
#define CALENDARFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

CALENDARFOUNDATION_EXPORT extern NSString * const CALAMPMFormat;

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
CALENDARFOUNDATION_EXPORT @interface CalChronometry : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCompatibility : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceDeserializationResult : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferencePersistence : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceURLDetector : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalConferenceUtilities : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalContactsProvider : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalCrashReporter : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDarwinNotificationListener : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDateLocalization : NSObject @end
CALENDARFOUNDATION_EXPORT @interface CalDateRange : NSObject @end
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
CALENDARFOUNDATION_EXPORT @interface CalMemorySensor : NSObject @end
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
CALENDARFOUNDATION_EXPORT @interface CalWellKnownPaths : NSObject @end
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
