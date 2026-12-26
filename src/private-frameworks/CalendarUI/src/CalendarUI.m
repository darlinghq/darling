/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarUI/CalendarUI.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void CalendarUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

// Some of AppKit's own stub classes return a signature for every selector, so ask super only for real methods.
#define CALENDARUI_FWD_CLASS(Cls) \
	CALENDARUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return class_getInstanceMethod(object_getClass(self), s) ? [super methodSignatureForSelector:s] : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarUIForwardInvocation(self, inv); } \
	@end

CALENDARUI_FWD_CLASS(CALSoundFile)
CALENDARUI_FWD_CLASS(CALSoundFileManager)
CALENDARUI_FWD_CLASS(CachedMenuElement)
CALENDARUI_FWD_CLASS(CalUIAlarmUtilities)
CALENDARUI_FWD_CLASS(CalUIAutoLayout)
CALENDARUI_FWD_CLASS(CalUICalendarColorSwatch)
CALENDARUI_FWD_CLASS(CalUICalendarPickerTouchBarItemController)
CALENDARUI_FWD_CLASS(CalUICandidateTouchBar)
CALENDARUI_FWD_CLASS(CalUICertificatePanelController)
CALENDARUI_FWD_CLASS(CalUIDatePickerTouchBar)
CALENDARUI_FWD_CLASS(CalUIDateScrubberTouchBar)
CALENDARUI_FWD_CLASS(CalUIDayViewGadgetDefaultAppearance)
CALENDARUI_FWD_CLASS(CalUIEKIdentityUtils)
CALENDARUI_FWD_CLASS(CalUIEventViewTouchBar)
CALENDARUI_FWD_CLASS(CalUIGadgetViewTouchBar)
CALENDARUI_FWD_CLASS(CalUILocationSearchManager)
CALENDARUI_FWD_CLASS(CalUILocationSuggestionManager)
CALENDARUI_FWD_CLASS(CalUILocationSuggestionResult)
CALENDARUI_FWD_CLASS(CalUILogSubsystem)
CALENDARUI_FWD_CLASS(CalUIMiniMonthViewFormatter)
CALENDARUI_FWD_CLASS(CalUIOccurrenceUtilities)
CALENDARUI_FWD_CLASS(CalUIPasswordPanelController)
CALENDARUI_FWD_CLASS(CalUIPopupWindowState)
CALENDARUI_FWD_CLASS(CalUISuggestionsFieldController)
CALENDARUI_FWD_CLASS(CalUITimeZoneCityPickerController)
CALENDARUI_FWD_CLASS(CalUITouchBarUtilities)
CALENDARUI_FWD_CLASS(CalUIUtilities)
CALENDARUI_FWD_CLASS(AllDayContentView)
CALENDARUI_FWD_CLASS(CalMenuItem)
CALENDARUI_FWD_CLASS(CalUIAXMiniMonthProxy)
CALENDARUI_FWD_CLASS(CalUIAXScrollView)
CALENDARUI_FWD_CLASS(CalUIAXTextField)
CALENDARUI_FWD_CLASS(CalUIAccordionViewController)
CALENDARUI_FWD_CLASS(CalUIAutoCompleteFieldController)
CALENDARUI_FWD_CLASS(CalUIBackgroundColorView)
CALENDARUI_FWD_CLASS(CalUIBackgroundImageView)
CALENDARUI_FWD_CLASS(CalUICalendarInfoViewController)
CALENDARUI_FWD_CLASS(CalUIColorPicker)
CALENDARUI_FWD_CLASS(CalUIColorPickerButton)
CALENDARUI_FWD_CLASS(CalUIControlView)
CALENDARUI_FWD_CLASS(CalUICustomRecurrenceWindowController)
CALENDARUI_FWD_CLASS(CalUIDateItemView)
CALENDARUI_FWD_CLASS(CalUIDateViewLabel)
CALENDARUI_FWD_CLASS(CalUIDayMiniMonthDayCell)
CALENDARUI_FWD_CLASS(CalUIDayMiniMonthView)
CALENDARUI_FWD_CLASS(CalUIDayMiniMonthWeekNameCell)
CALENDARUI_FWD_CLASS(CalUIDayViewGadget)
CALENDARUI_FWD_CLASS(CalUIDayViewGadgetController)
CALENDARUI_FWD_CLASS(CalUIDayViewVibrantTextField)
CALENDARUI_FWD_CLASS(CalUIDelayedHoverButton)
CALENDARUI_FWD_CLASS(CalUIDelayedHoverButtonTableCellView)
CALENDARUI_FWD_CLASS(CalUIDividerView)
CALENDARUI_FWD_CLASS(CalUIEqualWidthsSegmentedControl)
CALENDARUI_FWD_CLASS(CalUIEventTimeViewController)
CALENDARUI_FWD_CLASS(CalUIEventViewReportJunkControl)
CALENDARUI_FWD_CLASS(CalUIFastStackView)
CALENDARUI_FWD_CLASS(CalUIFlippedView)
CALENDARUI_FWD_CLASS(CalUIHyperlinkButton)
CALENDARUI_FWD_CLASS(CalUIHyperlinkButtonCell)
CALENDARUI_FWD_CLASS(CalUIHyperlinkTextView)
CALENDARUI_FWD_CLASS(CalUIIntegerFormatter)
CALENDARUI_FWD_CLASS(CalUILabel)
CALENDARUI_FWD_CLASS(CalUILayerBackedView)
CALENDARUI_FWD_CLASS(CalUIListViewCell)
CALENDARUI_FWD_CLASS(CalUIOccurrenceTableCellView)
CALENDARUI_FWD_CLASS(CalUIPopupContentView)
CALENDARUI_FWD_CLASS(CalUIPopupWindow)
CALENDARUI_FWD_CLASS(CalUIResettingScrollViewController)
CALENDARUI_FWD_CLASS(CalUIResizingTextField)
CALENDARUI_FWD_CLASS(CalUIRowView)
CALENDARUI_FWD_CLASS(CalUISuggestionsTable)
CALENDARUI_FWD_CLASS(CalUISuggestionsWindow)
CALENDARUI_FWD_CLASS(CalUITextFieldCell)
CALENDARUI_FWD_CLASS(CalUITextFieldEditor)
CALENDARUI_FWD_CLASS(CalUIVibrantDividerRowView)
CALENDARUI_FWD_CLASS(CalUIVibrantView)
CALENDARUI_FWD_CLASS(EKUIPopUpButton)
CALENDARUI_FWD_CLASS(CalUIBackgroundSegmentView)
CALENDARUI_FWD_CLASS(CalUIBoxOccurrenceContentView)
CALENDARUI_FWD_CLASS(CalUIBoxOccurrenceTravelTimeView)
CALENDARUI_FWD_CLASS(CalUIDayViewAllDayView)
CALENDARUI_FWD_CLASS(CalUIDayViewTimeLineView)
CALENDARUI_FWD_CLASS(CalUIFontSmoothedTextField)
CALENDARUI_FWD_CLASS(CalUIListViewAllDayEventCell)
CALENDARUI_FWD_CLASS(CalUIListViewCellBackground)
CALENDARUI_FWD_CLASS(CalUIListViewReminderCell)
CALENDARUI_FWD_CLASS(CalUIListViewTimedEventCell)
CALENDARUI_FWD_CLASS(CalUISuggestionsField)
CALENDARUI_FWD_CLASS(CalUITimeZonePicker)
CALENDARUI_FWD_CLASS(CalUIViewWithCornerRadius)
CALENDARUI_FWD_CLASS(CalUIAutoCompleteField)
CALENDARUI_FWD_CLASS(CalUIDayViewGadgetOccurrence)

#undef CALENDARUI_FWD_CLASS
