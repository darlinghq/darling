// CFLAGS: -Isrc/private-frameworks/CalendarUIKit/include -Isrc/private-frameworks/CalendarFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalendarUIKit -framework AppKit -framework CalendarFoundation -framework IconServices -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CalendarUIKit.framework (MRC). */

#if !defined(__LP64__)
#error "calendaruikit.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CalendarUIKit/CalendarUIKit.h>
#import <CalendarFoundation/CalendarFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "calendaruikit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CalendarUIKit.framework/Versions/A/CalendarUIKit";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CUIKAbbreviatedDayOfWeekForDate", "_CUIKAbbreviatedEnDashDayStringForDate", "_CUIKAbbreviatedStringMonthAndDay",
	"_CUIKAccessibilityIdentifierStringForRepeatType", "_CUIKAccessibilityIdentifierStringForRepeatTypeDetail",
	"_CUIKAdaptiveAbbreviatedEmDashDayStringForDate", "_CUIKAddInlineMenuItemArrayToArray", "_CUIKAddInlineMenuItemArrayToArrayWithTitle",
	"_CUIKAdjustColorLuminanceIfNeeded", "_CUIKAdjustColorToMinimumLuminance", "_CUIKAdjustedColorForBackgroundColor", "_CUIKAdjustedColorForColor",
	"_CUIKAlarmsViewModelTTLLocationStatusChangedNotification", "_CUIKAllDayBackgroundColor", "_CUIKAllDaySymbolName", "_CUIKAppTintColor",
	"_CUIKBackgroundColorForCalendarColorWithOpaqueForStyle", "_CUIKBaseColor", "_CUIKBirthdayMonthCalendarColor", "_CUIKBirthdaySymbolName",
	"_CUIKBlendColorsSourceOver", "_CUIKBundle", "_CUIKCalendar", "_CUIKCalendarDataSourceSearchResultsAvailableNotification",
	"_CUIKCalendarModelAccountErrorCountChangedNotification", "_CUIKCalendarModelAccountsInInitialSyncCountChangedNotification",
	"_CUIKCalendarModelBlacklistedNotification", "_CUIKCalendarModelCachedOccurrencesChangedNotification",
	"_CUIKCalendarModelCalendarsChangedNotification", "_CUIKCalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification",
	"_CUIKCalendarModelDayListDisplaySettingChangedNotification", "_CUIKCalendarModelDelegatesChangedNotification",
	"_CUIKCalendarModelDidUnlockNotification", "_CUIKCalendarModelDisplayedOccurrencesChangedFilteredAllKey",
	"_CUIKCalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification", "_CUIKCalendarModelDisplayedOccurrencesChangedGenerationKey",
	"_CUIKCalendarModelDisplayedOccurrencesChangedNotification", "_CUIKCalendarModelDisplayedOccurrencesChangedRangeEndKey",
	"_CUIKCalendarModelDisplayedOccurrencesChangedRangeStartKey", "_CUIKCalendarModelFilterChangedNotification",
	"_CUIKCalendarModelFocusModeConfigurationChangedNotification", "_CUIKCalendarModelIdentityChangedNotification",
	"_CUIKCalendarModelIgnoredErrorsChangedNotification", "_CUIKCalendarModelMonthDividedDisplaySettingChangedNotification",
	"_CUIKCalendarModelNotificationCountsChangedNotification", "_CUIKCalendarModelNotificationsChangedNotification",
	"_CUIKCalendarModelSearchResultsAvailableNotification", "_CUIKCalendarModelSelectedAttendeeChangedNotification",
	"_CUIKCalendarModelSelectedDateChangedNotification", "_CUIKCalendarModelSelectedOccurrencesChangedNotification",
	"_CUIKCalendarModelSignificantTimeChangeNotification", "_CUIKCalendarModelSignificantTimeChangeNotificationDayChangedKey",
	"_CUIKCalendarModelTimeZoneChangedNotification", "_CUIKCalendarModelTwoDayDisplaySettingChangedNotification",
	"_CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotification",
	"_CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey", "_CUIKCalendarNCDescriptionProfile", "_CUIKCalendarNCTitleProfile",
	"_CUIKCalendarNoboDescriptionProfile", "_CUIKCalendarNoboTitleProfile", "_CUIKCeilToScreenScale",
	"_CUIKCheckEventStartDateAgainstOccurrenceCacheBounds", "_CUIKColorBarColor", "_CUIKColorDarkenedToPercentageWithFinalAlpha", "_CUIKColorIsBlack",
	"_CUIKColorIsWhite", "_CUIKColorLightenedToPercentageWithFinalAlpha", "_CUIKColorMatchesColor", "_CUIKColorWithYUVA", "_CUIKCompareEKCalendars",
	"_CUIKCompareEKEvents", "_CUIKCompareEKEventsAsReminders", "_CUIKCompletedReminderSymbolName",
	"_CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge", "_CUIKContentSizeCategoryAccessibilityExtraExtraLarge",
	"_CUIKContentSizeCategoryAccessibilityExtraLarge", "_CUIKContentSizeCategoryAccessibilityLarge", "_CUIKContentSizeCategoryAccessibilityMedium",
	"_CUIKContentSizeCategoryAccessibilityPrefix", "_CUIKContentSizeCategoryExtraExtraExtraLarge", "_CUIKContentSizeCategoryExtraExtraLarge",
	"_CUIKContentSizeCategoryExtraLarge", "_CUIKContentSizeCategoryExtraSmall", "_CUIKContentSizeCategoryLarge", "_CUIKContentSizeCategoryMedium",
	"_CUIKContentSizeCategorySmall", "_CUIKContentSizeCategoryUnspecified", "_CUIKCreateStripedImage", "_CUIKCreateStripedNSImage",
	"_CUIKCurrentLocaleRequiresIndianLanguageAdjustments", "_CUIKCurrentLocaleRequiresUnabbrevatedMonthNames", "_CUIKDateForNewCalendarItemOnDay",
	"_CUIKDateRangeForNewEventOnDay", "_CUIKDayOfMonthStringForDate", "_CUIKDayOfWeekIsWeekend", "_CUIKDayRangeForOccurenceDates",
	"_CUIKDeclinedEventBackgroundColor", "_CUIKDecomposedAttendeeName", "_CUIKDescriptorForRequiredKeysForLabeledDisplayString", "_CUIKDetermineWeekStart",
	"_CUIKDisplayStringForAvailability", "_CUIKDisplayStringForNotificationIdentity", "_CUIKDisplayStringForTravelTimeUsingShortFormat",
	"_CUIKDisplayStringTravelTimeAndDuration", "_CUIKDisplayStringTravelToLocationWithRoutingModeAndDuration", "_CUIKDisplayedStoreTypeTitleForSource",
	"_CUIKDisplayedTitleForCalendar", "_CUIKDisplayedTitleForEvent", "_CUIKDisplayedTitleForEventWithOptions", "_CUIKDisplayedTitleForSource",
	"_CUIKDurationStringForDates", "_CUIKDurationStringForDatesWithDash", "_CUIKDurationStringForTimeInterval", "_CUIKEditorAlertDisplayerOptionKey",
	"_CUIKEnDashDayStringForDate", "_CUIKEtaAttributes", "_CUIKEventCommonPartStatDisplayTestsAndSpecificTest", "_CUIKEventDisplaysAsDeclined",
	"_CUIKEventDisplaysAsNeedsReply", "_CUIKEventDisplaysAsTentative", "_CUIKEventParticipantStatusForDisplay", "_CUIKFloorToScreenScale",
	"_CUIKGetAttributedStringForEventDetailWithURL", "_CUIKGetHourDesignators", "_CUIKGetOverlayCalendar", "_CUIKGetTypeAndEndDateForRecurrenceRules",
	"_CUIKGetWeekendDays", "_CUIKGetYUVA", "_CUIKGregorianUnitsForRecurrenceTypeAndInterval", "_CUIKHolidaySymbolName",
	"_CUIKIncompleteReminderSymbolName", "_CUIKIntegrationEventBackgroundColor", "_CUIKIntervalForRepeatType", "_CUIKInvalidateToday",
	"_CUIKInvalidateTodayAndDetermineIfChanged", "_CUIKInvitationTitleColor", "_CUIKIsDarkColor", "_CUIKIsWeekdayNameFirst", "_CUIKLaunchURLForEvent",
	"_CUIKLaunchURLForEventInvitation", "_CUIKLaunchURLForInbox", "_CUIKLightStripeColorForColor", "_CUIKListCellDimmedAlphaScale",
	"_CUIKLiveEditNotification", "_CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey", "_CUIKLocaleChangedNotification",
	"_CUIKLocaleIsRightToLeft", "_CUIKLocalizedStringForInteger", "_CUIKLocalizedStringForIntegerWithMinimumTwoDigits",
	"_CUIKLongDayLongMonthStringForDate", "_CUIKLongDayStringForDate", "_CUIKLongDayStringForDateNoYear", "_CUIKLongStringForDateAndTime",
	"_CUIKLongStringForDateWithCommaAndYear", "_CUIKLongStringForMonth", "_CUIKLongStringForMonthWithFormattingContext", "_CUIKLongStringForWeekday",
	"_CUIKLuminance", "_CUIKMessageStringForEventInvitationNotification", "_CUIKMessageStringForNotification", "_CUIKMultiwindowAssert",
	"_CUIKNSDateIsThisYear", "_CUIKNSDateIsToday", "_CUIKNeedsReplyBackgroundColor", "_CUIKNeedsReplyStripeColor", "_CUIKNewTimeProposerForNotification",
	"_CUIKNotesFieldHasInlineExchangeAttachments", "_CUIKNotificationDescriptionKeyAction", "_CUIKNotificationDescriptionKeyApp",
	"_CUIKNotificationDescriptionKeyBlocked", "_CUIKNotificationDescriptionKeyComment", "_CUIKNotificationDescriptionKeyConflict",
	"_CUIKNotificationDescriptionKeyConflictEventRange", "_CUIKNotificationDescriptionKeyDate", "_CUIKNotificationDescriptionKeyError",
	"_CUIKNotificationDescriptionKeyHintCancelled", "_CUIKNotificationDescriptionKeyImportantAttendee", "_CUIKNotificationDescriptionKeyMultipleComments",
	"_CUIKNotificationDescriptionKeyPerson", "_CUIKNotificationDescriptionKeyRecurrence", "_CUIKNotificationDescriptionKeySecondPerson",
	"_CUIKNotificationDescriptionKeyTimeProposals", "_CUIKNotificationDescriptionKeyTimeSensitive", "_CUIKNowComponents", "_CUIKNowComponentsSystemTime",
	"_CUIKNowDate", "_CUIKNumberOfSecondsForCurrentTime", "_CUIKOccurrenceCacheDayKey", "_CUIKOccurrenceCacheOccurrenceCountKey",
	"_CUIKOccurrenceCacheOccurrencesKey", "_CUIKOccurrenceInfoDateKey", "_CUIKOccurrenceInfoEventKey", "_CUIKOccurrenceInfoNextReminderDateKey",
	"_CUIKOccurrenceInfoObjectIDKey", "_CUIKOccurrenceLeadingIconAlphaScale", "_CUIKOccurrenceSecondaryTextColor", "_CUIKOccurrenceSelectedTextColor",
	"_CUIKOccurrenceTextColor", "_CUIKOnScreenAlphaValue", "_CUIKOneIndexedWeekStart", "_CUIKOverlayCalendarChangedNotification",
	"_CUIKParticipantDisplaySort", "_CUIKPasteboardTypeEvent", "_CUIKPerformWithResolvedColorForDynamicColor",
	"_CUIKPreferencesNotification_AllowSubscribedCalendarSpamDetection", "_CUIKPreferencesNotification_CalendarsExcludedFromNotifications",
	"_CUIKPreferencesNotification_DisableContinuity", "_CUIKPreferencesNotification_DrawDebugViewColors",
	"_CUIKPreferencesNotification_EventsInPhoneMonthView", "_CUIKPreferencesNotification_HideInlineDayViewInEventDetailsChanged",
	"_CUIKPreferencesNotification_HighColorCarplayChanged", "_CUIKPreferencesNotification_ImmediateAlarmCreation",
	"_CUIKPreferencesNotification_LargeListViewDisclosingEventDetails", "_CUIKPreferencesNotification_LocationSearchResultLimit",
	"_CUIKPreferencesNotification_MonthWeekScale", "_CUIKPreferencesNotification_NumDaysToShow", "_CUIKPreferencesNotification_OverlayCalendarID",
	"_CUIKPreferencesNotification_OverrideLocaleWeekends", "_CUIKPreferencesNotification_PromptForCommentWhenDeclining",
	"_CUIKPreferencesNotification_RequestSyncOnApplicationLaunch", "_CUIKPreferencesNotification_SelectedCalendarSyncHashesChanged",
	"_CUIKPreferencesNotification_SelectedCalendarsChanged", "_CUIKPreferencesNotification_ShortResumeToTodayTimeout",
	"_CUIKPreferencesNotification_ShowExperimentalUI", "_CUIKPreferencesNotification_ShowListView",
	"_CUIKPreferencesNotification_ShowMonthDividedListView", "_CUIKPreferencesNotification_ShowWeekNumbers",
	"_CUIKPreferencesNotification_ShowWindowDebugButton", "_CUIKPreferencesNotification_SwipeToDeleteEnabled",
	"_CUIKPreferencesNotification_ViewedTimeZoneAutomatic", "_CUIKPreferencesNotification_WeekStart", "_CUIKPreferencesNotification_WeekViewStartsOnToday",
	"_CUIKRecurrenceDateMatchesAnyDaySpecifiedInByDayList", "_CUIKRecurrenceDateMatchesAnyDaySpecifiedInByMonthDayList",
	"_CUIKRecurrenceFrequencyForRepeatType", "_CUIKRecurrenceMonthMatchesAnyMonthSpecifiedInByMonthList", "_CUIKRoundRectToScreenScale",
	"_CUIKRoundToScreenScale", "_CUIKScaleFactor", "_CUIKSecondaryTextColorForCalendarColorForStyle", "_CUIKSelectedDeclinedBackgroundColor",
	"_CUIKSelectedNeedsReplyBackgroundColor", "_CUIKSelectedNeedsReplyStripeColor", "_CUIKSelectedOnScreenAlphaValue", "_CUIKSelectedTentativeStripeColor",
	"_CUIKSetWeekStartOverrideForTests", "_CUIKShortStringForDateWithMonthAndYear", "_CUIKShortStringForDay", "_CUIKShortStringForMonthYear",
	"_CUIKShortStringMonthAndDay", "_CUIKShortTZString", "_CUIKShouldDisplayNotes", "_CUIKShouldSaveStateInPreferences",
	"_CUIKShouldShowTimezoneClarification", "_CUIKShow24Hours", "_CUIKSizeClassChangedNotification", "_CUIKSmallCapsAttributeName",
	"_CUIKSolariumIconEnabled", "_CUIKSpaceBetweenDesignatorsAndHour", "_CUIKStateCaptureNotification", "_CUIKStrikethroughColor",
	"_CUIKStringAbbreviationForDayOfWeek", "_CUIKStringAbbreviationForMonth", "_CUIKStringForDate", "_CUIKStringForDateAndDayOfWeekInCalendarTimezone",
	"_CUIKStringForDateAndDayOfWeekInCalendarTimezoneWithFormattingContext", "_CUIKStringForDateAndDayOfWeekInTimezone",
	"_CUIKStringForDateAndDayOfWeekSystemTime", "_CUIKStringForDateAndTime", "_CUIKStringForDateComponents", "_CUIKStringForDateInCalendarTimezone",
	"_CUIKStringForDateWithCommaAndYear", "_CUIKStringForDayOfWeek", "_CUIKStringForDayOfWeekNotStandalone", "_CUIKStringForGMTTime", "_CUIKStringForHour",
	"_CUIKStringForHourWithoutDesignator", "_CUIKStringForMonth", "_CUIKStringForMonthNumber", "_CUIKStringForMonthYear",
	"_CUIKStringForMonthYearWithFormattingContext", "_CUIKStringForRecurrenceRule", "_CUIKStringForRecurrenceRuleAndDate", "_CUIKStringForRelativeOffset",
	"_CUIKStringForRepeatType", "_CUIKStringForRepeatTypeDetail", "_CUIKStringForSystemTime", "_CUIKStringForTime", "_CUIKStringForTimeWithTZ",
	"_CUIKStringForTimeWithTZIfDivergent", "_CUIKStringForTimeWithoutDesignator", "_CUIKStringForWeekdayNoYear", "_CUIKStringForYear",
	"_CUIKStringFromCGRect", "_CUIKStringMonthDayYearTime", "_CUIKStringMonthDayYearWithComma", "_CUIKStringVeryShortAbbreviationForMonth",
	"_CUIKStripInlineExchangeAttachmentsFromNotes", "_CUIKSummaryColorForColor", "_CUIKSymbolicColorWithName", "_CUIKTextColorForCalendarColorForStyle",
	"_CUIKTimeIntervalStringForDates", "_CUIKTimeZoneForChoice", "_CUIKTimezoneClarificationStringForDates", "_CUIKTimezonesDivergeAtDate",
	"_CUIKTodayChangedNotification", "_CUIKTodayComponents", "_CUIKTodayDate", "_CUIKVeryShortStringForMonthYear", "_CUIKWeekdayAbbreviations",
	"_CUIKWeekdayVeryShortAbbreviations", "_CUIKZeroIndexedWeekStart", "_CalAppKitHardPocketEnabled", "_CalCanvasPocketEnabled",
	"_CalCanvasPocketEventIndicatorEnabled", "_CalInspectorPocketsEnabled", "_CalRemindersSolariumEnabled",
	"_CalShortDisplayStringForNotificationIdentity", "_CalSolariumEnabled", "_CalSplitViewEnabled", "_CalSystemSolariumEnabled", "_CalUIKitNavBarEnabled",
	"_CalendarPreferencesNotification_OverlayCalendarID", "_EKNS_Log_Undo", "_EKNS_Log_UserActions", "_OBJC_CLASS_$_CUIKAccountsController",
	"_OBJC_CLASS_$_CUIKAlarmDescriptionGenerator", "_OBJC_CLASS_$_CUIKAlarmsViewModel", "_OBJC_CLASS_$_CUIKAlertAction",
	"_OBJC_CLASS_$_CUIKAlertController", "_OBJC_CLASS_$_CUIKApplicationIconUtilities", "_OBJC_CLASS_$_CUIKAttachmentDownloadController",
	"_OBJC_CLASS_$_CUIKAttendeeDescriptionGenerator", "_OBJC_CLASS_$_CUIKAttendeeHeuristics", "_OBJC_CLASS_$_CUIKAttendeeUtils",
	"_OBJC_CLASS_$_CUIKAutocompleteUtils", "_OBJC_CLASS_$_CUIKAvailabilityDescriptionGenerator", "_OBJC_CLASS_$_CUIKAvailabilityUtils",
	"_OBJC_CLASS_$_CUIKAvatarImageRenderer", "_OBJC_CLASS_$_CUIKAvatarViewController", "_OBJC_CLASS_$_CUIKCalendarAccountGrouper",
	"_OBJC_CLASS_$_CUIKCalendarColor", "_OBJC_CLASS_$_CUIKCalendarDescriptionGenerator", "_OBJC_CLASS_$_CUIKCalendarInfo",
	"_OBJC_CLASS_$_CUIKCalendarListSorter", "_OBJC_CLASS_$_CUIKCalendarModel", "_OBJC_CLASS_$_CUIKCalendarModelSceneState",
	"_OBJC_CLASS_$_CUIKCalendarSpecialDayData", "_OBJC_CLASS_$_CUIKColorDeserializer", "_OBJC_CLASS_$_CUIKCompositeEditor",
	"_OBJC_CLASS_$_CUIKConferenceUtils", "_OBJC_CLASS_$_CUIKContactDescriptionGenerator", "_OBJC_CLASS_$_CUIKCreateFamilyCalendarFlowControllerManager",
	"_OBJC_CLASS_$_CUIKCreateOperation", "_OBJC_CLASS_$_CUIKDateDescriptionGenerator", "_OBJC_CLASS_$_CUIKDateFormatterCacheKey",
	"_OBJC_CLASS_$_CUIKDateStrings", "_OBJC_CLASS_$_CUIKDefaultAlarmPreferences", "_OBJC_CLASS_$_CUIKDefaultIconGenerator",
	"_OBJC_CLASS_$_CUIKDeleteCalendarsConfirmationInfo", "_OBJC_CLASS_$_CUIKDeleteCalendarsDecisionManager", "_OBJC_CLASS_$_CUIKDeleteOperation",
	"_OBJC_CLASS_$_CUIKDescriptionGenerator", "_OBJC_CLASS_$_CUIKDockTileView", "_OBJC_CLASS_$_CUIKEditingContext",
	"_OBJC_CLASS_$_CUIKEditingContextGroup", "_OBJC_CLASS_$_CUIKEditingManager", "_OBJC_CLASS_$_CUIKEventDescriptionGenerator",
	"_OBJC_CLASS_$_CUIKEventEditViewControllerManager", "_OBJC_CLASS_$_CUIKEventHeuristics", "_OBJC_CLASS_$_CUIKEventLoader",
	"_OBJC_CLASS_$_CUIKEventStoreEditor", "_OBJC_CLASS_$_CUIKFeatureAvailability", "_OBJC_CLASS_$_CUIKGroupInfo", "_OBJC_CLASS_$_CUIKIcon",
	"_OBJC_CLASS_$_CUIKIconDrawObject", "_OBJC_CLASS_$_CUIKIntegrationAlert", "_OBJC_CLASS_$_CUIKIntegrationAlertAction", "_OBJC_CLASS_$_CUIKInterface",
	"_OBJC_CLASS_$_CUIKInviteeDescriptionGenerator", "_OBJC_CLASS_$_CUIKLocationDescriptionGenerator", "_OBJC_CLASS_$_CUIKLogSubsystem",
	"_OBJC_CLASS_$_CUIKMacIconGenerator", "_OBJC_CLASS_$_CUIKMessageStrings", "_OBJC_CLASS_$_CUIKNotificationConflictCache",
	"_OBJC_CLASS_$_CUIKNotificationConflictCacheObject", "_OBJC_CLASS_$_CUIKNotificationDescriptionGenerator", "_OBJC_CLASS_$_CUIKORContentImageRequest",
	"_OBJC_CLASS_$_CUIKORContentPayload", "_OBJC_CLASS_$_CUIKORContentStrings", "_OBJC_CLASS_$_CUIKORFontUtils", "_OBJC_CLASS_$_CUIKORImageUtils",
	"_OBJC_CLASS_$_CUIKOROccurrenceState", "_OBJC_CLASS_$_CUIKOROccurrenceStateCachedLocation", "_OBJC_CLASS_$_CUIKORPayloadProvider",
	"_OBJC_CLASS_$_CUIKORStringGenerator", "_OBJC_CLASS_$_CUIKORTextDrawInfo", "_OBJC_CLASS_$_CUIKObjectGroup",
	"_OBJC_CLASS_$_CUIKOccurrenceCacheDataSource", "_OBJC_CLASS_$_CUIKOccurrenceCacheSearchDataSource", "_OBJC_CLASS_$_CUIKOccurrenceRenderer",
	"_OBJC_CLASS_$_CUIKOccurrenceSet", "_OBJC_CLASS_$_CUIKOccurrencesCollection", "_OBJC_CLASS_$_CUIKOverlayCalendar",
	"_OBJC_CLASS_$_CUIKPasteboardManager", "_OBJC_CLASS_$_CUIKPasteboardUtilities", "_OBJC_CLASS_$_CUIKPhoneNumberDescriptionGenerator",
	"_OBJC_CLASS_$_CUIKPreferences", "_OBJC_CLASS_$_CUIKRecurrenceRuleDescriptionGenerator", "_OBJC_CLASS_$_CUIKResliceOperation",
	"_OBJC_CLASS_$_CUIKRevertOperation", "_OBJC_CLASS_$_CUIKSaveOperation", "_OBJC_CLASS_$_CUIKSemiConstantCache",
	"_OBJC_CLASS_$_CUIKSingleDayTimelineLayout", "_OBJC_CLASS_$_CUIKSingleDayTimelineLayoutPartition",
	"_OBJC_CLASS_$_CUIKSingleDayTimelineOccurrenceBucket", "_OBJC_CLASS_$_CUIKSpanDecisionInfo", "_OBJC_CLASS_$_CUIKSplashScreenStrings",
	"_OBJC_CLASS_$_CUIKSubscribedCalendarManager", "_OBJC_CLASS_$_CUIKSubscribedCalendarUtilities", "_OBJC_CLASS_$_CUIKSubscribedHolidayCalendar",
	"_OBJC_CLASS_$_CUIKSuggestionCoalescedInfo", "_OBJC_CLASS_$_CUIKSuggestionDescriptionGenerator", "_OBJC_CLASS_$_CUIKTTLDescriptionGeneratorUtilities",
	"_OBJC_CLASS_$_CUIKTextProviderUtils", "_OBJC_CLASS_$_CUIKTimeIntervalTextProvider", "_OBJC_CLASS_$_CUIKTimeTextProvider",
	"_OBJC_CLASS_$_CUIKTimeToLeaveDescriptionGenerator", "_OBJC_CLASS_$_CUIKTodayInvalidationTimerWrapper",
	"_OBJC_CLASS_$_CUIKTravelAdvisoryDescriptionUtilities", "_OBJC_CLASS_$_CUIKTravelAdvisoryUtilities", "_OBJC_CLASS_$_CUIKUIAlarm",
	"_OBJC_CLASS_$_CUIKUndeleteFutureOperation", "_OBJC_CLASS_$_CUIKUndeletedObjectRecord", "_OBJC_CLASS_$_CUIKUndoManager",
	"_OBJC_CLASS_$_CUIKUndoableEditor", "_OBJC_CLASS_$_CUIKUnrevertOperation", "_OBJC_CLASS_$_CUIKUnsliceOperation",
	"_OBJC_CLASS_$_CUIKUpdatedEventProperties", "_OBJC_CLASS_$_CUIKUserActivity", "_OBJC_CLASS_$_CUIKUserActivityCalendarDate",
	"_OBJC_CLASS_$_CUIKUserActivityCalendarEvent", "_OBJC_CLASS_$_CUIKUserActivityNewEvent", "_OBJC_CLASS_$_CUIKUserActivityRemindersListCategory",
	"_OBJC_CLASS_$_CUIKUserActivityRemindersListDate", "_OBJC_CLASS_$_CUIKUserActivityRemindersListScheduled",
	"_OBJC_CLASS_$_CUIKUserActivityRemindersListSharedInvitation", "_OBJC_CLASS_$_CUIKUserActivityTomorrow", "_OBJC_CLASS_$_CUIKUserActivityWithSource",
	"_OBJC_CLASS_$_CUIKUserOperation", "_OBJC_CLASS_$_CUIKiCloudKVStore", "_OBJC_CLASS_$__TtC13CalendarUIKit28LocationDescriptionGenerator",
	"_OBJC_CLASS_$__TtC13CalendarUIKit34EventEditViewControllerManagerImpl",
	"_OBJC_CLASS_$__TtC13CalendarUIKit49CUIKCreateFamilyCalendarFlowControllerManagerImpl", "_OBJC_METACLASS_$_CUIKAccountsController",
	"_OBJC_METACLASS_$_CUIKAlarmDescriptionGenerator", "_OBJC_METACLASS_$_CUIKAlarmsViewModel", "_OBJC_METACLASS_$_CUIKAlertAction",
	"_OBJC_METACLASS_$_CUIKAlertController", "_OBJC_METACLASS_$_CUIKApplicationIconUtilities", "_OBJC_METACLASS_$_CUIKAttachmentDownloadController",
	"_OBJC_METACLASS_$_CUIKAttendeeDescriptionGenerator", "_OBJC_METACLASS_$_CUIKAttendeeHeuristics", "_OBJC_METACLASS_$_CUIKAttendeeUtils",
	"_OBJC_METACLASS_$_CUIKAutocompleteUtils", "_OBJC_METACLASS_$_CUIKAvailabilityDescriptionGenerator", "_OBJC_METACLASS_$_CUIKAvailabilityUtils",
	"_OBJC_METACLASS_$_CUIKAvatarImageRenderer", "_OBJC_METACLASS_$_CUIKAvatarViewController", "_OBJC_METACLASS_$_CUIKCalendarAccountGrouper",
	"_OBJC_METACLASS_$_CUIKCalendarColor", "_OBJC_METACLASS_$_CUIKCalendarDescriptionGenerator", "_OBJC_METACLASS_$_CUIKCalendarInfo",
	"_OBJC_METACLASS_$_CUIKCalendarListSorter", "_OBJC_METACLASS_$_CUIKCalendarModel", "_OBJC_METACLASS_$_CUIKCalendarModelSceneState",
	"_OBJC_METACLASS_$_CUIKCalendarSpecialDayData", "_OBJC_METACLASS_$_CUIKColorDeserializer", "_OBJC_METACLASS_$_CUIKCompositeEditor",
	"_OBJC_METACLASS_$_CUIKConferenceUtils", "_OBJC_METACLASS_$_CUIKContactDescriptionGenerator",
	"_OBJC_METACLASS_$_CUIKCreateFamilyCalendarFlowControllerManager", "_OBJC_METACLASS_$_CUIKCreateOperation",
	"_OBJC_METACLASS_$_CUIKDateDescriptionGenerator", "_OBJC_METACLASS_$_CUIKDateFormatterCacheKey", "_OBJC_METACLASS_$_CUIKDateStrings",
	"_OBJC_METACLASS_$_CUIKDefaultAlarmPreferences", "_OBJC_METACLASS_$_CUIKDefaultIconGenerator", "_OBJC_METACLASS_$_CUIKDeleteCalendarsConfirmationInfo",
	"_OBJC_METACLASS_$_CUIKDeleteCalendarsDecisionManager", "_OBJC_METACLASS_$_CUIKDeleteOperation", "_OBJC_METACLASS_$_CUIKDescriptionGenerator",
	"_OBJC_METACLASS_$_CUIKDockTileView", "_OBJC_METACLASS_$_CUIKEditingContext", "_OBJC_METACLASS_$_CUIKEditingContextGroup",
	"_OBJC_METACLASS_$_CUIKEditingManager", "_OBJC_METACLASS_$_CUIKEventDescriptionGenerator", "_OBJC_METACLASS_$_CUIKEventEditViewControllerManager",
	"_OBJC_METACLASS_$_CUIKEventHeuristics", "_OBJC_METACLASS_$_CUIKEventLoader", "_OBJC_METACLASS_$_CUIKEventStoreEditor",
	"_OBJC_METACLASS_$_CUIKFeatureAvailability", "_OBJC_METACLASS_$_CUIKGroupInfo", "_OBJC_METACLASS_$_CUIKIcon", "_OBJC_METACLASS_$_CUIKIconDrawObject",
	"_OBJC_METACLASS_$_CUIKIntegrationAlert", "_OBJC_METACLASS_$_CUIKIntegrationAlertAction", "_OBJC_METACLASS_$_CUIKInterface",
	"_OBJC_METACLASS_$_CUIKInviteeDescriptionGenerator", "_OBJC_METACLASS_$_CUIKLocationDescriptionGenerator", "_OBJC_METACLASS_$_CUIKLogSubsystem",
	"_OBJC_METACLASS_$_CUIKMacIconGenerator", "_OBJC_METACLASS_$_CUIKMessageStrings", "_OBJC_METACLASS_$_CUIKNotificationConflictCache",
	"_OBJC_METACLASS_$_CUIKNotificationConflictCacheObject", "_OBJC_METACLASS_$_CUIKNotificationDescriptionGenerator",
	"_OBJC_METACLASS_$_CUIKORContentImageRequest", "_OBJC_METACLASS_$_CUIKORContentPayload", "_OBJC_METACLASS_$_CUIKORContentStrings",
	"_OBJC_METACLASS_$_CUIKORFontUtils", "_OBJC_METACLASS_$_CUIKORImageUtils", "_OBJC_METACLASS_$_CUIKOROccurrenceState",
	"_OBJC_METACLASS_$_CUIKOROccurrenceStateCachedLocation", "_OBJC_METACLASS_$_CUIKORPayloadProvider", "_OBJC_METACLASS_$_CUIKORStringGenerator",
	"_OBJC_METACLASS_$_CUIKORTextDrawInfo", "_OBJC_METACLASS_$_CUIKObjectGroup", "_OBJC_METACLASS_$_CUIKOccurrenceCacheDataSource",
	"_OBJC_METACLASS_$_CUIKOccurrenceCacheSearchDataSource", "_OBJC_METACLASS_$_CUIKOccurrenceRenderer", "_OBJC_METACLASS_$_CUIKOccurrenceSet",
	"_OBJC_METACLASS_$_CUIKOccurrencesCollection", "_OBJC_METACLASS_$_CUIKOverlayCalendar", "_OBJC_METACLASS_$_CUIKPasteboardManager",
	"_OBJC_METACLASS_$_CUIKPasteboardUtilities", "_OBJC_METACLASS_$_CUIKPhoneNumberDescriptionGenerator", "_OBJC_METACLASS_$_CUIKPreferences",
	"_OBJC_METACLASS_$_CUIKRecurrenceRuleDescriptionGenerator", "_OBJC_METACLASS_$_CUIKResliceOperation", "_OBJC_METACLASS_$_CUIKRevertOperation",
	"_OBJC_METACLASS_$_CUIKSaveOperation", "_OBJC_METACLASS_$_CUIKSemiConstantCache", "_OBJC_METACLASS_$_CUIKSingleDayTimelineLayout",
	"_OBJC_METACLASS_$_CUIKSingleDayTimelineLayoutPartition", "_OBJC_METACLASS_$_CUIKSingleDayTimelineOccurrenceBucket",
	"_OBJC_METACLASS_$_CUIKSpanDecisionInfo", "_OBJC_METACLASS_$_CUIKSplashScreenStrings", "_OBJC_METACLASS_$_CUIKSubscribedCalendarManager",
	"_OBJC_METACLASS_$_CUIKSubscribedCalendarUtilities", "_OBJC_METACLASS_$_CUIKSubscribedHolidayCalendar",
	"_OBJC_METACLASS_$_CUIKSuggestionCoalescedInfo", "_OBJC_METACLASS_$_CUIKSuggestionDescriptionGenerator",
	"_OBJC_METACLASS_$_CUIKTTLDescriptionGeneratorUtilities", "_OBJC_METACLASS_$_CUIKTextProviderUtils", "_OBJC_METACLASS_$_CUIKTimeIntervalTextProvider",
	"_OBJC_METACLASS_$_CUIKTimeTextProvider", "_OBJC_METACLASS_$_CUIKTimeToLeaveDescriptionGenerator",
	"_OBJC_METACLASS_$_CUIKTodayInvalidationTimerWrapper", "_OBJC_METACLASS_$_CUIKTravelAdvisoryDescriptionUtilities",
	"_OBJC_METACLASS_$_CUIKTravelAdvisoryUtilities", "_OBJC_METACLASS_$_CUIKUIAlarm", "_OBJC_METACLASS_$_CUIKUndeleteFutureOperation",
	"_OBJC_METACLASS_$_CUIKUndeletedObjectRecord", "_OBJC_METACLASS_$_CUIKUndoManager", "_OBJC_METACLASS_$_CUIKUndoableEditor",
	"_OBJC_METACLASS_$_CUIKUnrevertOperation", "_OBJC_METACLASS_$_CUIKUnsliceOperation", "_OBJC_METACLASS_$_CUIKUpdatedEventProperties",
	"_OBJC_METACLASS_$_CUIKUserActivity", "_OBJC_METACLASS_$_CUIKUserActivityCalendarDate", "_OBJC_METACLASS_$_CUIKUserActivityCalendarEvent",
	"_OBJC_METACLASS_$_CUIKUserActivityNewEvent", "_OBJC_METACLASS_$_CUIKUserActivityRemindersListCategory",
	"_OBJC_METACLASS_$_CUIKUserActivityRemindersListDate", "_OBJC_METACLASS_$_CUIKUserActivityRemindersListScheduled",
	"_OBJC_METACLASS_$_CUIKUserActivityRemindersListSharedInvitation", "_OBJC_METACLASS_$_CUIKUserActivityTomorrow",
	"_OBJC_METACLASS_$_CUIKUserActivityWithSource", "_OBJC_METACLASS_$_CUIKUserOperation", "_OBJC_METACLASS_$_CUIKiCloudKVStore",
	"_OBJC_METACLASS_$__TtC13CalendarUIKit28LocationDescriptionGenerator", "_OBJC_METACLASS_$__TtC13CalendarUIKit34EventEditViewControllerManagerImpl",
	"_OBJC_METACLASS_$__TtC13CalendarUIKit49CUIKCreateFamilyCalendarFlowControllerManagerImpl", "__CUIKFindWeekendsIfNeeded", "__CUIKShortTZString",
	"__ICalLaunchURLForEvent", "__initDateFormatterWithCommaAndYear", "__initFullDayFormatter", "__initLongDateFormatterWithCommaAndYear",
	"__initShortDayFormatter", "__initStandardTimeFormatter", "__initTimeWithoutDesignatorFormatter", "_attributedStateGlyph", "_attributedStatusGlyph",
	"_colorForParticipationState", "_glyphWithAttributes", "_gylphForCUIKParticipantDisplayImageState", "_gylphNameForCUIKParticipantDisplayImageState",
	"_occurrenceKeyCopyDescription", "_occurrenceKeyEquals", "_occurrenceKeyHash", "_occurrenceKeyRelease", "_occurrenceKeyRetain",
	"_stateForParticipationStatus",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CUIKAlarmsViewModelTTLLocationStatusChangedNotification", "CUIKAlarmsViewModelTTLLocationStatusChangedNotification"},
	{"CUIKAllDaySymbolName", "calendar.circle.fill"}, {"CUIKBirthdaySymbolName", "gift.circle.fill"},
	{"CUIKCalendarDataSourceSearchResultsAvailableNotification", "CalendarDataSourceSearchResultsAvailable"},
	{"CUIKCalendarModelAccountErrorCountChangedNotification", "CalendarModelAccountErrorCountChangedNotification"},
	{"CUIKCalendarModelAccountsInInitialSyncCountChangedNotification", "CalendarModelAccountsInInitialSyncCountChangedNotification"},
	{"CUIKCalendarModelBlacklistedNotification", "CalendarModelBlacklistedNotification"},
	{"CUIKCalendarModelCachedOccurrencesChangedNotification", "CalendarModelCachedOccurrencesChangedNotification"},
	{"CUIKCalendarModelCalendarsChangedNotification", "CalendarModelCalendarsChangedNotification"},
	{"CUIKCalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification", "CalendarModelCollapsedSectionIdentifiersPreferenceRequiresSavingNotification"},
	{"CUIKCalendarModelDayListDisplaySettingChangedNotification", "CalendarModelDayListDisplaySettingChangedNotification"},
	{"CUIKCalendarModelDelegatesChangedNotification", "CalendarModelDelegatesChangedNotification"},
	{"CUIKCalendarModelDidUnlockNotification", "CalendarModelDidUnlockNotification"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedFilteredAllKey", "CalendarModelDisplayedOccurrencesChangedFilteredAllKey"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification", "CalendarModelDisplayedOccurrencesChangedForTheFirstTimeNotification"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedGenerationKey", "CalendarModelDisplayedOccurrencesChangedGenerationKey"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedNotification", "CalendarModelDisplayedOccurrencesChangedNotification"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedRangeEndKey", "CalendarModelDisplayedOccurrencesChangedRangeEndKey"},
	{"CUIKCalendarModelDisplayedOccurrencesChangedRangeStartKey", "CalendarModelDisplayedOccurrencesChangedRangeStartKey"},
	{"CUIKCalendarModelFilterChangedNotification", "CalendarModelFilterChangedNotification"},
	{"CUIKCalendarModelFocusModeConfigurationChangedNotification", "CalendarModelFocusModeConfigurationChangedNotification"},
	{"CUIKCalendarModelIdentityChangedNotification", "CalendarModelIdentityChangedNotification"},
	{"CUIKCalendarModelIgnoredErrorsChangedNotification", "CalendarModelIgnoredErrorsChangedNotification"},
	{"CUIKCalendarModelMonthDividedDisplaySettingChangedNotification", "CalendarModelMonthDividedDisplaySettingChangedNotification"},
	{"CUIKCalendarModelNotificationCountsChangedNotification", "CalendarModelNotificationCountsChangedNotification"},
	{"CUIKCalendarModelNotificationsChangedNotification", "CalendarModelNotificationsChangedNotification"},
	{"CUIKCalendarModelSearchResultsAvailableNotification", "CalendarModelSearchResultsAvailable"},
	{"CUIKCalendarModelSelectedAttendeeChangedNotification", "CalendarModelSelectedAttendeeChangedNotification"},
	{"CUIKCalendarModelSelectedDateChangedNotification", "CalendarModelSelectedDateChangedNotification"},
	{"CUIKCalendarModelSelectedOccurrencesChangedNotification", "CalendarModelSelectedOccurrencesChangedNotification"},
	{"CUIKCalendarModelSignificantTimeChangeNotification", "CalendarModelSignificantTimeChangeNotification"},
	{"CUIKCalendarModelSignificantTimeChangeNotificationDayChangedKey", "CalendarModelSignificantTimeChangeNotificationDayChangedKey"},
	{"CUIKCalendarModelTimeZoneChangedNotification", "CalendarModelTimeZoneChangedNotification"},
	{"CUIKCalendarModelTwoDayDisplaySettingChangedNotification", "CalendarModelTwoDayDisplaySettingChangedNotification"},
	{"CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotification", "CalendarModelVisibleCalendarPreferenceRequiresSavingNotification"},
	{"CUIKCalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey", "CalendarModelVisibleCalendarPreferenceRequiresSavingNotificationReasonKey"},
	{"CUIKCompletedReminderSymbolName", "circle.inset.filled"},
	{"CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge", "CUIKContentSizeCategoryAccessibilityExtraExtraExtraLarge"},
	{"CUIKContentSizeCategoryAccessibilityExtraExtraLarge", "CUIKContentSizeCategoryAccessibilityExtraExtraLarge"},
	{"CUIKContentSizeCategoryAccessibilityExtraLarge", "CUIKContentSizeCategoryAccessibilityExtraLarge"},
	{"CUIKContentSizeCategoryAccessibilityLarge", "CUIKContentSizeCategoryAccessibilityLarge"},
	{"CUIKContentSizeCategoryAccessibilityMedium", "CUIKContentSizeCategoryAccessibilityMedium"},
	{"CUIKContentSizeCategoryAccessibilityPrefix", "CUIKContentSizeCategoryAccessibility"},
	{"CUIKContentSizeCategoryExtraExtraExtraLarge", "CUIKContentSizeCategoryExtraExtraExtraLarge"},
	{"CUIKContentSizeCategoryExtraExtraLarge", "CUIKContentSizeCategoryExtraExtraLarge"},
	{"CUIKContentSizeCategoryExtraLarge", "CUIKContentSizeCategoryExtraLarge"}, {"CUIKContentSizeCategoryExtraSmall", "CUIKContentSizeCategoryExtraSmall"},
	{"CUIKContentSizeCategoryLarge", "CUIKContentSizeCategoryLarge"}, {"CUIKContentSizeCategoryMedium", "CUIKContentSizeCategoryMedium"},
	{"CUIKContentSizeCategorySmall", "CUIKContentSizeCategorySmall"}, {"CUIKContentSizeCategoryUnspecified", "CUIKContentSizeCategoryUnspecified"},
	{"CUIKEditorAlertDisplayerOptionKey", "alertDisplayer"}, {"CUIKEtaAttributes", "CUIKEtaAttributes"}, {"CUIKHolidaySymbolName", "star.circle.fill"},
	{"CUIKIncompleteReminderSymbolName", "circle"}, {"CUIKLiveEditNotification", "CUIKLiveEditNotification"},
	{"CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey", "CUIKLiveEditNotificationModifiedObjectUniqueIdentifiersUserInfoKey"},
	{"CUIKLocaleChangedNotification", "CalLocaleChangedNotification"}, {"CUIKNotificationDescriptionKeyAction", "Action"},
	{"CUIKNotificationDescriptionKeyApp", "AppName"}, {"CUIKNotificationDescriptionKeyBlocked", "Blocked"},
	{"CUIKNotificationDescriptionKeyComment", "Comment"}, {"CUIKNotificationDescriptionKeyConflict", "Conflict"},
	{"CUIKNotificationDescriptionKeyConflictEventRange", "ConflictEventRange"}, {"CUIKNotificationDescriptionKeyDate", "Date"},
	{"CUIKNotificationDescriptionKeyError", "Error"}, {"CUIKNotificationDescriptionKeyHintCancelled", "Cancelled"},
	{"CUIKNotificationDescriptionKeyImportantAttendee", "ImportantAttendee"}, {"CUIKNotificationDescriptionKeyMultipleComments", "MultipleComments"},
	{"CUIKNotificationDescriptionKeyPerson", "Person"}, {"CUIKNotificationDescriptionKeyRecurrence", "Recurrence"},
	{"CUIKNotificationDescriptionKeySecondPerson", "2ndPerson"}, {"CUIKNotificationDescriptionKeyTimeProposals", "TimeProposals"},
	{"CUIKNotificationDescriptionKeyTimeSensitive", "TimeSensitive"}, {"CUIKOccurrenceCacheDayKey", "day"},
	{"CUIKOccurrenceCacheOccurrenceCountKey", "occurrenceCount"}, {"CUIKOccurrenceCacheOccurrencesKey", "occurrences"},
	{"CUIKOccurrenceInfoDateKey", "occurrenceDate"}, {"CUIKOccurrenceInfoEventKey", "event"},
	{"CUIKOccurrenceInfoNextReminderDateKey", "nextReminderDate"}, {"CUIKOccurrenceInfoObjectIDKey", "objectID"},
	{"CUIKOverlayCalendarChangedNotification", "CUIKOverlayCalendarChangedNotification"},
	{"CUIKPasteboardTypeEvent", "com.apple.calendar.pasteboard.event"},
	{"CUIKPreferencesNotification_AllowSubscribedCalendarSpamDetection", "com.apple.mobilecal.preference.notification.AllowSubscribedCalendarSpamDetection"},
	{"CUIKPreferencesNotification_CalendarsExcludedFromNotifications", "com.apple.mobilecal.preference.notification.calendarsExcludedFromNotifications"},
	{"CUIKPreferencesNotification_DisableContinuity", "com.apple.mobilecal.preference.notification.DisableContinuity"},
	{"CUIKPreferencesNotification_DrawDebugViewColors", "com.apple.mobilecal.preference.notification.drawDebugViewColors"},
	{"CUIKPreferencesNotification_EventsInPhoneMonthView", "com.apple.mobilecal.preference.notification.eventsInMonthView"},
	{"CUIKPreferencesNotification_HideInlineDayViewInEventDetailsChanged", "com.apple.mobilecal.preference.notification.HideInlineDayViewInEventDetailsChanged"},
	{"CUIKPreferencesNotification_HighColorCarplayChanged", "com.apple.mobilecal.preference.notification.HighColorCarplayChanged"},
	{"CUIKPreferencesNotification_ImmediateAlarmCreation", "com.apple.mobilecal.preference.notification.immediateAlarmCreation"},
	{"CUIKPreferencesNotification_LargeListViewDisclosingEventDetails", "com.apple.mobilecal.preference.notification.largeListViewDisclosingEventDetails"},
	{"CUIKPreferencesNotification_LocationSearchResultLimit", "com.apple.mobilecal.preference.notification.LocationSearchResultLimit"},
	{"CUIKPreferencesNotification_MonthWeekScale", "com.apple.mobilecal.preference.notification.monthWeekScale"},
	{"CUIKPreferencesNotification_NumDaysToShow", "com.apple.mobilecal.preference.notification.numDaysToShow"},
	{"CUIKPreferencesNotification_OverlayCalendarID", "com.apple.mobilecal.preference.notification.overlayCalendarID"},
	{"CUIKPreferencesNotification_OverrideLocaleWeekends", "com.apple.mobilecal.preference.notification.OverrideLocaleWeekends"},
	{"CUIKPreferencesNotification_PromptForCommentWhenDeclining", "com.apple.mobilecal.preference.notification.PromptForCommentWhenDeclining"},
	{"CUIKPreferencesNotification_RequestSyncOnApplicationLaunch", "com.apple.mobilecal.preference.notification.requestSyncOnApplicationLaunch"},
	{"CUIKPreferencesNotification_SelectedCalendarSyncHashesChanged", "com.apple.mobilecal.preference.notification.selectedCalendarSyncHashesChanged"},
	{"CUIKPreferencesNotification_SelectedCalendarsChanged", "com.apple.eventkit.preference.notification.deselectedCalendarIdentifiers"},
	{"CUIKPreferencesNotification_ShortResumeToTodayTimeout", "com.apple.mobilecal.preference.notification.shortResumeToTodayTimeout"},
	{"CUIKPreferencesNotification_ShowExperimentalUI", "com.apple.mobilecal.preference.notification.ShowExperimentalUI"},
	{"CUIKPreferencesNotification_ShowListView", "com.apple.mobilecal.preference.notification.showlistview"},
	{"CUIKPreferencesNotification_ShowMonthDividedListView", "com.apple.mobilecal.preference.notification.showmonthDividedListView"},
	{"CUIKPreferencesNotification_ShowWeekNumbers", "com.apple.mobilecal.preference.notification.showweeknumbers"},
	{"CUIKPreferencesNotification_ShowWindowDebugButton", "com.apple.mobilecal.preference.notification.showWindowDebugButton"},
	{"CUIKPreferencesNotification_SwipeToDeleteEnabled", "com.apple.mobilecal.preference.notification.swipeToDeleteEnabled"},
	{"CUIKPreferencesNotification_ViewedTimeZoneAutomatic", "com.apple.mobilecal.preference.notification.viewedTimeZoneAutomatic"},
	{"CUIKPreferencesNotification_WeekStart", "com.apple.mobilecal.preference.notification.weekStart"},
	{"CUIKPreferencesNotification_WeekViewStartsOnToday", "com.apple.mobilecal.preference.notification.weekViewStartsOnToday"},
	{"CUIKSizeClassChangedNotification", "CalSizeClassChangedNotification"}, {"CUIKSmallCapsAttributeName", "CUIKSmallCapsAttributeName"},
	{"CUIKStateCaptureNotification", "CUIKStateCaptureNotification"}, {"CUIKTodayChangedNotification", "CalTodayChangedNotification"},
	{"CalendarPreferencesNotification_OverlayCalendarID", "com.apple.mobilecal.preference.notification.overlayCalendarID"},
	{"EKNS_Log_Undo", "com.apple.eventkit.log.undo"}, {"EKNS_Log_UserActions", "com.apple.eventkit.log.useractions"},
};

static const char *const kFunctions[] = {
	"CUIKAbbreviatedEnDashDayStringForDate", "CUIKAbbreviatedStringMonthAndDay",
	"CUIKAccessibilityIdentifierStringForRepeatType", "CUIKAccessibilityIdentifierStringForRepeatTypeDetail",
	"CUIKAdaptiveAbbreviatedEmDashDayStringForDate", "CUIKAddInlineMenuItemArrayToArray", "CUIKAddInlineMenuItemArrayToArrayWithTitle",
	"CUIKAdjustColorLuminanceIfNeeded", "CUIKAdjustColorToMinimumLuminance", "CUIKAdjustedColorForBackgroundColor", "CUIKAdjustedColorForColor",
	"CUIKAllDayBackgroundColor", "CUIKAppTintColor", "CUIKBackgroundColorForCalendarColorWithOpaqueForStyle", "CUIKBaseColor",
	"CUIKBirthdayMonthCalendarColor", "CUIKBlendColorsSourceOver", "CUIKBundle", "CUIKCalendar", "CUIKCalendarNCDescriptionProfile",
	"CUIKCalendarNCTitleProfile", "CUIKCalendarNoboDescriptionProfile", "CUIKCalendarNoboTitleProfile", "CUIKCeilToScreenScale",
	"CUIKCheckEventStartDateAgainstOccurrenceCacheBounds", "CUIKColorDarkenedToPercentageWithFinalAlpha", "CUIKColorIsBlack",
	"CUIKColorIsWhite", "CUIKColorLightenedToPercentageWithFinalAlpha", "CUIKColorMatchesColor", "CUIKColorWithYUVA", "CUIKCompareEKCalendars",
	"CUIKCompareEKEvents", "CUIKCompareEKEventsAsReminders", "CUIKCreateStripedImage", "CUIKCreateStripedNSImage",
	"CUIKCurrentLocaleRequiresIndianLanguageAdjustments", "CUIKCurrentLocaleRequiresUnabbrevatedMonthNames",
	"CUIKDayOfWeekIsWeekend", "CUIKDayRangeForOccurenceDates",
	"CUIKDeclinedEventBackgroundColor", "CUIKDecomposedAttendeeName", "CUIKDescriptorForRequiredKeysForLabeledDisplayString", "CUIKDetermineWeekStart",
	"CUIKDisplayStringForAvailability", "CUIKDisplayStringForNotificationIdentity", "CUIKDisplayStringForTravelTimeUsingShortFormat",
	"CUIKDisplayStringTravelTimeAndDuration", "CUIKDisplayStringTravelToLocationWithRoutingModeAndDuration", "CUIKDisplayedStoreTypeTitleForSource",
	"CUIKDisplayedTitleForCalendar", "CUIKDisplayedTitleForEvent", "CUIKDisplayedTitleForEventWithOptions", "CUIKDisplayedTitleForSource",
	"CUIKDurationStringForDates", "CUIKDurationStringForDatesWithDash", "CUIKDurationStringForTimeInterval", "CUIKEnDashDayStringForDate",
	"CUIKEventCommonPartStatDisplayTestsAndSpecificTest", "CUIKEventDisplaysAsDeclined", "CUIKEventDisplaysAsNeedsReply", "CUIKEventDisplaysAsTentative",
	"CUIKEventParticipantStatusForDisplay", "CUIKFloorToScreenScale", "CUIKGetAttributedStringForEventDetailWithURL", "CUIKGetHourDesignators",
	"CUIKGetOverlayCalendar", "CUIKGetTypeAndEndDateForRecurrenceRules", "CUIKGetWeekendDays", "CUIKGetYUVA",
	"CUIKGregorianUnitsForRecurrenceTypeAndInterval", "CUIKIntegrationEventBackgroundColor", "CUIKIntervalForRepeatType", "CUIKInvalidateToday",
	"CUIKInvalidateTodayAndDetermineIfChanged", "CUIKInvitationTitleColor", "CUIKIsDarkColor", "CUIKIsWeekdayNameFirst", "CUIKLaunchURLForEvent",
	"CUIKLaunchURLForEventInvitation", "CUIKLaunchURLForInbox", "CUIKLightStripeColorForColor", "CUIKListCellDimmedAlphaScale",
	"CUIKLocalizedStringForInteger", "CUIKLocalizedStringForIntegerWithMinimumTwoDigits", "CUIKLongDayLongMonthStringForDate", "CUIKLongDayStringForDate",
	"CUIKLongDayStringForDateNoYear", "CUIKLongStringForDateAndTime", "CUIKLongStringForDateWithCommaAndYear", "CUIKLongStringForMonth",
	"CUIKLongStringForMonthWithFormattingContext", "CUIKLongStringForWeekday", "CUIKLuminance", "CUIKMessageStringForEventInvitationNotification",
	"CUIKMessageStringForNotification", "CUIKMultiwindowAssert", "CUIKNSDateIsThisYear", "CUIKNSDateIsToday", "CUIKNeedsReplyBackgroundColor",
	"CUIKNeedsReplyStripeColor", "CUIKNewTimeProposerForNotification", "CUIKNotesFieldHasInlineExchangeAttachments", "CUIKNowComponents",
	"CUIKNowComponentsSystemTime", "CUIKNowDate", "CUIKNumberOfSecondsForCurrentTime", "CUIKOccurrenceLeadingIconAlphaScale",
	"CUIKOccurrenceSecondaryTextColor", "CUIKOccurrenceTextColor", "CUIKOnScreenAlphaValue", "CUIKOneIndexedWeekStart",
	"CUIKParticipantDisplaySort", "CUIKPerformWithResolvedColorForDynamicColor", "CUIKRecurrenceDateMatchesAnyDaySpecifiedInByDayList",
	"CUIKRecurrenceDateMatchesAnyDaySpecifiedInByMonthDayList", "CUIKRecurrenceFrequencyForRepeatType",
	"CUIKRecurrenceMonthMatchesAnyMonthSpecifiedInByMonthList", "CUIKRoundRectToScreenScale", "CUIKRoundToScreenScale", "CUIKScaleFactor",
	"CUIKSelectedDeclinedBackgroundColor", "CUIKSelectedNeedsReplyBackgroundColor",
	"CUIKSelectedNeedsReplyStripeColor", "CUIKSelectedOnScreenAlphaValue", "CUIKSelectedTentativeStripeColor", "CUIKSetWeekStartOverrideForTests",
	"CUIKShortStringForDateWithMonthAndYear", "CUIKShortStringForDay", "CUIKShortStringForMonthYear", "CUIKShortStringMonthAndDay", "CUIKShortTZString",
	"CUIKShouldDisplayNotes", "CUIKShouldSaveStateInPreferences", "CUIKShouldShowTimezoneClarification", "CUIKShow24Hours", "CUIKSolariumIconEnabled",
	"CUIKSpaceBetweenDesignatorsAndHour", "CUIKStrikethroughColor", "CUIKStringAbbreviationForDayOfWeek", "CUIKStringAbbreviationForMonth",
	"CUIKStringForDate", "CUIKStringForDateAndDayOfWeekInCalendarTimezone", "CUIKStringForDateAndDayOfWeekInCalendarTimezoneWithFormattingContext",
	"CUIKStringForDateAndDayOfWeekInTimezone", "CUIKStringForDateAndDayOfWeekSystemTime", "CUIKStringForDateAndTime", "CUIKStringForDateComponents",
	"CUIKStringForDateInCalendarTimezone", "CUIKStringForDateWithCommaAndYear", "CUIKStringForDayOfWeek", "CUIKStringForDayOfWeekNotStandalone",
	"CUIKStringForGMTTime", "CUIKStringForHour", "CUIKStringForHourWithoutDesignator", "CUIKStringForMonth", "CUIKStringForMonthNumber",
	"CUIKStringForMonthYear", "CUIKStringForMonthYearWithFormattingContext", "CUIKStringForRecurrenceRule", "CUIKStringForRecurrenceRuleAndDate",
	"CUIKStringForRelativeOffset", "CUIKStringForRepeatType", "CUIKStringForRepeatTypeDetail", "CUIKStringForSystemTime", "CUIKStringForTime",
	"CUIKStringForTimeWithTZ", "CUIKStringForTimeWithTZIfDivergent", "CUIKStringForTimeWithoutDesignator", "CUIKStringForWeekdayNoYear",
	"CUIKStringForYear", "CUIKStringFromCGRect", "CUIKStringMonthDayYearTime", "CUIKStringMonthDayYearWithComma",
	"CUIKStringVeryShortAbbreviationForMonth", "CUIKStripInlineExchangeAttachmentsFromNotes", "CUIKSummaryColorForColor", "CUIKSymbolicColorWithName",
	"CUIKTimeIntervalStringForDates", "CUIKTimeZoneForChoice", "CUIKTimezoneClarificationStringForDates",
	"CUIKTimezonesDivergeAtDate", "CUIKTodayComponents", "CUIKTodayDate", "CUIKVeryShortStringForMonthYear", "CUIKWeekdayAbbreviations",
	"CUIKWeekdayVeryShortAbbreviations", "CalAppKitHardPocketEnabled", "CalCanvasPocketEnabled",
	"CalCanvasPocketEventIndicatorEnabled", "CalInspectorPocketsEnabled", "CalRemindersSolariumEnabled", "CalShortDisplayStringForNotificationIdentity",
	"CalSolariumEnabled", "CalSplitViewEnabled", "CalSystemSolariumEnabled", "CalUIKitNavBarEnabled", "_CUIKFindWeekendsIfNeeded", "_CUIKShortTZString",
	"_ICalLaunchURLForEvent", "_initDateFormatterWithCommaAndYear", "_initFullDayFormatter", "_initLongDateFormatterWithCommaAndYear",
	"_initShortDayFormatter", "_initStandardTimeFormatter", "_initTimeWithoutDesignatorFormatter", "attributedStateGlyph", "attributedStatusGlyph",
	"colorForParticipationState", "glyphWithAttributes", "gylphForCUIKParticipantDisplayImageState", "gylphNameForCUIKParticipantDisplayImageState",
	"occurrenceKeyCopyDescription", "occurrenceKeyEquals", "occurrenceKeyHash", "occurrenceKeyRelease", "occurrenceKeyRetain",
	"stateForParticipationStatus",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 129,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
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
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++has_ext;
				else if (strstr(nm, "/CalendarFoundation.framework/") && ends_with(nm, "/CalendarFoundation")) ++has_ext;
				else if (strstr(nm, "/IconServices.framework/") && ends_with(nm, "/IconServices")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 6 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 3 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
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
	{"CUIKAlarmDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKAttendeeDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKContactDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKCreateOperation", "CUIKUserOperation"},
	{"CUIKDateDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKDeleteOperation", "CUIKUserOperation"},
	{"CUIKDockTileView", "NSView"},
	{"CUIKEventDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKIcon", "ISIcon"},
	{"CUIKNotificationDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKOccurrenceCacheSearchDataSource", "CUIKOccurrenceCacheDataSource"},
	{"CUIKPhoneNumberDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKRecurrenceRuleDescriptionGenerator", "CUIKDescriptionGenerator"},
	{"CUIKResliceOperation", "CUIKSaveOperation"},
	{"CUIKRevertOperation", "CUIKUserOperation"},
	{"CUIKSaveOperation", "CUIKUserOperation"},
	{"CUIKUndeleteFutureOperation", "CUIKCreateOperation"},
	{"CUIKUndoManager", "NSUndoManager"},
	{"CUIKUnrevertOperation", "CUIKRevertOperation"},
	{"CUIKUnsliceOperation", "CUIKSaveOperation"},
	{"CUIKUserActivityCalendarDate", "CUIKUserActivity"},
	{"CUIKUserActivityCalendarEvent", "CUIKUserActivityWithSource"},
	{"CUIKUserActivityNewEvent", "CUIKUserActivity"},
	{"CUIKUserActivityRemindersListCategory", "CUIKUserActivityWithSource"},
	{"CUIKUserActivityRemindersListDate", "CUIKUserActivity"},
	{"CUIKUserActivityRemindersListScheduled", "CUIKUserActivity"},
	{"CUIKUserActivityRemindersListSharedInvitation", "CUIKUserActivityWithSource"},
	{"CUIKUserActivityTomorrow", "CUIKUserActivityCalendarDate"},
	{"CUIKUserActivityWithSource", "CUIKUserActivity"},
};

// The functions with a real result.
static const char *const kRealFunctions[] = {
	"CUIKAbbreviatedDayOfWeekForDate",
	"CUIKDayOfMonthStringForDate",
	"CUIKDateForNewCalendarItemOnDay",
	"CUIKDateRangeForNewEventOnDay",
	"CUIKLocaleIsRightToLeft",
	"CUIKZeroIndexedWeekStart",
	"CUIKColorBarColor",
	"CUIKOccurrenceSelectedTextColor",
	"CUIKTextColorForCalendarColorForStyle",
	"CUIKSecondaryTextColorForCalendarColorForStyle",
};

static int check_color(NSColor *got, double r, double g, double b, const char *what)
{
	NSColor *c = [got colorUsingColorSpaceName:NSCalibratedRGBColorSpace];
	if (c && fabs([c redComponent] - r) < 0.006 && fabs([c greenComponent] - g) < 0.006 && fabs([c blueComponent] - b) < 0.006) return 0;
	fprintf(stderr, "FAIL %s: %.3f %.3f %.3f\n", what, c ? [c redComponent] : -1, c ? [c greenComponent] : -1, c ? [c blueComponent] : -1);
	return 1;
}

#define RGB(r, g, b) [NSColor colorWithCalibratedRed:(r) green:(g) blue:(b) alpha:1]
static int check_colors(void)
{
	int f = 0;
	NSColor *red = RGB(1, 0, 0), *white = RGB(1, 1, 1), *blue = RGB(0.2, 0.4, 0.8), *green = RGB(0, 0.5, 0), *yellow = RGB(1, 1, 0.8);
	f += check_color(CUIKColorBarColor(red), 1, 0, 0, "bar red");
	f += check_color(CUIKColorBarColor(white), 0.8, 0.8, 0.8, "bar white");
	f += check_color(CUIKColorBarColor(RGB(0.95, 0.95, 0.95)), 0.95, 0.95, 0.95, "bar light grey");
	f += check_color(CUIKColorBarColor(RGB(0.98, 0.98, 0.98)), 0.8, 0.8, 0.8, "bar near white");
	f += check_color(CUIKColorBarColor(yellow), 1, 1, 0.8, "bar light yellow");
	f += check_color(CUIKTextColorForCalendarColorForStyle(blue, 0), 0.2, 0.4, 0.8, "text 0");
	f += check_color(CUIKTextColorForCalendarColorForStyle(blue, 1), 0.1, 0.2, 0.4, "text 1");
	f += check_color(CUIKTextColorForCalendarColorForStyle(white, 1), 0.5, 0.5, 0.5, "text 1 white");
	f += check_color(CUIKTextColorForCalendarColorForStyle(blue, 2), 0.287, 0.488, 0.888, "text 2 blue");
	f += check_color(CUIKTextColorForCalendarColorForStyle(green, 2), 0.160, 0.662, 0.160, "text 2 green");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0, 0, 0), 2), 0.447, 0.447, 0.447, "text 2 black");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0, 0, 1), 2), 0.297, 0.297, 1.301, "text 2 pure blue");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0, 0, 0.5), 2), 0.314, 0.314, 0.816, "text 2 dark blue");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0.5, 0, 0), 2), 0.776, 0.274, 0.274, "text 2 dark red");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0.1, 0.1, 0.1), 2), 0.405, 0.405, 0.404, "text 2 grey 0.1");
	f += check_color(CUIKTextColorForCalendarColorForStyle(RGB(0.45, 0.45, 0.45), 2), 0.487, 0.488, 0.487, "text 2 grey 0.45");
	f += check_color(CUIKTextColorForCalendarColorForStyle(yellow, 2), 1, 1, 0.8, "text 2 yellow");
	f += check_color(CUIKSecondaryTextColorForCalendarColorForStyle(white, 0), 0.64, 0.64, 0.64, "secondary 0");
	f += check_color(CUIKSecondaryTextColorForCalendarColorForStyle(blue, 1), 0.15, 0.3, 0.6, "secondary 1");
	f += check_color(CUIKSecondaryTextColorForCalendarColorForStyle(blue, 2), 0.229, 0.390, 0.711, "secondary 2");
	f += check_color(CUIKOccurrenceSelectedTextColor(blue), 1, 1, 1, "selected");
	NSColor *half = [NSColor colorWithCalibratedRed:0 green:0 blue:0.5 alpha:0.5];
	for (NSInteger style = 0; style < 3; ++style)
		if (fabs([CUIKSecondaryTextColorForCalendarColorForStyle(half, style) alphaComponent] - 0.5) > 0.006) { fprintf(stderr, "FAIL alpha\n"); ++f; }
	if (CUIKColorBarColor(nil) || CUIKTextColorForCalendarColorForStyle(nil, 2) || CUIKSecondaryTextColorForCalendarColorForStyle(nil, 1)) { fprintf(stderr, "FAIL nil colour\n"); ++f; }
	return f;
}

static int check_dates(void)
{
	int f = 0;
	NSCalendar *cal = [NSCalendar currentCalendar];
	NSDateComponents *c = [[[NSDateComponents alloc] init] autorelease];
	[c setYear:2026]; [c setMonth:12]; [c setDay:27]; [c setHour:12];
	NSDate *sunday = [cal dateFromComponents:c];
	if (![CUIKDayOfMonthStringForDate(sunday) isEqualToString:@"27"]) { fprintf(stderr, "FAIL day of month\n"); ++f; }
	NSString *lang = [[NSLocale currentLocale] objectForKey:NSLocaleLanguageCode];
	if ([lang isEqualToString:@"en"] && ![CUIKAbbreviatedDayOfWeekForDate(sunday) isEqualToString:@"Sun"]) { fprintf(stderr, "FAIL day of week\n"); ++f; }
	if (CUIKZeroIndexedWeekStart() != (int)[cal firstWeekday] - 1) { fprintf(stderr, "FAIL week start\n"); ++f; }
	if ([lang isEqualToString:@"en"] && CUIKLocaleIsRightToLeft()) { fprintf(stderr, "FAIL direction\n"); ++f; }

	const NSUInteger units = NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitDay | NSCalendarUnitHour | NSCalendarUnitMinute | NSCalendarUnitSecond;
	NSDateComponents *n, *today, *day, *other, *after;
	NSDate *now, *next, *otherStart;
	CalDateRange *range, *otherRange;
	do { // again if the hour changed in between
		now = [NSDate date];
		n = [cal components:units fromDate:now];
		next = CUIKDateForNewCalendarItemOnDay(now);
		range = CUIKDateRangeForNewEventOnDay(now);
		otherRange = CUIKDateRangeForNewEventOnDay([now dateByAddingTimeInterval:5 * 86400]);
		today = [cal components:units fromDate:next];
		day = [cal components:units fromDate:[now dateByAddingTimeInterval:5 * 86400]];
		otherStart = CUIKDateForNewCalendarItemOnDay([now dateByAddingTimeInterval:5 * 86400]);
		other = [cal components:units fromDate:otherStart];
		after = [cal components:units fromDate:[NSDate date]];
	} while ([after hour] != [n hour]);
	// When the clock changes, the next full hour can have another number, or be up to two hours away.
	NSTimeInterval wait = [next timeIntervalSinceDate:now];
	BOOL late = [n hour] == 23;
	NSTimeZone *tz = [cal timeZone];
	BOOL sameOffset = [tz secondsFromGMTForDate:now] == [tz secondsFromGMTForDate:[now dateByAddingTimeInterval:5 * 86400]];
	if ([today day] != [n day] || (late ? [today hour] != 23 : [today hour] != [n hour] + 1 && (wait <= 0 || wait > 3600)) || [today minute] || [today second]) { fprintf(stderr, "FAIL new item today\n"); ++f; }
	if ([other month] != [day month] || [other day] != [day day] || (sameOffset && [other hour] != [n hour]) || [other minute] || [other second]) { fprintf(stderr, "FAIL new item on another day\n"); ++f; }
	if (![[range startDate] isEqual:next] || [range duration] != 3600 || ![[otherRange startDate] isEqual:otherStart] || [otherRange duration] != 3600 || CUIKDateRangeForNewEventOnDay(nil)) { fprintf(stderr, "FAIL new event range\n"); ++f; }
	if (CUIKDateForNewCalendarItemOnDay(nil) || CUIKDayOfMonthStringForDate(nil)) { fprintf(stderr, "FAIL nil date\n"); ++f; }
	return f;
}

static int check_undo(void)
{
	int f = 0;
	NSMutableArray *a = [NSMutableArray array];
	CUIKUndoManager *um = [[CUIKUndoManager alloc] init];
	[um setGroupsByEvent:NO];
	[um beginUndoGrouping];
	[[um prepareWithInvocationTarget:a] addObject:@"x"];
	[um endUndoGrouping];
	if ([a count] != 0 || ![um canUndo]) { fprintf(stderr, "FAIL undo not recorded\n"); ++f; }
	[um undo];
	if ([a count] != 1) { fprintf(stderr, "FAIL undo not performed\n"); ++f; }
	[um release];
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
	unsigned int expected_ivc = 0;
	if (strcmp(name, "CUIKCompositeEditor") == 0 || strcmp(name, "CUIKEditingManager") == 0 ||
	    strcmp(name, "CUIKUndoableEditor") == 0) expected_ivc = 1;
	else if (strcmp(name, "CUIKUndoManager") == 0) expected_ivc = 5;
	if (ivc != expected_ivc) { fprintf(stderr, "FAIL ivars %s=%u (expected %u)\n", name, ivc, expected_ivc); ++f; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cuikPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cuikPipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cuikClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cuikClosedClsIndSel"), 0, name);
	BOOL gui = [cls isSubclassOfClass:[NSResponder class]];
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) { fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]); }
	if (!inst && gui) { printf("SKIP instance of %s: init failed (no window server?)\n", name); return f; }
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cuikPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cuikPipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cuikClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cuikClosedInstIndSel"), 0, name);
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
		for (size_t i = 0; i < sizeof(kRealFunctions) / sizeof(kRealFunctions[0]); ++i)
			f += check_sym_owner(dlsym(h, kRealFunctions[i]), hdr, kRealFunctions[i]);
		f += check_colors();
		f += check_dates();
		f += check_undo();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL calendaruikit_test: %d\n", f); return 1; }
		printf("PASS: calendaruikit_test\n");
		return 0;
	}
}
