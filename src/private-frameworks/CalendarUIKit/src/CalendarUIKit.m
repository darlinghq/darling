/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarUIKit/CalendarUIKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarUIKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALENDARUIKIT_EXPORT NSString * const CUIKAlarmsViewModelTTLLocationStatusChangedNotification = @"CUIKAlarmsViewModelTTLLocationStatusChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKAllDaySymbolName = @"calendar.circle.fill";
CALENDARUIKIT_EXPORT NSString * const CUIKBirthdaySymbolName = @"gift.circle.fill";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarDataSourceSearchResultsAvailableNotification = @"CalendarDataSourceSearchResultsAvailable";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelAccountErrorCountChangedNotification = @"CalendarModelAccountErrorCountChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelAccountsInInitialSyncCountChangedNotification = @"CalendarModelAccountsInInitialSyncCountChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelBlacklistedNotification = @"CalendarModelBlacklistedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelCachedOccurrencesChangedNotification = @"CalendarModelCachedOccurrencesChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelCalendarsChangedNotification = @"CalendarModelCalendarsChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification = @"CalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDayListDisplaySettingChangedNotification = @"CalendarModelDayListDisplaySettingChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDelegatesChangedNotification = @"CalendarModelDelegatesChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDidUnlockNotification = @"CalendarModelDidUnlockNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedFilteredAllKey = @"CalendarModelDisplayedOccurrencesChangedFilteredAllKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification = @"CalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedGenerationKey = @"CalendarModelDisplayedOccurrencesChangedGenerationKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedNotification = @"CalendarModelDisplayedOccurrencesChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedRangeEndKey = @"CalendarModelDisplayedOccurrencesChangedRangeEndKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelDisplayedOccurrencesChangedRangeStartKey = @"CalendarModelDisplayedOccurrencesChangedRangeStartKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelFilterChangedNotification = @"CalendarModelFilterChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelFocusModeConfigurationChangedNotification = @"CalendarModelFocusModeConfigurationChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelIdentityChangedNotification = @"CalendarModelIdentityChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelIgnoredErrorsChangedNotification = @"CalendarModelIgnoredErrorsChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelMonthDividedDisplaySettingChangedNotification = @"CalendarModelMonthDividedDisplaySettingChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelNotificationCountsChangedNotification = @"CalendarModelNotificationCountsChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelNotificationsChangedNotification = @"CalendarModelNotificationsChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSearchResultsAvailableNotification = @"CalendarModelSearchResultsAvailable";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSelectedAttendeeChangedNotification = @"CalendarModelSelectedAttendeeChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSelectedDateChangedNotification = @"CalendarModelSelectedDateChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSelectedOccurrencesChangedNotification = @"CalendarModelSelectedOccurrencesChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSignificantTimeChangeNotification = @"CalendarModelSignificantTimeChangeNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelSignificantTimeChangeNotificationDayChangedKey = @"CalendarModelSignificantTimeChangeNotificationDayChangedKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelTimeZoneChangedNotification = @"CalendarModelTimeZoneChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelTwoDayDisplaySettingChangedNotification = @"CalendarModelTwoDayDisplaySettingChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotification = @"CalendarModelVisibleCalendarPreferenceRequiresSavingNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey = @"CalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey";
CALENDARUIKIT_EXPORT NSString * const CUIKCompletedReminderSymbolName = @"circle.inset.filled";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge = @"CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityExtraExtraLarge = @"CUIKContentSizeCategoryAccessibilityExtraExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityExtraLarge = @"CUIKContentSizeCategoryAccessibilityExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityLarge = @"CUIKContentSizeCategoryAccessibilityLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityMedium = @"CUIKContentSizeCategoryAccessibilityMedium";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryAccessibilityPrefix = @"CUIKContentSizeCategoryAccessibility";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryExtraExtraExtraLarge = @"CUIKContentSizeCategoryExtraExtraExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryExtraExtraLarge = @"CUIKContentSizeCategoryExtraExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryExtraLarge = @"CUIKContentSizeCategoryExtraLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryExtraSmall = @"CUIKContentSizeCategoryExtraSmall";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryLarge = @"CUIKContentSizeCategoryLarge";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryMedium = @"CUIKContentSizeCategoryMedium";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategorySmall = @"CUIKContentSizeCategorySmall";
CALENDARUIKIT_EXPORT NSString * const CUIKContentSizeCategoryUnspecified = @"CUIKContentSizeCategoryUnspecified";
CALENDARUIKIT_EXPORT NSString * const CUIKEditorAlertDisplayerOptionKey = @"alertDisplayer";
CALENDARUIKIT_EXPORT NSString * const CUIKEtaAttributes = @"CUIKEtaAttributes";
CALENDARUIKIT_EXPORT NSString * const CUIKHolidaySymbolName = @"star.circle.fill";
CALENDARUIKIT_EXPORT NSString * const CUIKIncompleteReminderSymbolName = @"circle";
CALENDARUIKIT_EXPORT NSString * const CUIKLiveEditNotification = @"CUIKLiveEditNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey = @"CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey";
CALENDARUIKIT_EXPORT NSString * const CUIKLocaleChangedNotification = @"CalLocaleChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyAction = @"Action";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyApp = @"AppName";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyBlocked = @"Blocked";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyComment = @"Comment";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyConflict = @"Conflict";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyConflictEventRange = @"ConflictEventRange";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyDate = @"Date";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyError = @"Error";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyHintCancelled = @"Cancelled";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyImportantAttendee = @"ImportantAttendee";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyMultipleComments = @"MultipleComments";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyPerson = @"Person";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyRecurrence = @"Recurrence";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeySecondPerson = @"2ndPerson";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyTimeProposals = @"TimeProposals";
CALENDARUIKIT_EXPORT NSString * const CUIKNotificationDescriptionKeyTimeSensitive = @"TimeSensitive";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceCacheDayKey = @"day";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceCacheOccurrenceCountKey = @"occurrenceCount";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceCacheOccurrencesKey = @"occurrences";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceInfoDateKey = @"occurrenceDate";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceInfoEventKey = @"event";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceInfoNextReminderDateKey = @"nextReminderDate";
CALENDARUIKIT_EXPORT NSString * const CUIKOccurrenceInfoObjectIDKey = @"objectID";
CALENDARUIKIT_EXPORT NSString * const CUIKOverlayCalendarChangedNotification = @"CUIKOverlayCalendarChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKPasteboardTypeEvent = @"com.apple.calendar.pasteboard.event";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_AllowSubscribedCalendarSpamDetection = @"com.apple.mobilecal.preference.notification.AllowSubscribedCalendarSpamDetection";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_CalendarsExcludedFromNotifications = @"com.apple.mobilecal.preference.notification.calendarsExcludedFromNotifications";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_DisableContinuity = @"com.apple.mobilecal.preference.notification.DisableContinuity";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_DrawDebugViewColors = @"com.apple.mobilecal.preference.notification.drawDebugViewColors";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_EventsInPhoneMonthView = @"com.apple.mobilecal.preference.notification.eventsInMonthView";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_HideInlineDayViewInEventDetailsChanged = @"com.apple.mobilecal.preference.notification.HideInlineDayViewInEventDetailsChanged";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_HighColorCarplayChanged = @"com.apple.mobilecal.preference.notification.HighColorCarplayChanged";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ImmediateAlarmCreation = @"com.apple.mobilecal.preference.notification.immediateAlarmCreation";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_LargeListViewDisclosingEventDetails = @"com.apple.mobilecal.preference.notification.largeListViewDisclosingEventDetails";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_LocationSearchResultLimit = @"com.apple.mobilecal.preference.notification.LocationSearchResultLimit";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_MonthWeekScale = @"com.apple.mobilecal.preference.notification.monthWeekScale";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_NumDaysToShow = @"com.apple.mobilecal.preference.notification.numDaysToShow";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_OverlayCalendarID = @"com.apple.mobilecal.preference.notification.overlayCalendarID";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_OverrideLocaleWeekends = @"com.apple.mobilecal.preference.notification.OverrideLocaleWeekends";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_PromptForCommentWhenDeclining = @"com.apple.mobilecal.preference.notification.PromptForCommentWhenDeclining";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_RequestSyncOnApplicationLaunch = @"com.apple.mobilecal.preference.notification.requestSyncOnApplicationLaunch";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_SelectedCalendarSyncHashesChanged = @"com.apple.mobilecal.preference.notification.selectedCalendarSyncHashesChanged";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_SelectedCalendarsChanged = @"com.apple.eventkit.preference.notification.deselectedCalendarIdentifiers";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShortResumeToTodayTimeout = @"com.apple.mobilecal.preference.notification.shortResumeToTodayTimeout";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShowExperimentalUI = @"com.apple.mobilecal.preference.notification.ShowExperimentalUI";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShowListView = @"com.apple.mobilecal.preference.notification.showlistview";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShowMonthDividedListView = @"com.apple.mobilecal.preference.notification.showmonthDividedListView";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShowWeekNumbers = @"com.apple.mobilecal.preference.notification.showweeknumbers";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ShowWindowDebugButton = @"com.apple.mobilecal.preference.notification.showWindowDebugButton";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_SwipeToDeleteEnabled = @"com.apple.mobilecal.preference.notification.swipeToDeleteEnabled";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_ViewedTimeZoneAutomatic = @"com.apple.mobilecal.preference.notification.viewedTimeZoneAutomatic";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_WeekStart = @"com.apple.mobilecal.preference.notification.weekStart";
CALENDARUIKIT_EXPORT NSString * const CUIKPreferencesNotification_WeekViewStartsOnToday = @"com.apple.mobilecal.preference.notification.weekViewStartsOnToday";
CALENDARUIKIT_EXPORT NSString * const CUIKSizeClassChangedNotification = @"CalSizeClassChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKSmallCapsAttributeName = @"CUIKSmallCapsAttributeName";
CALENDARUIKIT_EXPORT NSString * const CUIKStateCaptureNotification = @"CUIKStateCaptureNotification";
CALENDARUIKIT_EXPORT NSString * const CUIKTodayChangedNotification = @"CalTodayChangedNotification";
CALENDARUIKIT_EXPORT NSString * const CalendarPreferencesNotification_OverlayCalendarID = @"com.apple.mobilecal.preference.notification.overlayCalendarID";
CALENDARUIKIT_EXPORT NSString * const EKNS_Log_Undo = @"com.apple.eventkit.log.undo";
CALENDARUIKIT_EXPORT NSString * const EKNS_Log_UserActions = @"com.apple.eventkit.log.useractions";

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
CALENDARUIKIT_FWD_CLASS(CUIKPasteboardUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKPreferences)
CALENDARUIKIT_FWD_CLASS(CUIKSemiConstantCache)
CALENDARUIKIT_FWD_CLASS(CUIKSingleDayTimelineLayout)
CALENDARUIKIT_FWD_CLASS(CUIKSingleDayTimelineLayoutPartition)
CALENDARUIKIT_FWD_CLASS(CUIKSingleDayTimelineOccurrenceBucket)
CALENDARUIKIT_FWD_CLASS(CUIKSpanDecisionInfo)
CALENDARUIKIT_FWD_CLASS(CUIKSplashScreenStrings)
CALENDARUIKIT_FWD_CLASS(CUIKSubscribedCalendarManager)
CALENDARUIKIT_FWD_CLASS(CUIKSubscribedCalendarUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKSubscribedHolidayCalendar)
CALENDARUIKIT_FWD_CLASS(CUIKSuggestionCoalescedInfo)
CALENDARUIKIT_FWD_CLASS(CUIKSuggestionDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKTTLDescriptionGeneratorUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKTextProviderUtils)
CALENDARUIKIT_FWD_CLASS(CUIKTimeIntervalTextProvider)
CALENDARUIKIT_FWD_CLASS(CUIKTimeTextProvider)
CALENDARUIKIT_FWD_CLASS(CUIKTimeToLeaveDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKTodayInvalidationTimerWrapper)
CALENDARUIKIT_FWD_CLASS(CUIKTravelAdvisoryDescriptionUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKTravelAdvisoryUtilities)
CALENDARUIKIT_FWD_CLASS(CUIKUIAlarm)
CALENDARUIKIT_FWD_CLASS(CUIKUndeletedObjectRecord)
CALENDARUIKIT_FWD_CLASS(CUIKUndoableEditor)
CALENDARUIKIT_FWD_CLASS(CUIKUpdatedEventProperties)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivity)
CALENDARUIKIT_FWD_CLASS(CUIKUserOperation)
CALENDARUIKIT_FWD_CLASS(CUIKiCloudKVStore)
CALENDARUIKIT_FWD_CLASS(_TtC13CalendarUIKit28LocationDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(_TtC13CalendarUIKit34EventEditViewControllerManagerImpl)
CALENDARUIKIT_FWD_CLASS(_TtC13CalendarUIKit49CUIKCreateFamilyCalendarFlowControllerManagerImpl)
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
CALENDARUIKIT_FWD_CLASS(CUIKPhoneNumberDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKRecurrenceRuleDescriptionGenerator)
CALENDARUIKIT_FWD_CLASS(CUIKRevertOperation)
CALENDARUIKIT_FWD_CLASS(CUIKSaveOperation)
// NSUndoManager records the calls that follow prepareWithInvocationTarget: in its own forwardInvocation:.
CALENDARUIKIT_EXPORT @implementation CUIKUndoManager
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
+ (void)forwardInvocation:(NSInvocation *)inv { CalendarUIKitForwardInvocation(self, inv); }
- (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
- (void)forwardInvocation:(NSInvocation *)inv {
	if ([super methodSignatureForSelector:[inv selector]]) [super forwardInvocation:inv];
	else CalendarUIKitForwardInvocation(self, inv);
}
@end
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityCalendarDate)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityNewEvent)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityRemindersListDate)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityRemindersListScheduled)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityWithSource)
CALENDARUIKIT_FWD_CLASS(CUIKResliceOperation)
CALENDARUIKIT_FWD_CLASS(CUIKUndeleteFutureOperation)
CALENDARUIKIT_FWD_CLASS(CUIKUnrevertOperation)
CALENDARUIKIT_FWD_CLASS(CUIKUnsliceOperation)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityCalendarEvent)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityRemindersListCategory)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityRemindersListSharedInvitation)
CALENDARUIKIT_FWD_CLASS(CUIKUserActivityTomorrow)

#undef CALENDARUIKIT_FWD_CLASS
