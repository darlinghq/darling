/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARUIKIT_H
#define CALENDARUIKIT_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <IconServices/ISIcon.h>

@class CalDateRange;

#ifndef CALENDARUIKIT_EXPORT
#define CALENDARUIKIT_EXPORT __attribute__((visibility("default")))
#endif

CALENDARUIKIT_EXPORT extern NSString * const CUIKAlarmsViewModelTTLLocationStatusChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKAllDaySymbolName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKBirthdaySymbolName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarDataSourceSearchResultsAvailableNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelAccountErrorCountChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelAccountsInInitialSyncCountChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelBlacklistedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelCachedOccurrencesChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelCalendarsChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDayListDisplaySettingChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDelegatesChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDidUnlockNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedFilteredAllKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedGenerationKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedRangeEndKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelDisplayedOccurrencesChangedRangeStartKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelFilterChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelFocusModeConfigurationChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelIdentityChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelIgnoredErrorsChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelMonthDividedDisplaySettingChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelNotificationCountsChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelNotificationsChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSearchResultsAvailableNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSelectedAttendeeChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSelectedDateChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSelectedOccurrencesChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSignificantTimeChangeNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelSignificantTimeChangeNotificationDayChangedKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelTimeZoneChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelTwoDayDisplaySettingChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKCompletedReminderSymbolName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityExtraExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityMedium;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryAccessibilityPrefix;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryExtraExtraExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryExtraExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryExtraLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryExtraSmall;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryLarge;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryMedium;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategorySmall;
CALENDARUIKIT_EXPORT extern NSString * const CUIKContentSizeCategoryUnspecified;
CALENDARUIKIT_EXPORT extern NSString * const CUIKEditorAlertDisplayerOptionKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKEtaAttributes;
CALENDARUIKIT_EXPORT extern NSString * const CUIKHolidaySymbolName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKIncompleteReminderSymbolName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKLiveEditNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKLocaleChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyAction;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyApp;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyBlocked;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyComment;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyConflict;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyConflictEventRange;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyDate;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyError;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyHintCancelled;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyImportantAttendee;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyMultipleComments;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyPerson;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyRecurrence;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeySecondPerson;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyTimeProposals;
CALENDARUIKIT_EXPORT extern NSString * const CUIKNotificationDescriptionKeyTimeSensitive;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceCacheDayKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceCacheOccurrenceCountKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceCacheOccurrencesKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceInfoDateKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceInfoEventKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceInfoNextReminderDateKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOccurrenceInfoObjectIDKey;
CALENDARUIKIT_EXPORT extern NSString * const CUIKOverlayCalendarChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPasteboardTypeEvent;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_AllowSubscribedCalendarSpamDetection;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_CalendarsExcludedFromNotifications;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_DisableContinuity;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_DrawDebugViewColors;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_EventsInPhoneMonthView;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_HideInlineDayViewInEventDetailsChanged;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_HighColorCarplayChanged;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ImmediateAlarmCreation;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_LargeListViewDisclosingEventDetails;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_LocationSearchResultLimit;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_MonthWeekScale;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_NumDaysToShow;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_OverlayCalendarID;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_OverrideLocaleWeekends;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_PromptForCommentWhenDeclining;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_RequestSyncOnApplicationLaunch;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_SelectedCalendarSyncHashesChanged;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_SelectedCalendarsChanged;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShortResumeToTodayTimeout;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShowExperimentalUI;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShowListView;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShowMonthDividedListView;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShowWeekNumbers;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ShowWindowDebugButton;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_SwipeToDeleteEnabled;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_ViewedTimeZoneAutomatic;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_WeekStart;
CALENDARUIKIT_EXPORT extern NSString * const CUIKPreferencesNotification_WeekViewStartsOnToday;
CALENDARUIKIT_EXPORT extern NSString * const CUIKSizeClassChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKSmallCapsAttributeName;
CALENDARUIKIT_EXPORT extern NSString * const CUIKStateCaptureNotification;
CALENDARUIKIT_EXPORT extern NSString * const CUIKTodayChangedNotification;
CALENDARUIKIT_EXPORT extern NSString * const CalendarPreferencesNotification_OverlayCalendarID;
CALENDARUIKIT_EXPORT extern NSString * const EKNS_Log_Undo;
CALENDARUIKIT_EXPORT extern NSString * const EKNS_Log_UserActions;

/* GUESS: signatures unknown, except where one is declared with a type other than void *(void). */
CALENDARUIKIT_EXPORT NSString *CUIKAbbreviatedDayOfWeekForDate(NSDate *date);
CALENDARUIKIT_EXPORT void *CUIKAbbreviatedEnDashDayStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKAbbreviatedStringMonthAndDay(void);
CALENDARUIKIT_EXPORT void *CUIKAccessibilityIdentifierStringForRepeatType(void);
CALENDARUIKIT_EXPORT void *CUIKAccessibilityIdentifierStringForRepeatTypeDetail(void);
CALENDARUIKIT_EXPORT void *CUIKAdaptiveAbbreviatedEmDashDayStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKAddInlineMenuItemArrayToArray(void);
CALENDARUIKIT_EXPORT void *CUIKAddInlineMenuItemArrayToArrayWithTitle(void);
CALENDARUIKIT_EXPORT void *CUIKAdjustColorLuminanceIfNeeded(void);
CALENDARUIKIT_EXPORT void *CUIKAdjustColorToMinimumLuminance(void);
CALENDARUIKIT_EXPORT void *CUIKAdjustedColorForBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKAdjustedColorForColor(void);
CALENDARUIKIT_EXPORT void *CUIKAllDayBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKAppTintColor(void);
CALENDARUIKIT_EXPORT void *CUIKBackgroundColorForCalendarColorWithOpaqueForStyle(void);
CALENDARUIKIT_EXPORT void *CUIKBaseColor(void);
CALENDARUIKIT_EXPORT void *CUIKBirthdayMonthCalendarColor(void);
CALENDARUIKIT_EXPORT void *CUIKBlendColorsSourceOver(void);
CALENDARUIKIT_EXPORT void *CUIKBundle(void);
CALENDARUIKIT_EXPORT void *CUIKCalendar(void);
CALENDARUIKIT_EXPORT void *CUIKCalendarNCDescriptionProfile(void);
CALENDARUIKIT_EXPORT void *CUIKCalendarNCTitleProfile(void);
CALENDARUIKIT_EXPORT void *CUIKCalendarNoboDescriptionProfile(void);
CALENDARUIKIT_EXPORT void *CUIKCalendarNoboTitleProfile(void);
CALENDARUIKIT_EXPORT void *CUIKCeilToScreenScale(void);
CALENDARUIKIT_EXPORT void *CUIKCheckEventStartDateAgainstOccurrenceCacheBounds(void);
CALENDARUIKIT_EXPORT NSColor *CUIKColorBarColor(NSColor *color);
CALENDARUIKIT_EXPORT void *CUIKColorDarkenedToPercentageWithFinalAlpha(void);
CALENDARUIKIT_EXPORT void *CUIKColorIsBlack(void);
CALENDARUIKIT_EXPORT void *CUIKColorIsWhite(void);
CALENDARUIKIT_EXPORT void *CUIKColorLightenedToPercentageWithFinalAlpha(void);
CALENDARUIKIT_EXPORT void *CUIKColorMatchesColor(void);
CALENDARUIKIT_EXPORT void *CUIKColorWithYUVA(void);
CALENDARUIKIT_EXPORT void *CUIKCompareEKCalendars(void);
CALENDARUIKIT_EXPORT void *CUIKCompareEKEvents(void);
CALENDARUIKIT_EXPORT void *CUIKCompareEKEventsAsReminders(void);
CALENDARUIKIT_EXPORT void *CUIKCreateStripedImage(void);
CALENDARUIKIT_EXPORT void *CUIKCreateStripedNSImage(void);
CALENDARUIKIT_EXPORT void *CUIKCurrentLocaleRequiresIndianLanguageAdjustments(void);
CALENDARUIKIT_EXPORT void *CUIKCurrentLocaleRequiresUnabbrevatedMonthNames(void);
CALENDARUIKIT_EXPORT NSDate *CUIKDateForNewCalendarItemOnDay(NSDate *day);
CALENDARUIKIT_EXPORT CalDateRange *CUIKDateRangeForNewEventOnDay(NSDate *day);
CALENDARUIKIT_EXPORT NSString *CUIKDayOfMonthStringForDate(NSDate *date);
CALENDARUIKIT_EXPORT void *CUIKDayOfWeekIsWeekend(void);
CALENDARUIKIT_EXPORT void *CUIKDayRangeForOccurenceDates(void);
CALENDARUIKIT_EXPORT void *CUIKDeclinedEventBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKDecomposedAttendeeName(void);
CALENDARUIKIT_EXPORT void *CUIKDescriptorForRequiredKeysForLabeledDisplayString(void);
CALENDARUIKIT_EXPORT void *CUIKDetermineWeekStart(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayStringForAvailability(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayStringForNotificationIdentity(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayStringForTravelTimeUsingShortFormat(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayStringTravelTimeAndDuration(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayStringTravelToLocationWithRoutingModeAndDuration(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayedStoreTypeTitleForSource(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayedTitleForCalendar(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayedTitleForEvent(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayedTitleForEventWithOptions(void);
CALENDARUIKIT_EXPORT void *CUIKDisplayedTitleForSource(void);
CALENDARUIKIT_EXPORT void *CUIKDurationStringForDates(void);
CALENDARUIKIT_EXPORT void *CUIKDurationStringForDatesWithDash(void);
CALENDARUIKIT_EXPORT void *CUIKDurationStringForTimeInterval(void);
CALENDARUIKIT_EXPORT void *CUIKEnDashDayStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKEventCommonPartStatDisplayTestsAndSpecificTest(void);
CALENDARUIKIT_EXPORT void *CUIKEventDisplaysAsDeclined(void);
CALENDARUIKIT_EXPORT void *CUIKEventDisplaysAsNeedsReply(void);
CALENDARUIKIT_EXPORT void *CUIKEventDisplaysAsTentative(void);
CALENDARUIKIT_EXPORT void *CUIKEventParticipantStatusForDisplay(void);
CALENDARUIKIT_EXPORT void *CUIKFloorToScreenScale(void);
CALENDARUIKIT_EXPORT void *CUIKGetAttributedStringForEventDetailWithURL(void);
CALENDARUIKIT_EXPORT void *CUIKGetHourDesignators(void);
CALENDARUIKIT_EXPORT void *CUIKGetOverlayCalendar(void);
CALENDARUIKIT_EXPORT void *CUIKGetTypeAndEndDateForRecurrenceRules(void);
CALENDARUIKIT_EXPORT void *CUIKGetWeekendDays(void);
CALENDARUIKIT_EXPORT void *CUIKGetYUVA(void);
CALENDARUIKIT_EXPORT void *CUIKGregorianUnitsForRecurrenceTypeAndInterval(void);
CALENDARUIKIT_EXPORT void *CUIKIntegrationEventBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKIntervalForRepeatType(void);
CALENDARUIKIT_EXPORT void *CUIKInvalidateToday(void);
CALENDARUIKIT_EXPORT void *CUIKInvalidateTodayAndDetermineIfChanged(void);
CALENDARUIKIT_EXPORT void *CUIKInvitationTitleColor(void);
CALENDARUIKIT_EXPORT void *CUIKIsDarkColor(void);
CALENDARUIKIT_EXPORT void *CUIKIsWeekdayNameFirst(void);
CALENDARUIKIT_EXPORT void *CUIKLaunchURLForEvent(void);
CALENDARUIKIT_EXPORT void *CUIKLaunchURLForEventInvitation(void);
CALENDARUIKIT_EXPORT void *CUIKLaunchURLForInbox(void);
CALENDARUIKIT_EXPORT void *CUIKLightStripeColorForColor(void);
CALENDARUIKIT_EXPORT void *CUIKListCellDimmedAlphaScale(void);
CALENDARUIKIT_EXPORT BOOL CUIKLocaleIsRightToLeft(void);
CALENDARUIKIT_EXPORT void *CUIKLocalizedStringForInteger(void);
CALENDARUIKIT_EXPORT void *CUIKLocalizedStringForIntegerWithMinimumTwoDigits(void);
CALENDARUIKIT_EXPORT void *CUIKLongDayLongMonthStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKLongDayStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKLongDayStringForDateNoYear(void);
CALENDARUIKIT_EXPORT void *CUIKLongStringForDateAndTime(void);
CALENDARUIKIT_EXPORT void *CUIKLongStringForDateWithCommaAndYear(void);
CALENDARUIKIT_EXPORT void *CUIKLongStringForMonth(void);
CALENDARUIKIT_EXPORT void *CUIKLongStringForMonthWithFormattingContext(void);
CALENDARUIKIT_EXPORT void *CUIKLongStringForWeekday(void);
CALENDARUIKIT_EXPORT void *CUIKLuminance(void);
CALENDARUIKIT_EXPORT void *CUIKMessageStringForEventInvitationNotification(void);
CALENDARUIKIT_EXPORT void *CUIKMessageStringForNotification(void);
CALENDARUIKIT_EXPORT void *CUIKMultiwindowAssert(void);
CALENDARUIKIT_EXPORT void *CUIKNSDateIsThisYear(void);
CALENDARUIKIT_EXPORT void *CUIKNSDateIsToday(void);
CALENDARUIKIT_EXPORT void *CUIKNeedsReplyBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKNeedsReplyStripeColor(void);
CALENDARUIKIT_EXPORT void *CUIKNewTimeProposerForNotification(void);
CALENDARUIKIT_EXPORT void *CUIKNotesFieldHasInlineExchangeAttachments(void);
CALENDARUIKIT_EXPORT void *CUIKNowComponents(void);
CALENDARUIKIT_EXPORT void *CUIKNowComponentsSystemTime(void);
CALENDARUIKIT_EXPORT void *CUIKNowDate(void);
CALENDARUIKIT_EXPORT void *CUIKNumberOfSecondsForCurrentTime(void);
CALENDARUIKIT_EXPORT void *CUIKOccurrenceLeadingIconAlphaScale(void);
CALENDARUIKIT_EXPORT void *CUIKOccurrenceSecondaryTextColor(void);
CALENDARUIKIT_EXPORT NSColor *CUIKOccurrenceSelectedTextColor(NSColor *color);
CALENDARUIKIT_EXPORT void *CUIKOccurrenceTextColor(void);
CALENDARUIKIT_EXPORT void *CUIKOnScreenAlphaValue(void);
CALENDARUIKIT_EXPORT void *CUIKOneIndexedWeekStart(void);
CALENDARUIKIT_EXPORT void *CUIKParticipantDisplaySort(void);
CALENDARUIKIT_EXPORT void *CUIKPerformWithResolvedColorForDynamicColor(void);
CALENDARUIKIT_EXPORT void *CUIKRecurrenceDateMatchesAnyDaySpecifiedInByDayList(void);
CALENDARUIKIT_EXPORT void *CUIKRecurrenceDateMatchesAnyDaySpecifiedInByMonthDayList(void);
CALENDARUIKIT_EXPORT void *CUIKRecurrenceFrequencyForRepeatType(void);
CALENDARUIKIT_EXPORT void *CUIKRecurrenceMonthMatchesAnyMonthSpecifiedInByMonthList(void);
CALENDARUIKIT_EXPORT void *CUIKRoundRectToScreenScale(void);
CALENDARUIKIT_EXPORT void *CUIKRoundToScreenScale(void);
CALENDARUIKIT_EXPORT void *CUIKScaleFactor(void);
CALENDARUIKIT_EXPORT NSColor *CUIKSecondaryTextColorForCalendarColorForStyle(NSColor *color, NSInteger style);
CALENDARUIKIT_EXPORT void *CUIKSelectedDeclinedBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKSelectedNeedsReplyBackgroundColor(void);
CALENDARUIKIT_EXPORT void *CUIKSelectedNeedsReplyStripeColor(void);
CALENDARUIKIT_EXPORT void *CUIKSelectedOnScreenAlphaValue(void);
CALENDARUIKIT_EXPORT void *CUIKSelectedTentativeStripeColor(void);
CALENDARUIKIT_EXPORT void *CUIKSetWeekStartOverrideForTests(void);
CALENDARUIKIT_EXPORT void *CUIKShortStringForDateWithMonthAndYear(void);
CALENDARUIKIT_EXPORT void *CUIKShortStringForDay(void);
CALENDARUIKIT_EXPORT void *CUIKShortStringForMonthYear(void);
CALENDARUIKIT_EXPORT void *CUIKShortStringMonthAndDay(void);
CALENDARUIKIT_EXPORT void *CUIKShortTZString(void);
CALENDARUIKIT_EXPORT void *CUIKShouldDisplayNotes(void);
CALENDARUIKIT_EXPORT void *CUIKShouldSaveStateInPreferences(void);
CALENDARUIKIT_EXPORT void *CUIKShouldShowTimezoneClarification(void);
CALENDARUIKIT_EXPORT void *CUIKShow24Hours(void);
CALENDARUIKIT_EXPORT void *CUIKSolariumIconEnabled(void);
CALENDARUIKIT_EXPORT void *CUIKSpaceBetweenDesignatorsAndHour(void);
CALENDARUIKIT_EXPORT void *CUIKStrikethroughColor(void);
CALENDARUIKIT_EXPORT void *CUIKStringAbbreviationForDayOfWeek(void);
CALENDARUIKIT_EXPORT void *CUIKStringAbbreviationForMonth(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDate(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateAndDayOfWeekInCalendarTimezone(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateAndDayOfWeekInCalendarTimezoneWithFormattingContext(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateAndDayOfWeekInTimezone(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateAndDayOfWeekSystemTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateAndTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateComponents(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateInCalendarTimezone(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDateWithCommaAndYear(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDayOfWeek(void);
CALENDARUIKIT_EXPORT void *CUIKStringForDayOfWeekNotStandalone(void);
CALENDARUIKIT_EXPORT void *CUIKStringForGMTTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringForHour(void);
CALENDARUIKIT_EXPORT void *CUIKStringForHourWithoutDesignator(void);
CALENDARUIKIT_EXPORT void *CUIKStringForMonth(void);
CALENDARUIKIT_EXPORT void *CUIKStringForMonthNumber(void);
CALENDARUIKIT_EXPORT void *CUIKStringForMonthYear(void);
CALENDARUIKIT_EXPORT void *CUIKStringForMonthYearWithFormattingContext(void);
CALENDARUIKIT_EXPORT void *CUIKStringForRecurrenceRule(void);
CALENDARUIKIT_EXPORT void *CUIKStringForRecurrenceRuleAndDate(void);
CALENDARUIKIT_EXPORT void *CUIKStringForRelativeOffset(void);
CALENDARUIKIT_EXPORT void *CUIKStringForRepeatType(void);
CALENDARUIKIT_EXPORT void *CUIKStringForRepeatTypeDetail(void);
CALENDARUIKIT_EXPORT void *CUIKStringForSystemTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringForTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringForTimeWithTZ(void);
CALENDARUIKIT_EXPORT void *CUIKStringForTimeWithTZIfDivergent(void);
CALENDARUIKIT_EXPORT void *CUIKStringForTimeWithoutDesignator(void);
CALENDARUIKIT_EXPORT void *CUIKStringForWeekdayNoYear(void);
CALENDARUIKIT_EXPORT void *CUIKStringForYear(void);
CALENDARUIKIT_EXPORT void *CUIKStringFromCGRect(void);
CALENDARUIKIT_EXPORT void *CUIKStringMonthDayYearTime(void);
CALENDARUIKIT_EXPORT void *CUIKStringMonthDayYearWithComma(void);
CALENDARUIKIT_EXPORT void *CUIKStringVeryShortAbbreviationForMonth(void);
CALENDARUIKIT_EXPORT void *CUIKStripInlineExchangeAttachmentsFromNotes(void);
CALENDARUIKIT_EXPORT void *CUIKSummaryColorForColor(void);
CALENDARUIKIT_EXPORT void *CUIKSymbolicColorWithName(void);
CALENDARUIKIT_EXPORT NSColor *CUIKTextColorForCalendarColorForStyle(NSColor *color, NSInteger style);
CALENDARUIKIT_EXPORT void *CUIKTimeIntervalStringForDates(void);
CALENDARUIKIT_EXPORT void *CUIKTimeZoneForChoice(void);
CALENDARUIKIT_EXPORT void *CUIKTimezoneClarificationStringForDates(void);
CALENDARUIKIT_EXPORT void *CUIKTimezonesDivergeAtDate(void);
CALENDARUIKIT_EXPORT void *CUIKTodayComponents(void);
CALENDARUIKIT_EXPORT void *CUIKTodayDate(void);
CALENDARUIKIT_EXPORT void *CUIKVeryShortStringForMonthYear(void);
CALENDARUIKIT_EXPORT void *CUIKWeekdayAbbreviations(void);
CALENDARUIKIT_EXPORT void *CUIKWeekdayVeryShortAbbreviations(void);
CALENDARUIKIT_EXPORT int CUIKZeroIndexedWeekStart(void);
CALENDARUIKIT_EXPORT void *CalAppKitHardPocketEnabled(void);
CALENDARUIKIT_EXPORT void *CalCanvasPocketEnabled(void);
CALENDARUIKIT_EXPORT void *CalCanvasPocketEventIndicatorEnabled(void);
CALENDARUIKIT_EXPORT void *CalInspectorPocketsEnabled(void);
CALENDARUIKIT_EXPORT void *CalRemindersSolariumEnabled(void);
CALENDARUIKIT_EXPORT void *CalShortDisplayStringForNotificationIdentity(void);
CALENDARUIKIT_EXPORT void *CalSolariumEnabled(void);
CALENDARUIKIT_EXPORT void *CalSplitViewEnabled(void);
CALENDARUIKIT_EXPORT void *CalSystemSolariumEnabled(void);
CALENDARUIKIT_EXPORT void *CalUIKitNavBarEnabled(void);
CALENDARUIKIT_EXPORT void *_CUIKFindWeekendsIfNeeded(void);
CALENDARUIKIT_EXPORT void *_CUIKShortTZString(void);
CALENDARUIKIT_EXPORT void *_ICalLaunchURLForEvent(void);
CALENDARUIKIT_EXPORT void *_initDateFormatterWithCommaAndYear(void);
CALENDARUIKIT_EXPORT void *_initFullDayFormatter(void);
CALENDARUIKIT_EXPORT void *_initLongDateFormatterWithCommaAndYear(void);
CALENDARUIKIT_EXPORT void *_initShortDayFormatter(void);
CALENDARUIKIT_EXPORT void *_initStandardTimeFormatter(void);
CALENDARUIKIT_EXPORT void *_initTimeWithoutDesignatorFormatter(void);
CALENDARUIKIT_EXPORT void *attributedStateGlyph(void);
CALENDARUIKIT_EXPORT void *attributedStatusGlyph(void);
CALENDARUIKIT_EXPORT void *colorForParticipationState(void);
CALENDARUIKIT_EXPORT void *glyphWithAttributes(void);
CALENDARUIKIT_EXPORT void *gylphForCUIKParticipantDisplayImageState(void);
CALENDARUIKIT_EXPORT void *gylphNameForCUIKParticipantDisplayImageState(void);
CALENDARUIKIT_EXPORT void *occurrenceKeyCopyDescription(void);
CALENDARUIKIT_EXPORT void *occurrenceKeyEquals(void);
CALENDARUIKIT_EXPORT void *occurrenceKeyHash(void);
CALENDARUIKIT_EXPORT void *occurrenceKeyRelease(void);
CALENDARUIKIT_EXPORT void *occurrenceKeyRetain(void);
CALENDARUIKIT_EXPORT void *stateForParticipationStatus(void);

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
CALENDARUIKIT_EXPORT @interface CUIKCompositeEditor : NSObject {
@private
	NSArray *_editors;
}
@property (nonatomic, readonly, copy) NSArray *editors;
- (instancetype)initWithEditors:(NSArray *)editors;
@end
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
CALENDARUIKIT_EXPORT @interface CUIKEditingManager : NSObject {
@private
	id _eventStore;
}
@property (nonatomic, readonly, retain) id eventStore;
- (instancetype)initWithEventStore:(id)eventStore;
@end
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
CALENDARUIKIT_EXPORT @interface CUIKUndoableEditor : NSObject {
@private
	id _editingManager;
}
@property (nonatomic, readonly, retain) id editingManager;
- (instancetype)initWithEditingManager:(id)editingManager;
@end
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
CALENDARUIKIT_EXPORT @interface CUIKUndoManager : NSUndoManager {
@private
	BOOL _disableUndoForOrganizerScheduling;
	id _decisionDelegate;
	id _commitDelegate;
	id _editingManagerProvider;
	BOOL _editingManagerProviderOwned;
}
+ (instancetype)systemUndoManager;
@property (nonatomic) BOOL disableUndoForOrganizerScheduling;
@property (nonatomic, assign) id decisionDelegate;
@property (nonatomic, assign) id commitDelegate;
@property (nonatomic, assign) id editingManagerProvider;
@end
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
