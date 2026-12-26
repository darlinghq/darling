/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARUIKIT_H
#define CALENDARUIKIT_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <IconServices/ISIcon.h>

#ifndef CALENDARUIKIT_EXPORT
#define CALENDARUIKIT_EXPORT __attribute__((visibility("default")))
#endif

CALENDARUIKIT_EXPORT @interface CUIKAccountsController : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAlarmsViewModel : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAlertAction : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAlertController : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKApplicationIconUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAttachmentDownloadController : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAttendeeHeuristics : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAttendeeUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAutocompleteUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAvailabilityDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAvailabilityUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAvatarImageRenderer : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAvatarViewController : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarAccountGrouper : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarColor : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarListSorter : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarModel : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarModelSceneState : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCalendarSpecialDayData : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKColorDeserializer : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCompositeEditor : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKConferenceUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKCreateFamilyCalendarFlowControllerManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDateFormatterCacheKey : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDateStrings : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDefaultAlarmPreferences : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDefaultIconGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDeleteCalendarsConfirmationInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDeleteCalendarsDecisionManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEditingContext : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEditingContextGroup : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEditingManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEventEditViewControllerManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEventHeuristics : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEventLoader : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKEventStoreEditor : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKFeatureAvailability : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKGroupInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKIconDrawObject : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKIntegrationAlert : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKIntegrationAlertAction : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKInterface : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKInviteeDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKLocationDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKLogSubsystem : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKMacIconGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKMessageStrings : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKNotificationConflictCache : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKNotificationConflictCacheObject : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORContentImageRequest : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORContentPayload : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORContentStrings : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORFontUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORImageUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOROccurrenceState : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOROccurrenceStateCachedLocation : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORPayloadProvider : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORStringGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKORTextDrawInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKObjectGroup : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOccurrenceCacheDataSource : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOccurrenceRenderer : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOccurrenceSet : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOccurrencesCollection : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKOverlayCalendar : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKPasteboardManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKPasteboardUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKPreferences : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSemiConstantCache : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSingleDayTimelineLayout : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSingleDayTimelineLayoutPartition : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSingleDayTimelineOccurrenceBucket : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSpanDecisionInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSplashScreenStrings : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSubscribedCalendarManager : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSubscribedCalendarUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSubscribedHolidayCalendar : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSuggestionCoalescedInfo : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKSuggestionDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTTLDescriptionGeneratorUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTextProviderUtils : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTimeIntervalTextProvider : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTimeTextProvider : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTimeToLeaveDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTodayInvalidationTimerWrapper : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTravelAdvisoryDescriptionUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKTravelAdvisoryUtilities : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUIAlarm : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUndeletedObjectRecord : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUndoableEditor : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUpdatedEventProperties : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivity : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKUserOperation : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKiCloudKVStore : NSObject @end
CALENDARUIKIT_EXPORT @interface _TtC13CalendarUIKit28LocationDescriptionGenerator : NSObject @end
CALENDARUIKIT_EXPORT @interface _TtC13CalendarUIKit34EventEditViewControllerManagerImpl : NSObject @end
CALENDARUIKIT_EXPORT @interface _TtC13CalendarUIKit49CUIKCreateFamilyCalendarFlowControllerManagerImpl : NSObject @end
CALENDARUIKIT_EXPORT @interface CUIKAlarmDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKAttendeeDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKContactDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKCreateOperation : CUIKUserOperation @end
CALENDARUIKIT_EXPORT @interface CUIKDateDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKDeleteOperation : CUIKUserOperation @end
CALENDARUIKIT_EXPORT @interface CUIKDockTileView : NSView @end
CALENDARUIKIT_EXPORT @interface CUIKEventDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKIcon : ISIcon @end
CALENDARUIKIT_EXPORT @interface CUIKNotificationDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKOccurrenceCacheSearchDataSource : CUIKOccurrenceCacheDataSource @end
CALENDARUIKIT_EXPORT @interface CUIKPhoneNumberDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKRecurrenceRuleDescriptionGenerator : CUIKDescriptionGenerator @end
CALENDARUIKIT_EXPORT @interface CUIKRevertOperation : CUIKUserOperation @end
CALENDARUIKIT_EXPORT @interface CUIKSaveOperation : CUIKUserOperation @end
CALENDARUIKIT_EXPORT @interface CUIKUndoManager : NSUndoManager @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityCalendarDate : CUIKUserActivity @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityNewEvent : CUIKUserActivity @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityRemindersListDate : CUIKUserActivity @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityRemindersListScheduled : CUIKUserActivity @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityWithSource : CUIKUserActivity @end
CALENDARUIKIT_EXPORT @interface CUIKResliceOperation : CUIKSaveOperation @end
CALENDARUIKIT_EXPORT @interface CUIKUndeleteFutureOperation : CUIKCreateOperation @end
CALENDARUIKIT_EXPORT @interface CUIKUnrevertOperation : CUIKRevertOperation @end
CALENDARUIKIT_EXPORT @interface CUIKUnsliceOperation : CUIKSaveOperation @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityCalendarEvent : CUIKUserActivityWithSource @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityRemindersListCategory : CUIKUserActivityWithSource @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityRemindersListSharedInvitation : CUIKUserActivityWithSource @end
CALENDARUIKIT_EXPORT @interface CUIKUserActivityTomorrow : CUIKUserActivityCalendarDate @end

#endif
