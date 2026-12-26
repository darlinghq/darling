/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarUIKit/CalendarUIKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarUIKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void CalendarUIKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARUIKIT_FWD_CLASS(Cls) \
	CALENDARUIKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarUIKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarUIKitForwardInvocation(self, inv); } \
	@end

CALENDARUIKIT_FWD_CLASS(CUIKAccountsController)
CALENDARUIKIT_FWD_CLASS(CUIKAlarmsViewModel)
CALENDARUIKIT_FWD_CLASS(CUIKAlertAction)
CALENDARUIKIT_FWD_CLASS(CUIKAlertController)
CALENDARUIKIT_FWD_CLASS(CUIKApplicationIconUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKAttachmentDownloadController)
CALENDARUIKIT_FWD_CLASS(CUIKAttendeeHeuristics)
CALENDARUIKIT_FWD_CLASS(CUIKAttendeeUtils)
CALENDARUIKIT_FWD_CLASS(CUIKAutocompleteUtils)
CALENDARUIKIT_FWD_CLASS(CUIKAvailabilityDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKAvailabilityUtils)
CALENDARUIKIT_FWD_CLASS(CUIKAvatarImageRenderer)
CALENDARUIKIT_FWD_CLASS(CUIKAvatarViewController)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarAccountGrouper)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarColor)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarInfo)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarListSorter)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarModel)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarModelSceneState)
CALENDARUIKIT_FWD_CLASS(CUIKCalendarSpecialDayData)
CALENDARUIKIT_FWD_CLASS(CUIKColorDeserializer)
CALENDARUIKIT_FWD_CLASS(CUIKCompositeEditor)
CALENDARUIKIT_FWD_CLASS(CUIKConferenceUtils)
CALENDARUIKIT_FWD_CLASS(CUIKCreateFamilyCalendarFlowControllerManager)
CALENDARUIKIT_FWD_CLASS(CUIKDateFormatterCacheKey)
CALENDARUIKIT_FWD_CLASS(CUIKDateStrings)
CALENDARUIKIT_FWD_CLASS(CUIKDefaultAlarmPreferences)
CALENDARUIKIT_FWD_CLASS(CUIKDefaultIconGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKDeleteCalendarsConfirmationInfo)
CALENDARUIKIT_FWD_CLASS(CUIKDeleteCalendarsDecisionManager)
CALENDARUIKIT_FWD_CLASS(CUIKDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKEditingContext)
CALENDARUIKIT_FWD_CLASS(CUIKEditingContextGroup)
CALENDARUIKIT_FWD_CLASS(CUIKEditingManager)
CALENDARUIKIT_FWD_CLASS(CUIKEventEditViewControllerManager)
CALENDARUIKIT_FWD_CLASS(CUIKEventHeuristics)
CALENDARUIKIT_FWD_CLASS(CUIKEventLoader)
CALENDARUIKIT_FWD_CLASS(CUIKEventStoreEditor)
CALENDARUIKIT_FWD_CLASS(CUIKFeatureAvailability)
CALENDARUIKIT_FWD_CLASS(CUIKGroupInfo)
CALENDARUIKIT_FWD_CLASS(CUIKIconDrawObject)
CALENDARUIKIT_FWD_CLASS(CUIKIntegrationAlert)
CALENDARUIKIT_FWD_CLASS(CUIKIntegrationAlertAction)
CALENDARUIKIT_FWD_CLASS(CUIKInterface)
CALENDARUIKIT_FWD_CLASS(CUIKInviteeDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKLocationDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKLogSubsystem)
CALENDARUIKIT_FWD_CLASS(CUIKMacIconGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKMessageStrings)
CALENDARUIKIT_FWD_CLASS(CUIKNotificationConflictCache)
CALENDARUIKIT_FWD_CLASS(CUIKNotificationConflictCacheObject)
CALENDARUIKIT_FWD_CLASS(CUIKORContentImageRequest)
CALENDARUIKIT_FWD_CLASS(CUIKORContentPayload)
CALENDARUIKIT_FWD_CLASS(CUIKORContentStrings)
CALENDARUIKIT_FWD_CLASS(CUIKORFontUtils)
CALENDARUIKIT_FWD_CLASS(CUIKORImageUtils)
CALENDARUIKIT_FWD_CLASS(CUIKOROccurrenceState)
CALENDARUIKIT_FWD_CLASS(CUIKOROccurrenceStateCachedLocation)
CALENDARUIKIT_FWD_CLASS(CUIKORPayloadProvider)
CALENDARUIKIT_FWD_CLASS(CUIKORStringGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKORTextDrawInfo)
CALENDARUIKIT_FWD_CLASS(CUIKObjectGroup)
CALENDARUIKIT_FWD_CLASS(CUIKOccurrenceCacheDataSource)
CALENDARUIKIT_FWD_CLASS(CUIKOccurrenceRenderer)
CALENDARUIKIT_FWD_CLASS(CUIKOccurrenceSet)
CALENDARUIKIT_FWD_CLASS(CUIKOccurrencesCollection)
CALENDARUIKIT_FWD_CLASS(CUIKOverlayCalendar)
CALENDARUIKIT_FWD_CLASS(CUIKPasteboardManager)
CALENDARUIKIT_FWD_CLASS(CUIKUserOperation)
CALENDARUIKIT_FWD_CLASS(CUIKAlarmDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKAttendeeDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKContactDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKCreateOperation)
CALENDARUIKIT_FWD_CLASS(CUIKDateDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKDeleteOperation)
CALENDARUIKIT_FWD_CLASS(CUIKDockTileView)
CALENDARUIKIT_FWD_CLASS(CUIKEventDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKIcon)
CALENDARUIKIT_FWD_CLASS(CUIKNotificationDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKOccurrenceCacheSearchDataSource)

#undef CALENDARUIKIT_FWD_CLASS
