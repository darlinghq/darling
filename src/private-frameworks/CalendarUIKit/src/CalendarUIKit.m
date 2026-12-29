/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarUIKit/CalendarUIKit.h>
#import <CalendarFoundation/CalendarFoundation.h>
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

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define CALENDARUIKIT_STUB_FN(fn) CALENDARUIKIT_EXPORT void *fn(void) { return NULL; }
CALENDARUIKIT_STUB_FN(CUIKAbbreviatedEnDashDayStringForDate)
CALENDARUIKIT_STUB_FN(CUIKAbbreviatedStringMonthAndDay)
CALENDARUIKIT_STUB_FN(CUIKAccessibilityIdentifierStringForRepeatType)
CALENDARUIKIT_STUB_FN(CUIKAccessibilityIdentifierStringForRepeatTypeDetail)
CALENDARUIKIT_STUB_FN(CUIKAdaptiveAbbreviatedEmDashDayStringForDate)
CALENDARUIKIT_STUB_FN(CUIKAddInlineMenuItemArrayToArray)
CALENDARUIKIT_STUB_FN(CUIKAddInlineMenuItemArrayToArrayWithTitle)
CALENDARUIKIT_STUB_FN(CUIKAdjustColorLuminanceIfNeeded)
CALENDARUIKIT_STUB_FN(CUIKAdjustColorToMinimumLuminance)
CALENDARUIKIT_STUB_FN(CUIKAdjustedColorForBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKAdjustedColorForColor)
CALENDARUIKIT_STUB_FN(CUIKAllDayBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKAppTintColor)
CALENDARUIKIT_STUB_FN(CUIKBackgroundColorForCalendarColorWithOpaqueForStyle)
CALENDARUIKIT_STUB_FN(CUIKBaseColor)
CALENDARUIKIT_STUB_FN(CUIKBirthdayMonthCalendarColor)
CALENDARUIKIT_STUB_FN(CUIKBlendColorsSourceOver)
CALENDARUIKIT_STUB_FN(CUIKBundle)
CALENDARUIKIT_STUB_FN(CUIKCalendar)
CALENDARUIKIT_STUB_FN(CUIKCalendarNCDescriptionProfile)
CALENDARUIKIT_STUB_FN(CUIKCalendarNCTitleProfile)
CALENDARUIKIT_STUB_FN(CUIKCalendarNoboDescriptionProfile)
CALENDARUIKIT_STUB_FN(CUIKCalendarNoboTitleProfile)
CALENDARUIKIT_STUB_FN(CUIKCeilToScreenScale)
CALENDARUIKIT_STUB_FN(CUIKCheckEventStartDateAgainstOccurrenceCacheBounds)
CALENDARUIKIT_STUB_FN(CUIKColorDarkenedToPercentageWithFinalAlpha)
CALENDARUIKIT_STUB_FN(CUIKColorIsBlack)
CALENDARUIKIT_STUB_FN(CUIKColorIsWhite)
CALENDARUIKIT_STUB_FN(CUIKColorLightenedToPercentageWithFinalAlpha)
CALENDARUIKIT_STUB_FN(CUIKColorMatchesColor)
CALENDARUIKIT_STUB_FN(CUIKColorWithYUVA)
CALENDARUIKIT_STUB_FN(CUIKCompareEKCalendars)
CALENDARUIKIT_STUB_FN(CUIKCompareEKEvents)
CALENDARUIKIT_STUB_FN(CUIKCompareEKEventsAsReminders)
CALENDARUIKIT_STUB_FN(CUIKCreateStripedImage)
CALENDARUIKIT_STUB_FN(CUIKCreateStripedNSImage)
CALENDARUIKIT_STUB_FN(CUIKCurrentLocaleRequiresIndianLanguageAdjustments)
CALENDARUIKIT_STUB_FN(CUIKCurrentLocaleRequiresUnabbrevatedMonthNames)
CALENDARUIKIT_STUB_FN(CUIKDayOfWeekIsWeekend)
CALENDARUIKIT_STUB_FN(CUIKDayRangeForOccurenceDates)
CALENDARUIKIT_STUB_FN(CUIKDeclinedEventBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKDecomposedAttendeeName)
CALENDARUIKIT_STUB_FN(CUIKDescriptorForRequiredKeysForLabeledDisplayString)
CALENDARUIKIT_STUB_FN(CUIKDetermineWeekStart)
CALENDARUIKIT_STUB_FN(CUIKDisplayStringForAvailability)
CALENDARUIKIT_STUB_FN(CUIKDisplayStringForNotificationIdentity)
CALENDARUIKIT_STUB_FN(CUIKDisplayStringForTravelTimeUsingShortFormat)
CALENDARUIKIT_STUB_FN(CUIKDisplayStringTravelTimeAndDuration)
CALENDARUIKIT_STUB_FN(CUIKDisplayStringTravelToLocationWithRoutingModeAndDuration)
CALENDARUIKIT_STUB_FN(CUIKDisplayedStoreTypeTitleForSource)
CALENDARUIKIT_STUB_FN(CUIKDisplayedTitleForCalendar)
CALENDARUIKIT_STUB_FN(CUIKDisplayedTitleForEvent)
CALENDARUIKIT_STUB_FN(CUIKDisplayedTitleForEventWithOptions)
CALENDARUIKIT_STUB_FN(CUIKDisplayedTitleForSource)
CALENDARUIKIT_STUB_FN(CUIKDurationStringForDates)
CALENDARUIKIT_STUB_FN(CUIKDurationStringForDatesWithDash)
CALENDARUIKIT_STUB_FN(CUIKDurationStringForTimeInterval)
CALENDARUIKIT_STUB_FN(CUIKEnDashDayStringForDate)
CALENDARUIKIT_STUB_FN(CUIKEventCommonPartStatDisplayTestsAndSpecificTest)
CALENDARUIKIT_STUB_FN(CUIKEventDisplaysAsDeclined)
CALENDARUIKIT_STUB_FN(CUIKEventDisplaysAsNeedsReply)
CALENDARUIKIT_STUB_FN(CUIKEventDisplaysAsTentative)
CALENDARUIKIT_STUB_FN(CUIKEventParticipantStatusForDisplay)
CALENDARUIKIT_STUB_FN(CUIKFloorToScreenScale)
CALENDARUIKIT_STUB_FN(CUIKGetAttributedStringForEventDetailWithURL)
CALENDARUIKIT_STUB_FN(CUIKGetHourDesignators)
CALENDARUIKIT_STUB_FN(CUIKGetOverlayCalendar)
CALENDARUIKIT_STUB_FN(CUIKGetTypeAndEndDateForRecurrenceRules)
CALENDARUIKIT_STUB_FN(CUIKGetWeekendDays)
CALENDARUIKIT_STUB_FN(CUIKGetYUVA)
CALENDARUIKIT_STUB_FN(CUIKGregorianUnitsForRecurrenceTypeAndInterval)
CALENDARUIKIT_STUB_FN(CUIKIntegrationEventBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKIntervalForRepeatType)
CALENDARUIKIT_STUB_FN(CUIKInvalidateToday)
CALENDARUIKIT_STUB_FN(CUIKInvalidateTodayAndDetermineIfChanged)
CALENDARUIKIT_STUB_FN(CUIKInvitationTitleColor)
CALENDARUIKIT_STUB_FN(CUIKIsDarkColor)
CALENDARUIKIT_STUB_FN(CUIKIsWeekdayNameFirst)
CALENDARUIKIT_STUB_FN(CUIKLaunchURLForEvent)
CALENDARUIKIT_STUB_FN(CUIKLaunchURLForEventInvitation)
CALENDARUIKIT_STUB_FN(CUIKLaunchURLForInbox)
CALENDARUIKIT_STUB_FN(CUIKLightStripeColorForColor)
CALENDARUIKIT_STUB_FN(CUIKListCellDimmedAlphaScale)
CALENDARUIKIT_STUB_FN(CUIKLocalizedStringForInteger)
CALENDARUIKIT_STUB_FN(CUIKLocalizedStringForIntegerWithMinimumTwoDigits)
CALENDARUIKIT_STUB_FN(CUIKLongDayLongMonthStringForDate)
CALENDARUIKIT_STUB_FN(CUIKLongDayStringForDate)
CALENDARUIKIT_STUB_FN(CUIKLongDayStringForDateNoYear)
CALENDARUIKIT_STUB_FN(CUIKLongStringForDateAndTime)
CALENDARUIKIT_STUB_FN(CUIKLongStringForDateWithCommaAndYear)
CALENDARUIKIT_STUB_FN(CUIKLongStringForMonth)
CALENDARUIKIT_STUB_FN(CUIKLongStringForMonthWithFormattingContext)
CALENDARUIKIT_STUB_FN(CUIKLongStringForWeekday)
CALENDARUIKIT_STUB_FN(CUIKLuminance)
CALENDARUIKIT_STUB_FN(CUIKMessageStringForEventInvitationNotification)
CALENDARUIKIT_STUB_FN(CUIKMessageStringForNotification)
CALENDARUIKIT_STUB_FN(CUIKMultiwindowAssert)
CALENDARUIKIT_STUB_FN(CUIKNSDateIsThisYear)
CALENDARUIKIT_STUB_FN(CUIKNSDateIsToday)
CALENDARUIKIT_STUB_FN(CUIKNeedsReplyBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKNeedsReplyStripeColor)
CALENDARUIKIT_STUB_FN(CUIKNewTimeProposerForNotification)
CALENDARUIKIT_STUB_FN(CUIKNotesFieldHasInlineExchangeAttachments)
CALENDARUIKIT_STUB_FN(CUIKNowComponents)
CALENDARUIKIT_STUB_FN(CUIKNowComponentsSystemTime)
CALENDARUIKIT_STUB_FN(CUIKNowDate)
CALENDARUIKIT_STUB_FN(CUIKNumberOfSecondsForCurrentTime)
CALENDARUIKIT_STUB_FN(CUIKOccurrenceLeadingIconAlphaScale)
CALENDARUIKIT_STUB_FN(CUIKOccurrenceSecondaryTextColor)
CALENDARUIKIT_STUB_FN(CUIKOccurrenceTextColor)
CALENDARUIKIT_STUB_FN(CUIKOnScreenAlphaValue)
CALENDARUIKIT_STUB_FN(CUIKOneIndexedWeekStart)
CALENDARUIKIT_STUB_FN(CUIKParticipantDisplaySort)
CALENDARUIKIT_STUB_FN(CUIKPerformWithResolvedColorForDynamicColor)
CALENDARUIKIT_STUB_FN(CUIKRecurrenceDateMatchesAnyDaySpecifiedInByDayList)
CALENDARUIKIT_STUB_FN(CUIKRecurrenceDateMatchesAnyDaySpecifiedInByMonthDayList)
CALENDARUIKIT_STUB_FN(CUIKRecurrenceFrequencyForRepeatType)
CALENDARUIKIT_STUB_FN(CUIKRecurrenceMonthMatchesAnyMonthSpecifiedInByMonthList)
CALENDARUIKIT_STUB_FN(CUIKRoundRectToScreenScale)
CALENDARUIKIT_STUB_FN(CUIKRoundToScreenScale)
CALENDARUIKIT_STUB_FN(CUIKScaleFactor)
CALENDARUIKIT_STUB_FN(CUIKSelectedDeclinedBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKSelectedNeedsReplyBackgroundColor)
CALENDARUIKIT_STUB_FN(CUIKSelectedNeedsReplyStripeColor)
CALENDARUIKIT_STUB_FN(CUIKSelectedOnScreenAlphaValue)
CALENDARUIKIT_STUB_FN(CUIKSelectedTentativeStripeColor)
CALENDARUIKIT_STUB_FN(CUIKSetWeekStartOverrideForTests)
CALENDARUIKIT_STUB_FN(CUIKShortStringForDateWithMonthAndYear)
CALENDARUIKIT_STUB_FN(CUIKShortStringForDay)
CALENDARUIKIT_STUB_FN(CUIKShortStringForMonthYear)
CALENDARUIKIT_STUB_FN(CUIKShortStringMonthAndDay)
CALENDARUIKIT_STUB_FN(CUIKShortTZString)
CALENDARUIKIT_STUB_FN(CUIKShouldDisplayNotes)
CALENDARUIKIT_STUB_FN(CUIKShouldSaveStateInPreferences)
CALENDARUIKIT_STUB_FN(CUIKShouldShowTimezoneClarification)
CALENDARUIKIT_STUB_FN(CUIKShow24Hours)
CALENDARUIKIT_STUB_FN(CUIKSolariumIconEnabled)
CALENDARUIKIT_STUB_FN(CUIKSpaceBetweenDesignatorsAndHour)
CALENDARUIKIT_STUB_FN(CUIKStrikethroughColor)
CALENDARUIKIT_STUB_FN(CUIKStringAbbreviationForDayOfWeek)
CALENDARUIKIT_STUB_FN(CUIKStringAbbreviationForMonth)
CALENDARUIKIT_STUB_FN(CUIKStringForDate)
CALENDARUIKIT_STUB_FN(CUIKStringForDateAndDayOfWeekInCalendarTimezone)
CALENDARUIKIT_STUB_FN(CUIKStringForDateAndDayOfWeekInCalendarTimezoneWithFormattingContext)
CALENDARUIKIT_STUB_FN(CUIKStringForDateAndDayOfWeekInTimezone)
CALENDARUIKIT_STUB_FN(CUIKStringForDateAndDayOfWeekSystemTime)
CALENDARUIKIT_STUB_FN(CUIKStringForDateAndTime)
CALENDARUIKIT_STUB_FN(CUIKStringForDateComponents)
CALENDARUIKIT_STUB_FN(CUIKStringForDateInCalendarTimezone)
CALENDARUIKIT_STUB_FN(CUIKStringForDateWithCommaAndYear)
CALENDARUIKIT_STUB_FN(CUIKStringForDayOfWeek)
CALENDARUIKIT_STUB_FN(CUIKStringForDayOfWeekNotStandalone)
CALENDARUIKIT_STUB_FN(CUIKStringForGMTTime)
CALENDARUIKIT_STUB_FN(CUIKStringForHour)
CALENDARUIKIT_STUB_FN(CUIKStringForHourWithoutDesignator)
CALENDARUIKIT_STUB_FN(CUIKStringForMonth)
CALENDARUIKIT_STUB_FN(CUIKStringForMonthNumber)
CALENDARUIKIT_STUB_FN(CUIKStringForMonthYear)
CALENDARUIKIT_STUB_FN(CUIKStringForMonthYearWithFormattingContext)
CALENDARUIKIT_STUB_FN(CUIKStringForRecurrenceRule)
CALENDARUIKIT_STUB_FN(CUIKStringForRecurrenceRuleAndDate)
CALENDARUIKIT_STUB_FN(CUIKStringForRelativeOffset)
CALENDARUIKIT_STUB_FN(CUIKStringForRepeatType)
CALENDARUIKIT_STUB_FN(CUIKStringForRepeatTypeDetail)
CALENDARUIKIT_STUB_FN(CUIKStringForSystemTime)
CALENDARUIKIT_STUB_FN(CUIKStringForTime)
CALENDARUIKIT_STUB_FN(CUIKStringForTimeWithTZ)
CALENDARUIKIT_STUB_FN(CUIKStringForTimeWithTZIfDivergent)
CALENDARUIKIT_STUB_FN(CUIKStringForTimeWithoutDesignator)
CALENDARUIKIT_STUB_FN(CUIKStringForWeekdayNoYear)
CALENDARUIKIT_STUB_FN(CUIKStringForYear)
CALENDARUIKIT_STUB_FN(CUIKStringFromCGRect)
CALENDARUIKIT_STUB_FN(CUIKStringMonthDayYearTime)
CALENDARUIKIT_STUB_FN(CUIKStringMonthDayYearWithComma)
CALENDARUIKIT_STUB_FN(CUIKStringVeryShortAbbreviationForMonth)
CALENDARUIKIT_STUB_FN(CUIKStripInlineExchangeAttachmentsFromNotes)
CALENDARUIKIT_STUB_FN(CUIKSummaryColorForColor)
CALENDARUIKIT_STUB_FN(CUIKSymbolicColorWithName)
CALENDARUIKIT_STUB_FN(CUIKTimeIntervalStringForDates)
CALENDARUIKIT_STUB_FN(CUIKTimeZoneForChoice)
CALENDARUIKIT_STUB_FN(CUIKTimezoneClarificationStringForDates)
CALENDARUIKIT_STUB_FN(CUIKTimezonesDivergeAtDate)
CALENDARUIKIT_STUB_FN(CUIKTodayComponents)
CALENDARUIKIT_STUB_FN(CUIKTodayDate)
CALENDARUIKIT_STUB_FN(CUIKVeryShortStringForMonthYear)
CALENDARUIKIT_STUB_FN(CUIKWeekdayAbbreviations)
CALENDARUIKIT_STUB_FN(CUIKWeekdayVeryShortAbbreviations)
CALENDARUIKIT_STUB_FN(CalAppKitHardPocketEnabled)
CALENDARUIKIT_STUB_FN(CalCanvasPocketEnabled)
CALENDARUIKIT_STUB_FN(CalCanvasPocketEventIndicatorEnabled)
CALENDARUIKIT_STUB_FN(CalInspectorPocketsEnabled)
CALENDARUIKIT_STUB_FN(CalRemindersSolariumEnabled)
CALENDARUIKIT_STUB_FN(CalShortDisplayStringForNotificationIdentity)
CALENDARUIKIT_STUB_FN(CalSolariumEnabled)
CALENDARUIKIT_STUB_FN(CalSplitViewEnabled)
CALENDARUIKIT_STUB_FN(CalSystemSolariumEnabled)
CALENDARUIKIT_STUB_FN(CalUIKitNavBarEnabled)
CALENDARUIKIT_STUB_FN(_CUIKFindWeekendsIfNeeded)
CALENDARUIKIT_STUB_FN(_CUIKShortTZString)
CALENDARUIKIT_STUB_FN(_ICalLaunchURLForEvent)
CALENDARUIKIT_STUB_FN(_initDateFormatterWithCommaAndYear)
CALENDARUIKIT_STUB_FN(_initFullDayFormatter)
CALENDARUIKIT_STUB_FN(_initLongDateFormatterWithCommaAndYear)
CALENDARUIKIT_STUB_FN(_initShortDayFormatter)
CALENDARUIKIT_STUB_FN(_initStandardTimeFormatter)
CALENDARUIKIT_STUB_FN(_initTimeWithoutDesignatorFormatter)
CALENDARUIKIT_STUB_FN(attributedStateGlyph)
CALENDARUIKIT_STUB_FN(attributedStatusGlyph)
CALENDARUIKIT_STUB_FN(colorForParticipationState)
CALENDARUIKIT_STUB_FN(glyphWithAttributes)
CALENDARUIKIT_STUB_FN(gylphForCUIKParticipantDisplayImageState)
CALENDARUIKIT_STUB_FN(gylphNameForCUIKParticipantDisplayImageState)
CALENDARUIKIT_STUB_FN(occurrenceKeyCopyDescription)
CALENDARUIKIT_STUB_FN(occurrenceKeyEquals)
CALENDARUIKIT_STUB_FN(occurrenceKeyHash)
CALENDARUIKIT_STUB_FN(occurrenceKeyRelease)
CALENDARUIKIT_STUB_FN(occurrenceKeyRetain)
CALENDARUIKIT_STUB_FN(stateForParticipationStatus)
#undef CALENDARUIKIT_STUB_FN

static inline void CalendarUIKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARUIKIT_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarUIKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarUIKitForwardInvocation(self, inv); }

#define CALENDARUIKIT_FWD_CLASS(Cls) \
	CALENDARUIKIT_EXPORT @implementation Cls \
	CALENDARUIKIT_FWD_METHODS \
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
// GUESS: retains a copy of the editors array; editing operations remain unimplemented.
CALENDARUIKIT_EXPORT @implementation CUIKCompositeEditor
@synthesize editors = _editors;
- (instancetype)initWithEditors:(NSArray *)editors
{
	if ((self = [super init])) {
		_editors = [editors copy];
	}
	return self;
}
- (void)dealloc { [_editors release]; [super dealloc]; }

CALENDARUIKIT_FWD_METHODS
@end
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
// GUESS: retains the event store; editing operations remain unimplemented.
CALENDARUIKIT_EXPORT @implementation CUIKEditingManager
@synthesize eventStore = _eventStore;
- (instancetype)initWithEventStore:(id)eventStore
{
	if ((self = [super init])) {
		_eventStore = [eventStore retain];
	}
	return self;
}
- (void)dealloc { [_eventStore release]; [super dealloc]; }

CALENDARUIKIT_FWD_METHODS
@end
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
// GUESS: retains the editing manager; editing operations remain unimplemented.
CALENDARUIKIT_EXPORT @implementation CUIKUndoableEditor
@synthesize editingManager = _editingManager;
- (instancetype)initWithEditingManager:(id)editingManager
{
	if ((self = [super init])) {
		_editingManager = [editingManager retain];
	}
	return self;
}
- (void)dealloc { [_editingManager release]; [super dealloc]; }

CALENDARUIKIT_FWD_METHODS
@end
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
// GUESS: systemUndoManager returns a shared singleton; delegate/provider properties store values only.
CALENDARUIKIT_EXPORT @implementation CUIKUndoManager
@synthesize disableUndoForOrganizerScheduling = _disableUndoForOrganizerScheduling;
@synthesize decisionDelegate = _decisionDelegate;
@synthesize commitDelegate = _commitDelegate;

+ (instancetype)systemUndoManager
{
	static CUIKUndoManager *shared = nil;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[self alloc] init];
	});
	return shared;
}

- (id)editingManagerProvider
{
	return _editingManagerProvider;
}

// Copy blocks so a stack block stays valid; store plain objects non-owning to avoid cycles with the singleton.
- (void)setEditingManagerProvider:(id)provider
{
	if (provider == _editingManagerProvider) return;
	id old = _editingManagerProvider;
	BOOL wasOwned = _editingManagerProviderOwned;
	Class blockClass = NSClassFromString(@"NSBlock");
	if (blockClass != Nil && [provider isKindOfClass:blockClass]) {
		_editingManagerProvider = [provider copy];
		_editingManagerProviderOwned = YES;
	} else {
		_editingManagerProvider = provider;
		_editingManagerProviderOwned = NO;
	}
	if (wasOwned) [old release];
}

- (void)dealloc
{
	if (_editingManagerProviderOwned) [_editingManagerProvider release];
	[super dealloc];
}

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
#undef CALENDARUIKIT_FWD_METHODS

// The functions below return what the guest probe saw; PROVENANCE.md lists the results and the gaps.
static NSString *CUIKFormatDate(NSDate *date, NSString *format)
{
	if (!date) return nil;
	NSDateFormatter *f = [[[NSDateFormatter alloc] init] autorelease];
	[f setDateFormat:format];
	return [f stringFromDate:date];
}
CALENDARUIKIT_EXPORT NSString *CUIKAbbreviatedDayOfWeekForDate(NSDate *date) { return CUIKFormatDate(date, @"EEE"); }
CALENDARUIKIT_EXPORT NSString *CUIKDayOfMonthStringForDate(NSDate *date) { return CUIKFormatDate(date, @"d"); }

// Today: the next full hour, but never tomorrow. Any other day: the current hour of that day.
CALENDARUIKIT_EXPORT NSDate *CUIKDateForNewCalendarItemOnDay(NSDate *day)
{
	if (!day) return nil;
	NSCalendar *cal = [NSCalendar currentCalendar];
	const NSUInteger dayUnits = NSCalendarUnitEra | NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitDay;
	NSDateComponents *now = [cal components:dayUnits | NSCalendarUnitHour fromDate:[NSDate date]];
	NSDateComponents *c = [cal components:dayUnits fromDate:day];
	BOOL today = [c era] == [now era] && [c year] == [now year] && [c month] == [now month] && [c day] == [now day];
	[c setHour:today && [now hour] < 23 ? [now hour] + 1 : [now hour]];
	return [cal dateFromComponents:c];
}
CALENDARUIKIT_EXPORT CalDateRange *CUIKDateRangeForNewEventOnDay(NSDate *day)
{
	NSDate *start = CUIKDateForNewCalendarItemOnDay(day);
	return start ? [[[CalDateRange alloc] initWithStartDate:start duration:3600] autorelease] : nil;
}

CALENDARUIKIT_EXPORT BOOL CUIKLocaleIsRightToLeft(void)
{
	NSString *language = [[NSLocale currentLocale] objectForKey:NSLocaleLanguageCode];
	return language && [NSLocale characterDirectionForLanguage:language] == NSLocaleLanguageDirectionRightToLeft;
}
CALENDARUIKIT_EXPORT int CUIKZeroIndexedWeekStart(void) { return (int)[[NSCalendar currentCalendar] firstWeekday] - 1; }

static NSColor *CUIKRGB(NSColor *color) { return [color colorUsingColorSpaceName:NSCalibratedRGBColorSpace]; }
static NSColor *CUIKScale(NSColor *color, CGFloat k)
{
	NSColor *c = CUIKRGB(color);
	return c ? [NSColor colorWithCalibratedRed:[c redComponent] * k green:[c greenComponent] * k blue:[c blueComponent] * k alpha:[c alphaComponent]] : nil;
}
// White would not show on a white page.
CALENDARUIKIT_EXPORT NSColor *CUIKColorBarColor(NSColor *color)
{
	NSColor *c = CUIKRGB(color);
	if (!c) return nil;
	if (MIN([c redComponent], MIN([c greenComponent], [c blueComponent])) > 0.965) return [NSColor colorWithCalibratedWhite:0.8 alpha:[c alphaComponent]];
	return c;
}
// Lightens a dark colour: adds the same amount to each component, which can go above 1. The amounts are the probe's, by luminance.
static NSColor *CUIKLighten(NSColor *color)
{
	static const struct { CGFloat y, add; } t[] = {{0, 0.447}, {0.057, 0.314}, {0.1, 0.305}, {0.15, 0.275}, {0.2, 0.237}, {0.3, 0.156}, {0.4, 0.076}, {0.5, 0}};
	NSColor *c = CUIKRGB(color);
	if (!c) return nil;
	CGFloat r = [c redComponent], g = [c greenComponent], b = [c blueComponent], y = 0.299 * r + 0.587 * g + 0.114 * b;
	if (y >= 0.5) return color;
	size_t i = 1;
	while (y > t[i].y) ++i;
	CGFloat add = t[i - 1].add + (t[i].add - t[i - 1].add) * (y - t[i - 1].y) / (t[i].y - t[i - 1].y);
	return [NSColor colorWithCalibratedRed:r + add green:g + add blue:b + add alpha:[c alphaComponent]];
}
CALENDARUIKIT_EXPORT NSColor *CUIKTextColorForCalendarColorForStyle(NSColor *color, NSInteger style)
{
	if (style == 1) return CUIKScale(color, 0.5);
	NSColor *c = CUIKColorBarColor(color);
	return style == 2 ? CUIKLighten(c) : c;
}
CALENDARUIKIT_EXPORT NSColor *CUIKSecondaryTextColorForCalendarColorForStyle(NSColor *color, NSInteger style)
{
	return style == 1 ? CUIKScale(color, 0.75) : CUIKScale(CUIKTextColorForCalendarColorForStyle(color, style), 0.8);
}
CALENDARUIKIT_EXPORT NSColor *CUIKOccurrenceSelectedTextColor(NSColor *color) { return color ? [NSColor whiteColor] : nil; }
