/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARUI_H
#define CALENDARUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef CALENDARUI_EXPORT
#define CALENDARUI_EXPORT __attribute__((visibility("default")))
#endif

CALENDARUI_EXPORT @interface CALSoundFile : NSObject @end
CALENDARUI_EXPORT @interface CALSoundFileManager : NSObject @end
CALENDARUI_EXPORT @interface CachedMenuElement : NSObject @end
CALENDARUI_EXPORT @interface CalUIAlarmUtilities : NSObject @end
CALENDARUI_EXPORT @interface CalUIAutoLayout : NSObject @end
CALENDARUI_EXPORT @interface CalUICalendarColorSwatch : NSObject @end
CALENDARUI_EXPORT @interface CalUICalendarPickerTouchBarItemController : NSObject @end
CALENDARUI_EXPORT @interface CalUICandidateTouchBar : NSObject @end
CALENDARUI_EXPORT @interface CalUICertificatePanelController : NSObject @end
CALENDARUI_EXPORT @interface CalUIDatePickerTouchBar : NSObject @end
CALENDARUI_EXPORT @interface CalUIDateScrubberTouchBar : NSObject @end
CALENDARUI_EXPORT @interface CalUIDayViewGadgetDefaultAppearance : NSObject @end
CALENDARUI_EXPORT @interface CalUIEKIdentityUtils : NSObject @end
CALENDARUI_EXPORT @interface CalUIEventViewTouchBar : NSObject @end
CALENDARUI_EXPORT @interface CalUIGadgetViewTouchBar : NSObject @end
CALENDARUI_EXPORT @interface CalUILocationSearchManager : NSObject @end
CALENDARUI_EXPORT @interface CalUILocationSuggestionManager : NSObject @end
CALENDARUI_EXPORT @interface CalUILocationSuggestionResult : NSObject @end
CALENDARUI_EXPORT @interface CalUILogSubsystem : NSObject @end
CALENDARUI_EXPORT @interface CalUIMiniMonthViewFormatter : NSObject @end
CALENDARUI_EXPORT @interface CalUIOccurrenceUtilities : NSObject @end
CALENDARUI_EXPORT @interface CalUIPasswordPanelController : NSObject @end
CALENDARUI_EXPORT @interface CalUIPopupWindowState : NSObject @end
CALENDARUI_EXPORT @interface CalUISuggestionsFieldController : NSObject @end
CALENDARUI_EXPORT @interface CalUITimeZoneCityPickerController : NSObject @end
CALENDARUI_EXPORT @interface CalUITouchBarUtilities : NSObject @end
CALENDARUI_EXPORT @interface CalUIUtilities : NSObject @end
CALENDARUI_EXPORT @interface AllDayContentView : NSView @end
CALENDARUI_EXPORT @interface CalMenuItem : NSMenuItem @end
CALENDARUI_EXPORT @interface CalUIAXMiniMonthProxy : NSAccessibilityElement @end
CALENDARUI_EXPORT @interface CalUIAXScrollView : NSScrollView @end
CALENDARUI_EXPORT @interface CalUIAXTextField : NSTextField @end
CALENDARUI_EXPORT @interface CalUIAccordionViewController : NSViewController @end
CALENDARUI_EXPORT @interface CalUIAutoCompleteFieldController : CalUISuggestionsFieldController @end
CALENDARUI_EXPORT @interface CalUIBackgroundColorView : NSView @end
CALENDARUI_EXPORT @interface CalUIBackgroundImageView : NSView @end
CALENDARUI_EXPORT @interface CalUICalendarInfoViewController : NSViewController @end
CALENDARUI_EXPORT @interface CalUIColorPicker : NSView @end
CALENDARUI_EXPORT @interface CalUIColorPickerButton : NSButton @end
CALENDARUI_EXPORT @interface CalUIControlView : NSView @end
CALENDARUI_EXPORT @interface CalUICustomRecurrenceWindowController : NSWindowController @end
CALENDARUI_EXPORT @interface CalUIDateItemView : NSScrubberItemView @end
CALENDARUI_EXPORT @interface CalUIDateViewLabel : NSTextField @end
/* Calendar imports the offset of _date. GUESS: its type. */
CALENDARUI_EXPORT @interface CalUIDayMiniMonthDayCell : NSTextFieldCell { @public id _date; } @end
CALENDARUI_EXPORT @interface CalUIDayMiniMonthView : NSView @end
CALENDARUI_EXPORT @interface CalUIDayMiniMonthWeekNameCell : NSTextFieldCell @end
CALENDARUI_EXPORT @interface CalUIDayViewGadget : NSView @end
CALENDARUI_EXPORT @interface CalUIDayViewGadgetController : NSViewController @end
CALENDARUI_EXPORT @interface CalUIDayViewVibrantTextField : NSTextField @end
CALENDARUI_EXPORT @interface CalUIDelayedHoverButton : NSButton @end
CALENDARUI_EXPORT @interface CalUIDelayedHoverButtonTableCellView : NSTableCellView @end
CALENDARUI_EXPORT @interface CalUIDividerView : NSView @end
CALENDARUI_EXPORT @interface CalUIEqualWidthsSegmentedControl : NSSegmentedControl @end
CALENDARUI_EXPORT @interface CalUIEventTimeViewController : NSViewController @end
CALENDARUI_EXPORT @interface CalUIEventViewReportJunkControl : NSView @end
CALENDARUI_EXPORT @interface CalUIFastStackView : NSView @end
CALENDARUI_EXPORT @interface CalUIFlippedView : NSView @end
CALENDARUI_EXPORT @interface CalUIHyperlinkButton : NSButton @end
CALENDARUI_EXPORT @interface CalUIHyperlinkButtonCell : NSButtonCell @end
CALENDARUI_EXPORT @interface CalUIHyperlinkTextView : NSTextView @end
CALENDARUI_EXPORT @interface CalUIIntegerFormatter : NSNumberFormatter @end
CALENDARUI_EXPORT @interface CalUILabel : NSTextField @end
CALENDARUI_EXPORT @interface CalUILayerBackedView : NSView @end
CALENDARUI_EXPORT @interface CalUIListViewCell : NSView @end
CALENDARUI_EXPORT @interface CalUIOccurrenceTableCellView : NSTableCellView @end
CALENDARUI_EXPORT @interface CalUIPopupContentView : NSView @end
CALENDARUI_EXPORT @interface CalUIPopupWindow : NSWindow @end
CALENDARUI_EXPORT @interface CalUIResettingScrollViewController : NSViewController @end
CALENDARUI_EXPORT @interface CalUIResizingTextField : NSTextField @end
CALENDARUI_EXPORT @interface CalUIRowView : NSView @end
CALENDARUI_EXPORT @interface CalUISuggestionsTable : NSTableView @end
CALENDARUI_EXPORT @interface CalUISuggestionsWindow : NSWindow @end
CALENDARUI_EXPORT @interface CalUITextFieldCell : NSTextFieldCell @end
CALENDARUI_EXPORT @interface CalUITextFieldEditor : NSTextView @end
CALENDARUI_EXPORT @interface CalUIVibrantDividerRowView : NSTableRowView @end
CALENDARUI_EXPORT @interface CalUIVibrantView : NSView @end
CALENDARUI_EXPORT @interface EKUIPopUpButton : NSPopUpButton @end
CALENDARUI_EXPORT @interface CalUIBackgroundSegmentView : CalUIFastStackView @end
CALENDARUI_EXPORT @interface CalUIBoxOccurrenceContentView : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIBoxOccurrenceTravelTimeView : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIDayViewAllDayView : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIDayViewTimeLineView : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIFontSmoothedTextField : CalUIAXTextField @end
CALENDARUI_EXPORT @interface CalUIListViewAllDayEventCell : CalUIListViewCell @end
CALENDARUI_EXPORT @interface CalUIListViewCellBackground : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIListViewReminderCell : CalUIListViewCell @end
CALENDARUI_EXPORT @interface CalUIListViewTimedEventCell : CalUIListViewCell @end
CALENDARUI_EXPORT @interface CalUISuggestionsField : CalUIResizingTextField @end
CALENDARUI_EXPORT @interface CalUITimeZonePicker : EKUIPopUpButton @end
CALENDARUI_EXPORT @interface CalUIViewWithCornerRadius : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIAutoCompleteField : CalUISuggestionsField @end
CALENDARUI_EXPORT @interface CalUIDayViewGadgetOccurrence : CalUIBoxOccurrenceContentView @end

#endif
