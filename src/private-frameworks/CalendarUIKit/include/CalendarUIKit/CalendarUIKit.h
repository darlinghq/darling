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
CALENDARUIKIT_EXPORT @interface CUIKUserOperation : NSObject @end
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

#endif
