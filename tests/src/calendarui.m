// CFLAGS: -Isrc/private-frameworks/CalendarUI/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalendarUI -framework AppKit -framework MapKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CalendarUI.framework (MRC). */

#if !defined(__LP64__)
#error "calendarui.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CalendarUI/CalendarUI.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "calendarui.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CalendarUI.framework/Versions/A/CalendarUI";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CALGroupPboardType", "_CALLocationPboardType", "_CALPixelAlignedPoint", "_CALPixelAlignedRect", "_CALPixelAlignedSize", "_CALResourcePboardType",
	"_CalAccountsNS_CertificatePanel", "_CalLaunchSuggestedEventURLString", "_CalLinkColorAttributeName", "_CalOffsetToCenterNumberWithFont",
	"_CalRoundToScreenScale", "_CalTextDirectionIsLeftToRight", "_CalUILocationErrorDomain", "_CalUIRecentlyUsedTimeZonesKey", "_CalendarUIBundle",
	"_CustomMenuItemTag", "_DIFFERENCE_DIAMETER", "_DOT_DIAMETER", "_EKUIAttendeePasteboardType", "_EKUIGadgetContainerBetweenSpacing",
	"_EKUIGadgetContainerBetweenSpacingExpanded", "_EKUIGadgetContainerBottomSpacing", "_EKUIGadgetContainerBottomSpacingExpanded",
	"_EKUIGadgetContainerBottomSpacingLast", "_EKUIGadgetContainerConditionKey", "_EKUIGadgetContainerSpacingKey", "_EKUIGadgetContainerTopSpacing",
	"_EKUIGadgetContainerTopSpacingExpanded", "_FloatingMenuItemTag", "_MaxRecentlyUsedTimeZones", "_MinNumOfNewTimeOptions", "_NoneMenuItemTag",
	"_OBJC_CLASS_$_AllDayContentView", "_OBJC_CLASS_$_CALSoundFile", "_OBJC_CLASS_$_CALSoundFileManager", "_OBJC_CLASS_$_CachedMenuElement",
	"_OBJC_CLASS_$_CalMenuItem", "_OBJC_CLASS_$_CalUIAXMiniMonthProxy", "_OBJC_CLASS_$_CalUIAXScrollView", "_OBJC_CLASS_$_CalUIAXTextField",
	"_OBJC_CLASS_$_CalUIAccordionViewController", "_OBJC_CLASS_$_CalUIAlarmUtilities", "_OBJC_CLASS_$_CalUIAutoCompleteField",
	"_OBJC_CLASS_$_CalUIAutoCompleteFieldController", "_OBJC_CLASS_$_CalUIAutoLayout", "_OBJC_CLASS_$_CalUIBackgroundColorView",
	"_OBJC_CLASS_$_CalUIBackgroundImageView", "_OBJC_CLASS_$_CalUIBackgroundSegmentView", "_OBJC_CLASS_$_CalUIBoxOccurrenceContentView",
	"_OBJC_CLASS_$_CalUIBoxOccurrenceTravelTimeView", "_OBJC_CLASS_$_CalUICalendarColorSwatch", "_OBJC_CLASS_$_CalUICalendarInfoViewController",
	"_OBJC_CLASS_$_CalUICalendarPickerTouchBarItemController", "_OBJC_CLASS_$_CalUICandidateTouchBar", "_OBJC_CLASS_$_CalUICertificatePanelController",
	"_OBJC_CLASS_$_CalUIColorPicker", "_OBJC_CLASS_$_CalUIColorPickerButton", "_OBJC_CLASS_$_CalUIControlView",
	"_OBJC_CLASS_$_CalUICustomRecurrenceWindowController", "_OBJC_CLASS_$_CalUIDateItemView", "_OBJC_CLASS_$_CalUIDatePickerTouchBar",
	"_OBJC_CLASS_$_CalUIDateScrubberTouchBar", "_OBJC_CLASS_$_CalUIDateViewLabel", "_OBJC_CLASS_$_CalUIDayMiniMonthDayCell",
	"_OBJC_CLASS_$_CalUIDayMiniMonthView", "_OBJC_CLASS_$_CalUIDayMiniMonthWeekNameCell", "_OBJC_CLASS_$_CalUIDayViewAllDayView",
	"_OBJC_CLASS_$_CalUIDayViewGadget", "_OBJC_CLASS_$_CalUIDayViewGadgetController", "_OBJC_CLASS_$_CalUIDayViewGadgetDefaultAppearance",
	"_OBJC_CLASS_$_CalUIDayViewGadgetOccurrence", "_OBJC_CLASS_$_CalUIDayViewTimeLineView", "_OBJC_CLASS_$_CalUIDayViewVibrantTextField",
	"_OBJC_CLASS_$_CalUIDelayedHoverButton", "_OBJC_CLASS_$_CalUIDelayedHoverButtonTableCellView", "_OBJC_CLASS_$_CalUIDividerView",
	"_OBJC_CLASS_$_CalUIEKIdentityUtils", "_OBJC_CLASS_$_CalUIEqualWidthsSegmentedControl", "_OBJC_CLASS_$_CalUIEventTimeViewController",
	"_OBJC_CLASS_$_CalUIEventViewReportJunkControl", "_OBJC_CLASS_$_CalUIEventViewTouchBar", "_OBJC_CLASS_$_CalUIFastStackView",
	"_OBJC_CLASS_$_CalUIFlippedView", "_OBJC_CLASS_$_CalUIFontSmoothedTextField", "_OBJC_CLASS_$_CalUIGadgetViewTouchBar",
	"_OBJC_CLASS_$_CalUIHyperlinkButton", "_OBJC_CLASS_$_CalUIHyperlinkButtonCell", "_OBJC_CLASS_$_CalUIHyperlinkTextView",
	"_OBJC_CLASS_$_CalUIIntegerFormatter", "_OBJC_CLASS_$_CalUILabel", "_OBJC_CLASS_$_CalUILayerBackedView", "_OBJC_CLASS_$_CalUIListViewAllDayEventCell",
	"_OBJC_CLASS_$_CalUIListViewCell", "_OBJC_CLASS_$_CalUIListViewCellBackground", "_OBJC_CLASS_$_CalUIListViewReminderCell",
	"_OBJC_CLASS_$_CalUIListViewTimedEventCell", "_OBJC_CLASS_$_CalUILocationSearchManager", "_OBJC_CLASS_$_CalUILocationSuggestionManager",
	"_OBJC_CLASS_$_CalUILocationSuggestionResult", "_OBJC_CLASS_$_CalUILogSubsystem", "_OBJC_CLASS_$_CalUIMiniMonthViewFormatter",
	"_OBJC_CLASS_$_CalUIOccurrenceTableCellView", "_OBJC_CLASS_$_CalUIOccurrenceUtilities", "_OBJC_CLASS_$_CalUIPasswordPanelController",
	"_OBJC_CLASS_$_CalUIPopupContentView", "_OBJC_CLASS_$_CalUIPopupWindow", "_OBJC_CLASS_$_CalUIPopupWindowState",
	"_OBJC_CLASS_$_CalUIResettingScrollViewController", "_OBJC_CLASS_$_CalUIResizingTextField", "_OBJC_CLASS_$_CalUIRowView",
	"_OBJC_CLASS_$_CalUISuggestionsField", "_OBJC_CLASS_$_CalUISuggestionsFieldController", "_OBJC_CLASS_$_CalUISuggestionsTable",
	"_OBJC_CLASS_$_CalUISuggestionsWindow", "_OBJC_CLASS_$_CalUITextFieldCell", "_OBJC_CLASS_$_CalUITextFieldEditor",
	"_OBJC_CLASS_$_CalUITimeZoneCityPickerController", "_OBJC_CLASS_$_CalUITimeZonePicker", "_OBJC_CLASS_$_CalUITouchBarUtilities",
	"_OBJC_CLASS_$_CalUIUtilities", "_OBJC_CLASS_$_CalUIVibrantDividerRowView", "_OBJC_CLASS_$_CalUIVibrantView",
	"_OBJC_CLASS_$_CalUIViewWithCornerRadius", "_OBJC_CLASS_$_CalUIVoiceOverFriendlyMatrix", "_OBJC_CLASS_$_DottedLineView",
	"_OBJC_CLASS_$_EKCalendarViewController", "_OBJC_CLASS_$_EKEventViewController", "_OBJC_CLASS_$_EKEventViewControllerDefaultImpl",
	"_OBJC_CLASS_$_EKEventViewControllerSettings", "_OBJC_CLASS_$_EKUIAbstractTimeZoneGadget", "_OBJC_CLASS_$_EKUIAcceptMaybeDeclineGadget",
	"_OBJC_CLASS_$_EKUIAddIgnoreGadget", "_OBJC_CLASS_$_EKUIAlarmButton", "_OBJC_CLASS_$_EKUIAlarmCompositeGadget", "_OBJC_CLASS_$_EKUIAlarmContainerView",
	"_OBJC_CLASS_$_EKUIAlarmGadget", "_OBJC_CLASS_$_EKUIAlarmSummaryGadget", "_OBJC_CLASS_$_EKUIAllDayGadget", "_OBJC_CLASS_$_EKUIAllDayToggleGadget",
	"_OBJC_CLASS_$_EKUIAttachmentCellView", "_OBJC_CLASS_$_EKUIAttachmentGadget", "_OBJC_CLASS_$_EKUIAttachmentLinkCellView",
	"_OBJC_CLASS_$_EKUIAttachmentTableView", "_OBJC_CLASS_$_EKUIAttachmentTokenAttachmentCell", "_OBJC_CLASS_$_EKUIAttachmentTokenAttachmentLinkCell",
	"_OBJC_CLASS_$_EKUIAttendeeCommentCompositeGadget", "_OBJC_CLASS_$_EKUIAttendeeCommentSingleGadget", "_OBJC_CLASS_$_EKUIAttendeeFreeBusyInfo",
	"_OBJC_CLASS_$_EKUIAttendeeTokenAttachmentCell", "_OBJC_CLASS_$_EKUIAttendeesControlContainer", "_OBJC_CLASS_$_EKUIAttendeesGadget",
	"_OBJC_CLASS_$_EKUIAutocompleteView", "_OBJC_CLASS_$_EKUIAvailabilityGadget", "_OBJC_CLASS_$_EKUIButton", "_OBJC_CLASS_$_EKUICalendarGadget",
	"_OBJC_CLASS_$_EKUICalendarPopUpButton", "_OBJC_CLASS_$_EKUICalendarPopUpButtonCell", "_OBJC_CLASS_$_EKUICallButton",
	"_OBJC_CLASS_$_EKUIClickThoughTextField", "_OBJC_CLASS_$_EKUIClickThroughImage", "_OBJC_CLASS_$_EKUIColorBarGadgetContainer",
	"_OBJC_CLASS_$_EKUICommentGadget", "_OBJC_CLASS_$_EKUICompositeGadget", "_OBJC_CLASS_$_EKUICompositeView", "_OBJC_CLASS_$_EKUIConferenceNoteGadget",
	"_OBJC_CLASS_$_EKUIConferenceToken", "_OBJC_CLASS_$_EKUIConferenceURLGadget", "_OBJC_CLASS_$_EKUIContactAllAttendeesGadget",
	"_OBJC_CLASS_$_EKUICountField", "_OBJC_CLASS_$_EKUICustomAlarmView", "_OBJC_CLASS_$_EKUICustomAlarmViewController",
	"_OBJC_CLASS_$_EKUICustomRepeatDescriptionField", "_OBJC_CLASS_$_EKUICustomRepeatDescriptionGadget", "_OBJC_CLASS_$_EKUIDateTimeGadget",
	"_OBJC_CLASS_$_EKUIDateTimeGadgetContainer", "_OBJC_CLASS_$_EKUIDateTimeSummaryGadget", "_OBJC_CLASS_$_EKUIDoneButtonGadget",
	"_OBJC_CLASS_$_EKUIDueGadget", "_OBJC_CLASS_$_EKUIEditingField", "_OBJC_CLASS_$_EKUIEndRepeatGadget", "_OBJC_CLASS_$_EKUIEndTimeGadget",
	"_OBJC_CLASS_$_EKUIEndTimeZoneGadget", "_OBJC_CLASS_$_EKUIErrorButton", "_OBJC_CLASS_$_EKUIFamilySummaryGadget", "_OBJC_CLASS_$_EKUIFileItem",
	"_OBJC_CLASS_$_EKUIFlexibleItemView", "_OBJC_CLASS_$_EKUIFlexibleLayoutItem", "_OBJC_CLASS_$_EKUIGadget", "_OBJC_CLASS_$_EKUIGadgetContainer",
	"_OBJC_CLASS_$_EKUIGadgetContainerAnimation", "_OBJC_CLASS_$_EKUIGadgetContainerAnimator", "_OBJC_CLASS_$_EKUIGadgetContainerView",
	"_OBJC_CLASS_$_EKUIGadgetIconView", "_OBJC_CLASS_$_EKUIGadgetScrollView", "_OBJC_CLASS_$_EKUIGadgetView",
	"_OBJC_CLASS_$_EKUIImportedEventNoticeGadget", "_OBJC_CLASS_$_EKUIIsolateableSingleViewGadget", "_OBJC_CLASS_$_EKUIJunkBannerGadget",
	"_OBJC_CLASS_$_EKUIKeyViewButton", "_OBJC_CLASS_$_EKUILabeledCheckboxGadget", "_OBJC_CLASS_$_EKUILabeledGadget",
	"_OBJC_CLASS_$_EKUILabeledToggleGadget", "_OBJC_CLASS_$_EKUILabelledCalendarGadget", "_OBJC_CLASS_$_EKUILabledTextFieldGadget",
	"_OBJC_CLASS_$_EKUILocationGadget", "_OBJC_CLASS_$_EKUILocationTableCellView", "_OBJC_CLASS_$_EKUIMapContainerView", "_OBJC_CLASS_$_EKUIMapGadget",
	"_OBJC_CLASS_$_EKUIMapGadgetMapAnnotation", "_OBJC_CLASS_$_EKUIMapView", "_OBJC_CLASS_$_EKUINewTimeOptionView",
	"_OBJC_CLASS_$_EKUINewTimeOptionsGadget", "_OBJC_CLASS_$_EKUINoteGadget", "_OBJC_CLASS_$_EKUINoteURLAttachmentSummaryGadget",
	"_OBJC_CLASS_$_EKUIOptionsSummaryGadget", "_OBJC_CLASS_$_EKUIParticipantDisplayState", "_OBJC_CLASS_$_EKUIPlusButton", "_OBJC_CLASS_$_EKUIPopUpButton",
	"_OBJC_CLASS_$_EKUIPopUpButtonCell", "_OBJC_CLASS_$_EKUIPriorityGadget", "_OBJC_CLASS_$_EKUIPrivateGadget", "_OBJC_CLASS_$_EKUIPrivateToggleGadget",
	"_OBJC_CLASS_$_EKUIProposeNewTimeSummaryGadget", "_OBJC_CLASS_$_EKUIProposedTimeCompositeGadget", "_OBJC_CLASS_$_EKUIProposedTimeDateTimeGadget",
	"_OBJC_CLASS_$_EKUIProposedTimeGadget", "_OBJC_CLASS_$_EKUIProposedTimeResponseView", "_OBJC_CLASS_$_EKUIProximityCircle",
	"_OBJC_CLASS_$_EKUIPublicCalendarGadget", "_OBJC_CLASS_$_EKUIRadialMapController", "_OBJC_CLASS_$_EKUIRecurrenceSummaryGadget",
	"_OBJC_CLASS_$_EKUIReminderEndRepeatGadget", "_OBJC_CLASS_$_EKUIReminderRepeatPickerGadget", "_OBJC_CLASS_$_EKUIRepeatGadget",
	"_OBJC_CLASS_$_EKUIRepeatPickerGadget", "_OBJC_CLASS_$_EKUIResizingTextField", "_OBJC_CLASS_$_EKUIReverseCircleRenderer",
	"_OBJC_CLASS_$_EKUISendRevertGadget", "_OBJC_CLASS_$_EKUIShareeControlContainer", "_OBJC_CLASS_$_EKUIShareeTokenAttachmentCell",
	"_OBJC_CLASS_$_EKUIShareesGadget", "_OBJC_CLASS_$_EKUIShowMoreOptionView", "_OBJC_CLASS_$_EKUISingleTextFieldGadget",
	"_OBJC_CLASS_$_EKUISingleViewGadget", "_OBJC_CLASS_$_EKUIStartTimeGadget", "_OBJC_CLASS_$_EKUIStartTimeZoneGadget", "_OBJC_CLASS_$_EKUIStatusGadget",
	"_OBJC_CLASS_$_EKUISubscriptionURLGadget", "_OBJC_CLASS_$_EKUISummaryGadget", "_OBJC_CLASS_$_EKUISummaryTextButton", "_OBJC_CLASS_$_EKUITextButton",
	"_OBJC_CLASS_$_EKUITextButtonCell", "_OBJC_CLASS_$_EKUIThreeButtonGadget", "_OBJC_CLASS_$_EKUITimeZoneGadget",
	"_OBJC_CLASS_$_EKUITitleCalendarCompositeGadget", "_OBJC_CLASS_$_EKUITitleGadget", "_OBJC_CLASS_$_EKUITokenAttachmentCell",
	"_OBJC_CLASS_$_EKUITokenButton", "_OBJC_CLASS_$_EKUITokenField", "_OBJC_CLASS_$_EKUITokenFieldCell",
	"_OBJC_CLASS_$_EKUITokenFieldWithCustomFieldEditor", "_OBJC_CLASS_$_EKUITravelTimeCustomViewController", "_OBJC_CLASS_$_EKUITravelTimeGadget",
	"_OBJC_CLASS_$_EKUITravelTimeSpinnerView", "_OBJC_CLASS_$_EKUITravelTimeSummaryGadget", "_OBJC_CLASS_$_EKUIURLGadget",
	"_OBJC_CLASS_$_EKUIUnlabelledCommentGadget", "_OBJC_CLASS_$_EKUIUnsubscribeGadget", "_OBJC_CLASS_$_EKUIVibrantView",
	"_OBJC_CLASS_$_EKUIVirtualConference", "_OBJC_CLASS_$_EKUIVirtualConferenceNewPopupButtonCell", "_OBJC_CLASS_$_EKUIVirtualConferencePopupButton",
	"_OBJC_CLASS_$_EKUIVirtualConferencePopupButtonCell", "_OBJC_CLASS_$_EKUIWeatherBox", "_OBJC_CLASS_$_EKView", "_OBJC_CLASS_$_EKViewController",
	"_OBJC_CLASS_$_EKViewControllerSettings", "_OBJC_CLASS_$_EKViewScrollView", "_OBJC_CLASS_$_GroupedTableViewController", "_OBJC_CLASS_$_HourLabel",
	"_OBJC_CLASS_$_IGPopupContentView", "_OBJC_CLASS_$_IGPopupWindow", "_OBJC_CLASS_$_IGPopupWindowController", "_OBJC_CLASS_$_IIClosableDatePicker",
	"_OBJC_CLASS_$_IIDatePicker", "_OBJC_CLASS_$_IIDatePickerForPanel", "_OBJC_CLASS_$_IIDatePickerPanel", "_OBJC_CLASS_$_IIDatePickerPanelContentView",
	"_OBJC_CLASS_$_IIDatePickerWithMiniCal", "_OBJC_CLASS_$_IIInsetImageCell", "_OBJC_CLASS_$_IITimeSuggestionPanelContentView",
	"_OBJC_CLASS_$_LeadingIconAndTextView", "_OBJC_CLASS_$_MapDragHandleView", "_OBJC_CLASS_$_MapDragRadiusView", "_OBJC_CLASS_$_NSMinimumSizeButtonCell",
	"_OBJC_CLASS_$_NowLabel", "_OBJC_CLASS_$_ReminderContentView", "_OBJC_CLASS_$_ReminderStackContentView",
	"_OBJC_CLASS_$_SwappableViewControllerImplementationFactory", "_OBJC_CLASS_$_TimedContentView", "_OBJC_CLASS_$_TrailingIconsAndTextView",
	"_OBJC_IVAR_$_CalUIDayMiniMonthDayCell._date", "_OBJC_METACLASS_$_AllDayContentView", "_OBJC_METACLASS_$_CALSoundFile", "_OBJC_METACLASS_$_CALSoundFileManager",
	"_OBJC_METACLASS_$_CachedMenuElement", "_OBJC_METACLASS_$_CalMenuItem", "_OBJC_METACLASS_$_CalUIAXMiniMonthProxy",
	"_OBJC_METACLASS_$_CalUIAXScrollView", "_OBJC_METACLASS_$_CalUIAXTextField", "_OBJC_METACLASS_$_CalUIAccordionViewController",
	"_OBJC_METACLASS_$_CalUIAlarmUtilities", "_OBJC_METACLASS_$_CalUIAutoCompleteField", "_OBJC_METACLASS_$_CalUIAutoCompleteFieldController",
	"_OBJC_METACLASS_$_CalUIAutoLayout", "_OBJC_METACLASS_$_CalUIBackgroundColorView", "_OBJC_METACLASS_$_CalUIBackgroundImageView",
	"_OBJC_METACLASS_$_CalUIBackgroundSegmentView", "_OBJC_METACLASS_$_CalUIBoxOccurrenceContentView",
	"_OBJC_METACLASS_$_CalUIBoxOccurrenceTravelTimeView", "_OBJC_METACLASS_$_CalUICalendarColorSwatch",
	"_OBJC_METACLASS_$_CalUICalendarInfoViewController", "_OBJC_METACLASS_$_CalUICalendarPickerTouchBarItemController",
	"_OBJC_METACLASS_$_CalUICandidateTouchBar", "_OBJC_METACLASS_$_CalUICertificatePanelController", "_OBJC_METACLASS_$_CalUIColorPicker",
	"_OBJC_METACLASS_$_CalUIColorPickerButton", "_OBJC_METACLASS_$_CalUIControlView", "_OBJC_METACLASS_$_CalUICustomRecurrenceWindowController",
	"_OBJC_METACLASS_$_CalUIDateItemView", "_OBJC_METACLASS_$_CalUIDatePickerTouchBar", "_OBJC_METACLASS_$_CalUIDateScrubberTouchBar",
	"_OBJC_METACLASS_$_CalUIDateViewLabel", "_OBJC_METACLASS_$_CalUIDayMiniMonthDayCell", "_OBJC_METACLASS_$_CalUIDayMiniMonthView",
	"_OBJC_METACLASS_$_CalUIDayMiniMonthWeekNameCell", "_OBJC_METACLASS_$_CalUIDayViewAllDayView", "_OBJC_METACLASS_$_CalUIDayViewGadget",
	"_OBJC_METACLASS_$_CalUIDayViewGadgetController", "_OBJC_METACLASS_$_CalUIDayViewGadgetDefaultAppearance",
	"_OBJC_METACLASS_$_CalUIDayViewGadgetOccurrence", "_OBJC_METACLASS_$_CalUIDayViewTimeLineView", "_OBJC_METACLASS_$_CalUIDayViewVibrantTextField",
	"_OBJC_METACLASS_$_CalUIDelayedHoverButton", "_OBJC_METACLASS_$_CalUIDelayedHoverButtonTableCellView", "_OBJC_METACLASS_$_CalUIDividerView",
	"_OBJC_METACLASS_$_CalUIEKIdentityUtils", "_OBJC_METACLASS_$_CalUIEqualWidthsSegmentedControl", "_OBJC_METACLASS_$_CalUIEventTimeViewController",
	"_OBJC_METACLASS_$_CalUIEventViewReportJunkControl", "_OBJC_METACLASS_$_CalUIEventViewTouchBar", "_OBJC_METACLASS_$_CalUIFastStackView",
	"_OBJC_METACLASS_$_CalUIFlippedView", "_OBJC_METACLASS_$_CalUIFontSmoothedTextField", "_OBJC_METACLASS_$_CalUIGadgetViewTouchBar",
	"_OBJC_METACLASS_$_CalUIHyperlinkButton", "_OBJC_METACLASS_$_CalUIHyperlinkButtonCell", "_OBJC_METACLASS_$_CalUIHyperlinkTextView",
	"_OBJC_METACLASS_$_CalUIIntegerFormatter", "_OBJC_METACLASS_$_CalUILabel", "_OBJC_METACLASS_$_CalUILayerBackedView",
	"_OBJC_METACLASS_$_CalUIListViewAllDayEventCell", "_OBJC_METACLASS_$_CalUIListViewCell", "_OBJC_METACLASS_$_CalUIListViewCellBackground",
	"_OBJC_METACLASS_$_CalUIListViewReminderCell", "_OBJC_METACLASS_$_CalUIListViewTimedEventCell", "_OBJC_METACLASS_$_CalUILocationSearchManager",
	"_OBJC_METACLASS_$_CalUILocationSuggestionManager", "_OBJC_METACLASS_$_CalUILocationSuggestionResult", "_OBJC_METACLASS_$_CalUILogSubsystem",
	"_OBJC_METACLASS_$_CalUIMiniMonthViewFormatter", "_OBJC_METACLASS_$_CalUIOccurrenceTableCellView", "_OBJC_METACLASS_$_CalUIOccurrenceUtilities",
	"_OBJC_METACLASS_$_CalUIPasswordPanelController", "_OBJC_METACLASS_$_CalUIPopupContentView", "_OBJC_METACLASS_$_CalUIPopupWindow",
	"_OBJC_METACLASS_$_CalUIPopupWindowState", "_OBJC_METACLASS_$_CalUIResettingScrollViewController", "_OBJC_METACLASS_$_CalUIResizingTextField",
	"_OBJC_METACLASS_$_CalUIRowView", "_OBJC_METACLASS_$_CalUISuggestionsField", "_OBJC_METACLASS_$_CalUISuggestionsFieldController",
	"_OBJC_METACLASS_$_CalUISuggestionsTable", "_OBJC_METACLASS_$_CalUISuggestionsWindow", "_OBJC_METACLASS_$_CalUITextFieldCell",
	"_OBJC_METACLASS_$_CalUITextFieldEditor", "_OBJC_METACLASS_$_CalUITimeZoneCityPickerController", "_OBJC_METACLASS_$_CalUITimeZonePicker",
	"_OBJC_METACLASS_$_CalUITouchBarUtilities", "_OBJC_METACLASS_$_CalUIUtilities", "_OBJC_METACLASS_$_CalUIVibrantDividerRowView",
	"_OBJC_METACLASS_$_CalUIVibrantView", "_OBJC_METACLASS_$_CalUIViewWithCornerRadius", "_OBJC_METACLASS_$_CalUIVoiceOverFriendlyMatrix",
	"_OBJC_METACLASS_$_DottedLineView", "_OBJC_METACLASS_$_EKCalendarViewController", "_OBJC_METACLASS_$_EKEventViewController",
	"_OBJC_METACLASS_$_EKEventViewControllerDefaultImpl", "_OBJC_METACLASS_$_EKEventViewControllerSettings",
	"_OBJC_METACLASS_$_EKUIAbstractTimeZoneGadget", "_OBJC_METACLASS_$_EKUIAcceptMaybeDeclineGadget", "_OBJC_METACLASS_$_EKUIAddIgnoreGadget",
	"_OBJC_METACLASS_$_EKUIAlarmButton", "_OBJC_METACLASS_$_EKUIAlarmCompositeGadget", "_OBJC_METACLASS_$_EKUIAlarmContainerView",
	"_OBJC_METACLASS_$_EKUIAlarmGadget", "_OBJC_METACLASS_$_EKUIAlarmSummaryGadget", "_OBJC_METACLASS_$_EKUIAllDayGadget",
	"_OBJC_METACLASS_$_EKUIAllDayToggleGadget", "_OBJC_METACLASS_$_EKUIAttachmentCellView", "_OBJC_METACLASS_$_EKUIAttachmentGadget",
	"_OBJC_METACLASS_$_EKUIAttachmentLinkCellView", "_OBJC_METACLASS_$_EKUIAttachmentTableView", "_OBJC_METACLASS_$_EKUIAttachmentTokenAttachmentCell",
	"_OBJC_METACLASS_$_EKUIAttachmentTokenAttachmentLinkCell", "_OBJC_METACLASS_$_EKUIAttendeeCommentCompositeGadget",
	"_OBJC_METACLASS_$_EKUIAttendeeCommentSingleGadget", "_OBJC_METACLASS_$_EKUIAttendeeFreeBusyInfo", "_OBJC_METACLASS_$_EKUIAttendeeTokenAttachmentCell",
	"_OBJC_METACLASS_$_EKUIAttendeesControlContainer", "_OBJC_METACLASS_$_EKUIAttendeesGadget", "_OBJC_METACLASS_$_EKUIAutocompleteView",
	"_OBJC_METACLASS_$_EKUIAvailabilityGadget", "_OBJC_METACLASS_$_EKUIButton", "_OBJC_METACLASS_$_EKUICalendarGadget",
	"_OBJC_METACLASS_$_EKUICalendarPopUpButton", "_OBJC_METACLASS_$_EKUICalendarPopUpButtonCell", "_OBJC_METACLASS_$_EKUICallButton",
	"_OBJC_METACLASS_$_EKUIClickThoughTextField", "_OBJC_METACLASS_$_EKUIClickThroughImage", "_OBJC_METACLASS_$_EKUIColorBarGadgetContainer",
	"_OBJC_METACLASS_$_EKUICommentGadget", "_OBJC_METACLASS_$_EKUICompositeGadget", "_OBJC_METACLASS_$_EKUICompositeView",
	"_OBJC_METACLASS_$_EKUIConferenceNoteGadget", "_OBJC_METACLASS_$_EKUIConferenceToken", "_OBJC_METACLASS_$_EKUIConferenceURLGadget",
	"_OBJC_METACLASS_$_EKUIContactAllAttendeesGadget", "_OBJC_METACLASS_$_EKUICountField", "_OBJC_METACLASS_$_EKUICustomAlarmView",
	"_OBJC_METACLASS_$_EKUICustomAlarmViewController", "_OBJC_METACLASS_$_EKUICustomRepeatDescriptionField",
	"_OBJC_METACLASS_$_EKUICustomRepeatDescriptionGadget", "_OBJC_METACLASS_$_EKUIDateTimeGadget", "_OBJC_METACLASS_$_EKUIDateTimeGadgetContainer",
	"_OBJC_METACLASS_$_EKUIDateTimeSummaryGadget", "_OBJC_METACLASS_$_EKUIDoneButtonGadget", "_OBJC_METACLASS_$_EKUIDueGadget",
	"_OBJC_METACLASS_$_EKUIEditingField", "_OBJC_METACLASS_$_EKUIEndRepeatGadget", "_OBJC_METACLASS_$_EKUIEndTimeGadget",
	"_OBJC_METACLASS_$_EKUIEndTimeZoneGadget", "_OBJC_METACLASS_$_EKUIErrorButton", "_OBJC_METACLASS_$_EKUIFamilySummaryGadget",
	"_OBJC_METACLASS_$_EKUIFileItem", "_OBJC_METACLASS_$_EKUIFlexibleItemView", "_OBJC_METACLASS_$_EKUIFlexibleLayoutItem", "_OBJC_METACLASS_$_EKUIGadget",
	"_OBJC_METACLASS_$_EKUIGadgetContainer", "_OBJC_METACLASS_$_EKUIGadgetContainerAnimation", "_OBJC_METACLASS_$_EKUIGadgetContainerAnimator",
	"_OBJC_METACLASS_$_EKUIGadgetContainerView", "_OBJC_METACLASS_$_EKUIGadgetIconView", "_OBJC_METACLASS_$_EKUIGadgetScrollView",
	"_OBJC_METACLASS_$_EKUIGadgetView", "_OBJC_METACLASS_$_EKUIImportedEventNoticeGadget", "_OBJC_METACLASS_$_EKUIIsolateableSingleViewGadget",
	"_OBJC_METACLASS_$_EKUIJunkBannerGadget", "_OBJC_METACLASS_$_EKUIKeyViewButton", "_OBJC_METACLASS_$_EKUILabeledCheckboxGadget",
	"_OBJC_METACLASS_$_EKUILabeledGadget", "_OBJC_METACLASS_$_EKUILabeledToggleGadget", "_OBJC_METACLASS_$_EKUILabelledCalendarGadget",
	"_OBJC_METACLASS_$_EKUILabledTextFieldGadget", "_OBJC_METACLASS_$_EKUILocationGadget", "_OBJC_METACLASS_$_EKUILocationTableCellView",
	"_OBJC_METACLASS_$_EKUIMapContainerView", "_OBJC_METACLASS_$_EKUIMapGadget", "_OBJC_METACLASS_$_EKUIMapGadgetMapAnnotation",
	"_OBJC_METACLASS_$_EKUIMapView", "_OBJC_METACLASS_$_EKUINewTimeOptionView", "_OBJC_METACLASS_$_EKUINewTimeOptionsGadget",
	"_OBJC_METACLASS_$_EKUINoteGadget", "_OBJC_METACLASS_$_EKUINoteURLAttachmentSummaryGadget", "_OBJC_METACLASS_$_EKUIOptionsSummaryGadget",
	"_OBJC_METACLASS_$_EKUIParticipantDisplayState", "_OBJC_METACLASS_$_EKUIPlusButton", "_OBJC_METACLASS_$_EKUIPopUpButton",
	"_OBJC_METACLASS_$_EKUIPopUpButtonCell", "_OBJC_METACLASS_$_EKUIPriorityGadget", "_OBJC_METACLASS_$_EKUIPrivateGadget",
	"_OBJC_METACLASS_$_EKUIPrivateToggleGadget", "_OBJC_METACLASS_$_EKUIProposeNewTimeSummaryGadget", "_OBJC_METACLASS_$_EKUIProposedTimeCompositeGadget",
	"_OBJC_METACLASS_$_EKUIProposedTimeDateTimeGadget", "_OBJC_METACLASS_$_EKUIProposedTimeGadget", "_OBJC_METACLASS_$_EKUIProposedTimeResponseView",
	"_OBJC_METACLASS_$_EKUIProximityCircle", "_OBJC_METACLASS_$_EKUIPublicCalendarGadget", "_OBJC_METACLASS_$_EKUIRadialMapController",
	"_OBJC_METACLASS_$_EKUIRecurrenceSummaryGadget", "_OBJC_METACLASS_$_EKUIReminderEndRepeatGadget", "_OBJC_METACLASS_$_EKUIReminderRepeatPickerGadget",
	"_OBJC_METACLASS_$_EKUIRepeatGadget", "_OBJC_METACLASS_$_EKUIRepeatPickerGadget", "_OBJC_METACLASS_$_EKUIResizingTextField",
	"_OBJC_METACLASS_$_EKUIReverseCircleRenderer", "_OBJC_METACLASS_$_EKUISendRevertGadget", "_OBJC_METACLASS_$_EKUIShareeControlContainer",
	"_OBJC_METACLASS_$_EKUIShareeTokenAttachmentCell", "_OBJC_METACLASS_$_EKUIShareesGadget", "_OBJC_METACLASS_$_EKUIShowMoreOptionView",
	"_OBJC_METACLASS_$_EKUISingleTextFieldGadget", "_OBJC_METACLASS_$_EKUISingleViewGadget", "_OBJC_METACLASS_$_EKUIStartTimeGadget",
	"_OBJC_METACLASS_$_EKUIStartTimeZoneGadget", "_OBJC_METACLASS_$_EKUIStatusGadget", "_OBJC_METACLASS_$_EKUISubscriptionURLGadget",
	"_OBJC_METACLASS_$_EKUISummaryGadget", "_OBJC_METACLASS_$_EKUISummaryTextButton", "_OBJC_METACLASS_$_EKUITextButton",
	"_OBJC_METACLASS_$_EKUITextButtonCell", "_OBJC_METACLASS_$_EKUIThreeButtonGadget", "_OBJC_METACLASS_$_EKUITimeZoneGadget",
	"_OBJC_METACLASS_$_EKUITitleCalendarCompositeGadget", "_OBJC_METACLASS_$_EKUITitleGadget", "_OBJC_METACLASS_$_EKUITokenAttachmentCell",
	"_OBJC_METACLASS_$_EKUITokenButton", "_OBJC_METACLASS_$_EKUITokenField", "_OBJC_METACLASS_$_EKUITokenFieldCell",
	"_OBJC_METACLASS_$_EKUITokenFieldWithCustomFieldEditor", "_OBJC_METACLASS_$_EKUITravelTimeCustomViewController",
	"_OBJC_METACLASS_$_EKUITravelTimeGadget", "_OBJC_METACLASS_$_EKUITravelTimeSpinnerView", "_OBJC_METACLASS_$_EKUITravelTimeSummaryGadget",
	"_OBJC_METACLASS_$_EKUIURLGadget", "_OBJC_METACLASS_$_EKUIUnlabelledCommentGadget", "_OBJC_METACLASS_$_EKUIUnsubscribeGadget",
	"_OBJC_METACLASS_$_EKUIVibrantView", "_OBJC_METACLASS_$_EKUIVirtualConference", "_OBJC_METACLASS_$_EKUIVirtualConferenceNewPopupButtonCell",
	"_OBJC_METACLASS_$_EKUIVirtualConferencePopupButton", "_OBJC_METACLASS_$_EKUIVirtualConferencePopupButtonCell", "_OBJC_METACLASS_$_EKUIWeatherBox",
	"_OBJC_METACLASS_$_EKView", "_OBJC_METACLASS_$_EKViewController", "_OBJC_METACLASS_$_EKViewControllerSettings", "_OBJC_METACLASS_$_EKViewScrollView",
	"_OBJC_METACLASS_$_GroupedTableViewController", "_OBJC_METACLASS_$_HourLabel", "_OBJC_METACLASS_$_IGPopupContentView",
	"_OBJC_METACLASS_$_IGPopupWindow", "_OBJC_METACLASS_$_IGPopupWindowController", "_OBJC_METACLASS_$_IIClosableDatePicker",
	"_OBJC_METACLASS_$_IIDatePicker", "_OBJC_METACLASS_$_IIDatePickerForPanel", "_OBJC_METACLASS_$_IIDatePickerPanel",
	"_OBJC_METACLASS_$_IIDatePickerPanelContentView", "_OBJC_METACLASS_$_IIDatePickerWithMiniCal", "_OBJC_METACLASS_$_IIInsetImageCell",
	"_OBJC_METACLASS_$_IITimeSuggestionPanelContentView", "_OBJC_METACLASS_$_LeadingIconAndTextView", "_OBJC_METACLASS_$_MapDragHandleView",
	"_OBJC_METACLASS_$_MapDragRadiusView", "_OBJC_METACLASS_$_NSMinimumSizeButtonCell", "_OBJC_METACLASS_$_NowLabel",
	"_OBJC_METACLASS_$_ReminderContentView", "_OBJC_METACLASS_$_ReminderStackContentView",
	"_OBJC_METACLASS_$_SwappableViewControllerImplementationFactory", "_OBJC_METACLASS_$_TimedContentView", "_OBJC_METACLASS_$_TrailingIconsAndTextView",
	"_PADDING_BOTTOM", "_PADDING_LEFT", "_PADDING_RIGHT", "_PADDING_TOP", "_RecurrenceOrdinalDayPickerValueStrings", "_RecurrenceOrdinalValueStrings",
	"_SCROLLVIEW_INSET_BOTTOM", "_SCROLLVIEW_INSET_HORIZONTAL", "_SCROLLVIEW_INSET_TOP", "_SCROLLVIEW_SPACING", "_SELECTION_DIAMETER",
	"_SELECTION_SPACING", "_UTCMenuItemTag", "__sharedCustomRecurrenceWindowController", "__sharedInstance", "_aifCALSoundFileExtension",
	"_aiffCALSoundFileExtension", "_dayStrings", "_defaultAllowsMultipleMonthlyDayButtonsValue", "_defaultAllowsMultipleYearlyMonthButtonsValue",
	"_defaultAllowsYearlyIntervalChange", "_defaultFrequencyValue", "_defaultIntervalValue", "_defaultMonthlyOrdinalDayValue",
	"_defaultMonthlyOrdinalPickerValue", "_defaultMonthlyRuleType", "_defaultWeekDayEnabledState", "_defaultYearlyByDaySwitch",
	"_defaultYearlyOrdinalDayValue", "_defaultYearlyOrdinalPickerValue", "_directoryPathForCALSoundType", "_frequencyStrings", "_monthlyRuleTypeStrings",
	"_numberOfVisibleCandidates", "_searchingContacts", "_searchingCurrentLocation", "_searchingMK", "_searchingMeCard", "_searchingRecents",
	"_searchingVirtualConference", "_touchBarButtonGroupSpacingSmall", "_touchBarButtonHeight", "_touchBarButtonWidthEscape", "_touchBarButtonWidthLarge",
	"_touchBarButtonWidthMedium", "_touchBarButtonWidthSmall", "_touchBarIdentifierCandidate", "_touchBarIdentifierCustomAlert",
	"_touchBarIdentifierDatePicker", "_touchBarIdentifierDatePickerAccessoryAllDay", "_touchBarIdentifierDatePickerAccessoryDateScrubber",
	"_touchBarIdentifierDateScrubber", "_touchBarIdentifierDateScrubberTodayButton", "_touchBarIdentifierDoneButton",
	"_touchBarIdentifierEventViewCalendarPicker", "_touchBarIdentifierEventViewCalendarPickerPopover", "_touchBarIdentifierEventViewEscButton",
	"_touchBarIdentifierEventViewEscSecondaryButton", "_touchBarIdentifierEventViewInspectorFields",
	"_touchBarIdentifierEventViewInspectorInviteesPopover", "_touchBarIdentifierEventViewInspectorLocationPopover",
	"_touchBarIdentifierEventViewInspectorTimePopover", "_touchBarIdentifierEventViewInspectorToggle", "_touchBarIdentifierEventViewInvitation",
	"_touchBarIdentifierEventViewInvitationDelete", "_touchBarIdentifierEventViewInvitationReportJunk", "_touchBarIdentifierEventViewInvitationResponse",
	"_touchBarIdentifierPopoverCloseButton", "_touchBarIdentifierReminderDatePicker", "_touchBarIdentifierReminderDatePickerDayScrubber",
	"_touchBarIdentifierReminderDatePickerTimeWheel", "_touchBarIdentifierReminderShareExtension", "_touchBarIdentifierReminderViewAddButton",
	"_touchBarIdentifierReminderViewCompleteToggle", "_touchBarIdentifierReminderViewInspectorFields",
	"_touchBarIdentifierReminderViewInspectorLocationPopover", "_touchBarIdentifierReminderViewInspectorTimePopover",
	"_touchBarIdentifierReminderViewInspectorToggle", "_touchBarIdentifierRemoveButton", "_touchBarStackViewSpacingQuickType",
	"_touchBarStackViewSpacingSmall", "_touchBarStackViewWidthIcon", "_touchBarStackViewWidthQuickType", "_touchBarStackViewWidthStandard",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CALGroupPboardType", "CALGroupPboardType"}, {"CALLocationPboardType", "CALLocationPboardType"}, {"CALResourcePboardType", "CALResourcePboardType"},
	{"CalAccountsNS_CertificatePanel", "com.apple.calendar.accounts.certificate.panel"},
	{"CalLaunchSuggestedEventURLString", "calshow://launchSuggestedEvent"}, {"CalLinkColorAttributeName", "CalLinkColorName"},
	{"CalUILocationErrorDomain", "CalUILocationErrorDomain"}, {"CalUIRecentlyUsedTimeZonesKey", "RecentlyUsedTimeZones"},
	{"EKUIAttendeePasteboardType", "EKUIAttendeePasteboardType"}, {"EKUIGadgetContainerBetweenSpacing", "betweenSpacing"},
	{"EKUIGadgetContainerBetweenSpacingExpanded", "betweenSpacingExpanded"}, {"EKUIGadgetContainerBottomSpacing", "bottomSpacing"},
	{"EKUIGadgetContainerBottomSpacingExpanded", "bottomSpacingExpanded"}, {"EKUIGadgetContainerBottomSpacingLast", "bottomSpacingLast"},
	{"EKUIGadgetContainerConditionKey", "condition"}, {"EKUIGadgetContainerSpacingKey", "spacing"}, {"EKUIGadgetContainerTopSpacing", "topSpacing"},
	{"EKUIGadgetContainerTopSpacingExpanded", "topSpacingExpanded"}, {"RecurrenceOrdinalDayPickerValueStrings", ""},
	{"RecurrenceOrdinalValueStrings", "1st"}, {"aifCALSoundFileExtension", "aif"}, {"aiffCALSoundFileExtension", "aiff"}, {"dayStrings", ""},
	{"frequencyStrings", "Every day"}, {"monthlyRuleTypeStrings", "On fixed dates"}, {"searchingContacts", "Contacts"},
	{"searchingCurrentLocation", "CurrentLocation"}, {"searchingMK", "MapKit"}, {"searchingMeCard", "MeCard"}, {"searchingRecents", "Recents"},
	{"searchingVirtualConference", "VirtualConference"}, {"touchBarIdentifierCandidate", "com.apple.calendar.candidate"},
	{"touchBarIdentifierCustomAlert", "com.apple.calendar.customAlert"}, {"touchBarIdentifierDatePicker", "com.apple.calendar.datePicker"},
	{"touchBarIdentifierDatePickerAccessoryAllDay", "com.apple.calendar.datePicker.accessory.allDay"},
	{"touchBarIdentifierDatePickerAccessoryDateScrubber", "com.apple.calendar.datePicker.accessory.dateScrubber"},
	{"touchBarIdentifierDateScrubber", "com.apple.calendar.dateScrubber"},
	{"touchBarIdentifierDateScrubberTodayButton", "com.apple.calendar.dateScrubber.todayButton"},
	{"touchBarIdentifierDoneButton", "com.apple.calendar.doneButton"},
	{"touchBarIdentifierEventViewCalendarPicker", "com.apple.calendar.eventView.calendarPicker"},
	{"touchBarIdentifierEventViewCalendarPickerPopover", "com.apple.calendar.eventView.calendarPickerPopover"},
	{"touchBarIdentifierEventViewEscButton", "com.apple.calendar.eventView.escButton"},
	{"touchBarIdentifierEventViewEscSecondaryButton", "com.apple.calendar.eventView.escSecondaryButton"},
	{"touchBarIdentifierEventViewInspectorFields", "com.apple.calendar.eventView.inspectorFields"},
	{"touchBarIdentifierEventViewInspectorInviteesPopover", "com.apple.calendar.eventView.inspectorInviteesPopover"},
	{"touchBarIdentifierEventViewInspectorLocationPopover", "com.apple.calendar.eventView.inspectorLocationPopover"},
	{"touchBarIdentifierEventViewInspectorTimePopover", "com.apple.calendar.eventView.inspectorTimePopover"},
	{"touchBarIdentifierEventViewInspectorToggle", "com.apple.calendar.eventView.inspectorToggle"},
	{"touchBarIdentifierEventViewInvitation", "com.apple.calendar.eventView.invitation"},
	{"touchBarIdentifierEventViewInvitationDelete", "com.apple.calendar.eventView.invitationDelete"},
	{"touchBarIdentifierEventViewInvitationReportJunk", "com.apple.calendar.eventView.invitationReportJunk"},
	{"touchBarIdentifierEventViewInvitationResponse", "com.apple.calendar.eventView.invitationResponse"},
	{"touchBarIdentifierPopoverCloseButton", "com.apple.calendar.popoverCloseButton"},
	{"touchBarIdentifierReminderDatePicker", "com.apple.calendar.reminderDatePicker"},
	{"touchBarIdentifierReminderDatePickerDayScrubber", "com.apple.calendar.reminderDatePicker.dayScrubber"},
	{"touchBarIdentifierReminderDatePickerTimeWheel", "com.apple.calendar.reminderDatePicker.timeWheel"},
	{"touchBarIdentifierReminderShareExtension", "com.apple.reminders.reminderShareExtension"},
	{"touchBarIdentifierReminderViewAddButton", "com.apple.reminders.reminderView.addButton"},
	{"touchBarIdentifierReminderViewCompleteToggle", "com.apple.reminders.reminderView.completeToggle"},
	{"touchBarIdentifierReminderViewInspectorFields", "com.apple.reminders.reminderView.inspectorFields"},
	{"touchBarIdentifierReminderViewInspectorLocationPopover", "com.apple.reminders.reminderView.inspectorLocationPopover"},
	{"touchBarIdentifierReminderViewInspectorTimePopover", "com.apple.reminders.reminderView.inspectorTimePopover"},
	{"touchBarIdentifierReminderViewInspectorToggle", "com.apple.reminders.reminderView.inspectorToggle"},
	{"touchBarIdentifierRemoveButton", "com.apple.calendar.removeButton"},
};

static const char *const kFunctions[] = {
	"CALPixelAlignedPoint", "CALPixelAlignedRect", "CALPixelAlignedSize", "CalOffsetToCenterNumberWithFont", "CalRoundToScreenScale",
	"CalTextDirectionIsLeftToRight", "CalendarUIBundle", "directoryPathForCALSoundType",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 269,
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
				else if (strstr(nm, "/MapKit.framework/") && ends_with(nm, "/MapKit")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
		if (strstr(nm, "_OBJC_IVAR_") && strcmp(nm, "_OBJC_IVAR_$_CalUIDayMiniMonthDayCell._date") != 0) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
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
	{"AllDayContentView", "NSView"},
	{"CalMenuItem", "NSMenuItem"},
	{"CalUIAXMiniMonthProxy", "NSAccessibilityElement"},
	{"CalUIAXScrollView", "NSScrollView"},
	{"CalUIAXTextField", "NSTextField"},
	{"CalUIAccordionViewController", "NSViewController"},
	{"CalUIAutoCompleteField", "CalUISuggestionsField"},
	{"CalUIAutoCompleteFieldController", "CalUISuggestionsFieldController"},
	{"CalUIBackgroundColorView", "NSView"},
	{"CalUIBackgroundImageView", "NSView"},
	{"CalUIBackgroundSegmentView", "CalUIFastStackView"},
	{"CalUIBoxOccurrenceContentView", "CalUILayerBackedView"},
	{"CalUIBoxOccurrenceTravelTimeView", "CalUILayerBackedView"},
	{"CalUICalendarInfoViewController", "NSViewController"},
	{"CalUIColorPicker", "NSView"},
	{"CalUIColorPickerButton", "NSButton"},
	{"CalUIControlView", "NSView"},
	{"CalUICustomRecurrenceWindowController", "NSWindowController"},
	{"CalUIDateItemView", "NSScrubberItemView"},
	{"CalUIDateViewLabel", "NSTextField"},
	{"CalUIDayMiniMonthDayCell", "NSTextFieldCell"},
	{"CalUIDayMiniMonthView", "NSView"},
	{"CalUIDayMiniMonthWeekNameCell", "NSTextFieldCell"},
	{"CalUIDayViewAllDayView", "CalUILayerBackedView"},
	{"CalUIDayViewGadget", "NSView"},
	{"CalUIDayViewGadgetController", "NSViewController"},
	{"CalUIDayViewGadgetOccurrence", "CalUIBoxOccurrenceContentView"},
	{"CalUIDayViewTimeLineView", "CalUILayerBackedView"},
	{"CalUIDayViewVibrantTextField", "NSTextField"},
	{"CalUIDelayedHoverButton", "NSButton"},
	{"CalUIDelayedHoverButtonTableCellView", "NSTableCellView"},
	{"CalUIDividerView", "NSView"},
	{"CalUIEqualWidthsSegmentedControl", "NSSegmentedControl"},
	{"CalUIEventTimeViewController", "NSViewController"},
	{"CalUIEventViewReportJunkControl", "NSView"},
	{"CalUIFastStackView", "NSView"},
	{"CalUIFlippedView", "NSView"},
	{"CalUIFontSmoothedTextField", "CalUIAXTextField"},
	{"CalUIHyperlinkButton", "NSButton"},
	{"CalUIHyperlinkButtonCell", "NSButtonCell"},
	{"CalUIHyperlinkTextView", "NSTextView"},
	{"CalUIIntegerFormatter", "NSNumberFormatter"},
	{"CalUILabel", "NSTextField"},
	{"CalUILayerBackedView", "NSView"},
	{"CalUIListViewAllDayEventCell", "CalUIListViewCell"},
	{"CalUIListViewCell", "NSView"},
	{"CalUIListViewCellBackground", "CalUILayerBackedView"},
	{"CalUIListViewReminderCell", "CalUIListViewCell"},
	{"CalUIListViewTimedEventCell", "CalUIListViewCell"},
	{"CalUIOccurrenceTableCellView", "NSTableCellView"},
	{"CalUIPopupContentView", "NSView"},
	{"CalUIPopupWindow", "NSWindow"},
	{"CalUIResettingScrollViewController", "NSViewController"},
	{"CalUIResizingTextField", "NSTextField"},
	{"CalUIRowView", "NSView"},
	{"CalUISuggestionsField", "CalUIResizingTextField"},
	{"CalUISuggestionsTable", "NSTableView"},
	{"CalUISuggestionsWindow", "NSWindow"},
	{"CalUITextFieldCell", "NSTextFieldCell"},
	{"CalUITextFieldEditor", "NSTextView"},
	{"CalUITimeZonePicker", "EKUIPopUpButton"},
	{"CalUIVibrantDividerRowView", "NSTableRowView"},
	{"CalUIVibrantView", "NSView"},
	{"CalUIViewWithCornerRadius", "CalUILayerBackedView"},
	{"CalUIVoiceOverFriendlyMatrix", "NSMatrix"},
	{"DottedLineView", "NSView"},
	{"EKCalendarViewController", "EKViewController"},
	{"EKEventViewController", "NSViewController"},
	{"EKEventViewControllerDefaultImpl", "EKViewController"},
	{"EKEventViewControllerSettings", "EKViewControllerSettings"},
	{"EKUIAbstractTimeZoneGadget", "EKUILabeledGadget"},
	{"EKUIAcceptMaybeDeclineGadget", "EKUIThreeButtonGadget"},
	{"EKUIAddIgnoreGadget", "EKUIThreeButtonGadget"},
	{"EKUIAlarmButton", "NSButton"},
	{"EKUIAlarmCompositeGadget", "EKUICompositeGadget"},
	{"EKUIAlarmContainerView", "NSView"},
	{"EKUIAlarmGadget", "EKUILabeledGadget"},
	{"EKUIAlarmSummaryGadget", "EKUISummaryGadget"},
	{"EKUIAllDayGadget", "EKUILabeledCheckboxGadget"},
	{"EKUIAllDayToggleGadget", "EKUILabeledToggleGadget"},
	{"EKUIAttachmentCellView", "NSTableCellView"},
	{"EKUIAttachmentGadget", "EKUIIsolateableSingleViewGadget"},
	{"EKUIAttachmentLinkCellView", "NSTableCellView"},
	{"EKUIAttachmentTableView", "NSTableView"},
	{"EKUIAttachmentTokenAttachmentCell", "EKUITokenAttachmentCell"},
	{"EKUIAttachmentTokenAttachmentLinkCell", "EKUITokenAttachmentCell"},
	{"EKUIAttendeeCommentCompositeGadget", "EKUICompositeGadget"},
	{"EKUIAttendeeCommentSingleGadget", "EKUISingleViewGadget"},
	{"EKUIAttendeeTokenAttachmentCell", "EKUITokenAttachmentCell"},
	{"EKUIAttendeesControlContainer", "NSView"},
	{"EKUIAttendeesGadget", "EKUISingleViewGadget"},
	{"EKUIAutocompleteView", "NSTableCellView"},
	{"EKUIAvailabilityGadget", "EKUILabeledGadget"},
	{"EKUIButton", "NSButton"},
	{"EKUICalendarGadget", "EKUISingleViewGadget"},
	{"EKUICalendarPopUpButton", "NSPopUpButton"},
	{"EKUICalendarPopUpButtonCell", "EKUIPopUpButtonCell"},
	{"EKUICallButton", "NSButton"},
	{"EKUIClickThoughTextField", "NSTextField"},
	{"EKUIClickThroughImage", "NSImageView"},
	{"EKUIColorBarGadgetContainer", "EKUIGadgetContainer"},
	{"EKUICommentGadget", "EKUILabledTextFieldGadget"},
	{"EKUICompositeGadget", "EKUIGadget"},
	{"EKUICompositeView", "EKUIGadgetView"},
	{"EKUIConferenceNoteGadget", "EKUINoteGadget"},
	{"EKUIConferenceToken", "EKUITokenButton"},
	{"EKUIConferenceURLGadget", "EKUISingleViewGadget"},
	{"EKUIContactAllAttendeesGadget", "EKUISingleViewGadget"},
	{"EKUICountField", "NSTextField"},
	{"EKUICustomAlarmView", "NSView"},
	{"EKUICustomAlarmViewController", "NSViewController"},
	{"EKUICustomRepeatDescriptionField", "EKUIResizingTextField"},
	{"EKUICustomRepeatDescriptionGadget", "EKUIRepeatGadget"},
	{"EKUIDateTimeGadget", "EKUILabeledGadget"},
	{"EKUIDateTimeGadgetContainer", "EKUIGadgetContainer"},
	{"EKUIDateTimeSummaryGadget", "EKUISingleViewGadget"},
	{"EKUIDoneButtonGadget", "EKUIThreeButtonGadget"},
	{"EKUIDueGadget", "EKUIDateTimeGadget"},
	{"EKUIEditingField", "CalUIAutoCompleteField"},
	{"EKUIEndRepeatGadget", "EKUIDateTimeGadget"},
	{"EKUIEndTimeGadget", "EKUIDateTimeGadget"},
	{"EKUIEndTimeZoneGadget", "EKUIAbstractTimeZoneGadget"},
	{"EKUIErrorButton", "NSButton"},
	{"EKUIFamilySummaryGadget", "EKUISummaryGadget"},
	{"EKUIFlexibleItemView", "NSView"},
	{"EKUIFlexibleLayoutItem", "EKUIGadget"},
	{"EKUIGadgetContainerView", "NSView"},
	{"EKUIGadgetIconView", "EKUIGadgetView"},
	{"EKUIGadgetScrollView", "NSScrollView"},
	{"EKUIGadgetView", "NSView"},
	{"EKUIImportedEventNoticeGadget", "EKUISingleTextFieldGadget"},
	{"EKUIIsolateableSingleViewGadget", "EKUISingleViewGadget"},
	{"EKUIJunkBannerGadget", "EKUISingleViewGadget"},
	{"EKUIKeyViewButton", "NSButton"},
	{"EKUILabeledCheckboxGadget", "EKUILabeledGadget"},
	{"EKUILabeledGadget", "EKUIGadget"},
	{"EKUILabeledToggleGadget", "EKUILabeledGadget"},
	{"EKUILabelledCalendarGadget", "EKUILabeledGadget"},
	{"EKUILabledTextFieldGadget", "EKUILabeledGadget"},
	{"EKUILocationGadget", "EKUISingleViewGadget"},
	{"EKUILocationTableCellView", "NSTableCellView"},
	{"EKUIMapContainerView", "NSView"},
	{"EKUIMapGadget", "EKUISingleViewGadget"},
	{"EKUIMapView", "MKMapView"},
	{"EKUINewTimeOptionView", "CalUIControlView"},
	{"EKUINewTimeOptionsGadget", "EKUISingleViewGadget"},
	{"EKUINoteGadget", "EKUISingleTextFieldGadget"},
	{"EKUINoteURLAttachmentSummaryGadget", "EKUISummaryGadget"},
	{"EKUIOptionsSummaryGadget", "EKUISummaryGadget"},
	{"EKUIPlusButton", "NSButton"},
	{"EKUIPopUpButton", "NSPopUpButton"},
	{"EKUIPopUpButtonCell", "NSPopUpButtonCell"},
	{"EKUIPriorityGadget", "EKUILabeledGadget"},
	{"EKUIPrivateGadget", "EKUILabeledCheckboxGadget"},
	{"EKUIPrivateToggleGadget", "EKUILabeledToggleGadget"},
	{"EKUIProposeNewTimeSummaryGadget", "EKUISummaryGadget"},
	{"EKUIProposedTimeCompositeGadget", "EKUICompositeGadget"},
	{"EKUIProposedTimeDateTimeGadget", "EKUIDateTimeGadget"},
	{"EKUIProposedTimeGadget", "EKUISingleViewGadget"},
	{"EKUIProposedTimeResponseView", "NSView"},
	{"EKUIProximityCircle", "MKCircle"},
	{"EKUIPublicCalendarGadget", "EKUISingleViewGadget"},
	{"EKUIRadialMapController", "NSViewController"},
	{"EKUIRecurrenceSummaryGadget", "EKUISingleViewGadget"},
	{"EKUIReminderEndRepeatGadget", "EKUIEndRepeatGadget"},
	{"EKUIReminderRepeatPickerGadget", "EKUIRepeatPickerGadget"},
	{"EKUIRepeatGadget", "EKUILabeledGadget"},
	{"EKUIRepeatPickerGadget", "EKUIRepeatGadget"},
	{"EKUIResizingTextField", "CalUIResizingTextField"},
	{"EKUIReverseCircleRenderer", "MKCircleRenderer"},
	{"EKUISendRevertGadget", "EKUIThreeButtonGadget"},
	{"EKUIShareeControlContainer", "NSView"},
	{"EKUIShareeTokenAttachmentCell", "EKUITokenAttachmentCell"},
	{"EKUIShareesGadget", "EKUISingleViewGadget"},
	{"EKUIShowMoreOptionView", "CalUIControlView"},
	{"EKUISingleTextFieldGadget", "EKUIIsolateableSingleViewGadget"},
	{"EKUISingleViewGadget", "EKUIGadget"},
	{"EKUIStartTimeGadget", "EKUIDateTimeGadget"},
	{"EKUIStartTimeZoneGadget", "EKUIAbstractTimeZoneGadget"},
	{"EKUIStatusGadget", "EKUILabeledGadget"},
	{"EKUISubscriptionURLGadget", "EKUISingleViewGadget"},
	{"EKUISummaryGadget", "EKUISingleTextFieldGadget"},
	{"EKUISummaryTextButton", "EKUIResizingTextField"},
	{"EKUITextButton", "NSButton"},
	{"EKUITextButtonCell", "NSButtonCell"},
	{"EKUIThreeButtonGadget", "EKUISingleViewGadget"},
	{"EKUITimeZoneGadget", "EKUIAbstractTimeZoneGadget"},
	{"EKUITitleCalendarCompositeGadget", "EKUICompositeGadget"},
	{"EKUITitleGadget", "EKUISingleViewGadget"},
	{"EKUITokenAttachmentCell", "NSTokenAttachmentCell"},
	{"EKUITokenButton", "NSView"},
	{"EKUITokenField", "NSTokenField"},
	{"EKUITokenFieldCell", "NSTokenFieldCell"},
	{"EKUITokenFieldWithCustomFieldEditor", "EKUITokenField"},
	{"EKUITravelTimeCustomViewController", "NSViewController"},
	{"EKUITravelTimeGadget", "EKUILabeledGadget"},
	{"EKUITravelTimeSpinnerView", "NSView"},
	{"EKUITravelTimeSummaryGadget", "EKUISummaryGadget"},
	{"EKUIURLGadget", "EKUISingleTextFieldGadget"},
	{"EKUIUnlabelledCommentGadget", "EKUISingleTextFieldGadget"},
	{"EKUIUnsubscribeGadget", "EKUIThreeButtonGadget"},
	{"EKUIVibrantView", "NSView"},
	{"EKUIVirtualConferenceNewPopupButtonCell", "EKUIPopUpButtonCell"},
	{"EKUIVirtualConferencePopupButton", "EKUIPopUpButton"},
	{"EKUIVirtualConferencePopupButtonCell", "EKUIPopUpButtonCell"},
	{"EKUIWeatherBox", "NSView"},
	{"EKView", "NSView"},
	{"EKViewController", "NSViewController"},
	{"EKViewScrollView", "NSScrollView"},
	{"HourLabel", "NSTextField"},
	{"IGPopupContentView", "NSView"},
	{"IGPopupWindow", "NSWindow"},
	{"IGPopupWindowController", "NSWindowController"},
	{"IIClosableDatePicker", "NSDatePicker"},
	{"IIDatePicker", "NSDatePicker"},
	{"IIDatePickerForPanel", "IIDatePicker"},
	{"IIDatePickerPanel", "NSPanel"},
	{"IIDatePickerPanelContentView", "NSView"},
	{"IIDatePickerWithMiniCal", "NSView"},
	{"IIInsetImageCell", "NSImageCell"},
	{"IITimeSuggestionPanelContentView", "NSView"},
	{"LeadingIconAndTextView", "NSView"},
	{"MapDragHandleView", "NSView"},
	{"MapDragRadiusView", "NSView"},
	{"NSMinimumSizeButtonCell", "NSButtonCell"},
	{"NowLabel", "NSTextField"},
	{"ReminderContentView", "NSView"},
	{"ReminderStackContentView", "NSView"},
	{"TimedContentView", "CalUILayerBackedView"},
	{"TrailingIconsAndTextView", "NSView"},
};

static int check_string_arrays(void)
{
	int f = 0;
	NSArray *RecurrenceOrdinalDayPickerValueStringsWant = @[@"", @"Sunday", @"Monday", @"Tuesday", @"Wednesday", @"Thursday", @"Friday", @"Saturday", @"Any day", @"Working day", @"Saturday or Sunday"];
	if (![[NSArray arrayWithObjects:RecurrenceOrdinalDayPickerValueStrings count:sizeof(RecurrenceOrdinalDayPickerValueStrings) / sizeof(RecurrenceOrdinalDayPickerValueStrings[0])] isEqual:RecurrenceOrdinalDayPickerValueStringsWant]) { fprintf(stderr, "FAIL RecurrenceOrdinalDayPickerValueStrings\n"); ++f; }
	NSArray *RecurrenceOrdinalValueStringsWant = @[@"1st", @"2nd", @"3rd", @"4th", @"5th", @"One before the last", @"The last one"];
	if (![[NSArray arrayWithObjects:RecurrenceOrdinalValueStrings count:sizeof(RecurrenceOrdinalValueStrings) / sizeof(RecurrenceOrdinalValueStrings[0])] isEqual:RecurrenceOrdinalValueStringsWant]) { fprintf(stderr, "FAIL RecurrenceOrdinalValueStrings\n"); ++f; }
	NSArray *dayStringsWant = @[@"", @"Sunday", @"Monday", @"Tuesday", @"Wednesday", @"Thursday", @"Friday", @"Saturday"];
	if (![[NSArray arrayWithObjects:dayStrings count:sizeof(dayStrings) / sizeof(dayStrings[0])] isEqual:dayStringsWant]) { fprintf(stderr, "FAIL dayStrings\n"); ++f; }
	NSArray *frequencyStringsWant = @[@"Every day", @"Every week", @"Every month", @"Every year", @"Something else"];
	if (![[NSArray arrayWithObjects:frequencyStrings count:sizeof(frequencyStrings) / sizeof(frequencyStrings[0])] isEqual:frequencyStringsWant]) { fprintf(stderr, "FAIL frequencyStrings\n"); ++f; }
	NSArray *monthlyRuleTypeStringsWant = @[@"On fixed dates", @"On certain weekdays"];
	if (![[NSArray arrayWithObjects:monthlyRuleTypeStrings count:sizeof(monthlyRuleTypeStrings) / sizeof(monthlyRuleTypeStrings[0])] isEqual:monthlyRuleTypeStringsWant]) { fprintf(stderr, "FAIL monthlyRuleTypeStrings\n"); ++f; }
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
	if (ivc != (strcmp(name, "CalUIDayMiniMonthDayCell") == 0)) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"caluiPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"caluiPipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"caluiClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"caluiClosedClsIndSel"), 0, name);
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) {
		if ([[e name] isEqual:@"NSWindowServerCommunicationException"]) { printf("SKIP instance of %s: no window server\n", name); return f; }
		fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]);
	}
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"caluiPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"caluiPipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"caluiClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"caluiClosedInstIndSel"), 0, name);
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
		f += check_string_arrays();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL calendarui_test: %d\n", f); return 1; }
		printf("PASS: calendarui_test\n");
		return 0;
	}
}
