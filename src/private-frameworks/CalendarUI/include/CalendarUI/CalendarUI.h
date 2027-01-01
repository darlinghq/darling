/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARUI_H
#define CALENDARUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <MapKit/MKCircle.h>
#import <MapKit/MKCircleRenderer.h>
#import <MapKit/MKMapView.h>

#ifndef CALENDARUI_EXPORT
#define CALENDARUI_EXPORT __attribute__((visibility("default")))
#endif

CALENDARUI_EXPORT extern NSString * const CALGroupPboardType;
CALENDARUI_EXPORT extern NSString * const CALLocationPboardType;
CALENDARUI_EXPORT extern NSString * const CALResourcePboardType;
CALENDARUI_EXPORT extern NSString * const CalAccountsNS_CertificatePanel;
CALENDARUI_EXPORT extern NSString * const CalLaunchSuggestedEventURLString;
CALENDARUI_EXPORT extern NSString * const CalLinkColorAttributeName;
CALENDARUI_EXPORT extern NSString * const CalUILocationErrorDomain;
CALENDARUI_EXPORT extern NSString * const CalUIRecentlyUsedTimeZonesKey;
CALENDARUI_EXPORT extern NSString * const EKUIAttendeePasteboardType;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerBetweenSpacing;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerBetweenSpacingExpanded;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerBottomSpacing;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerBottomSpacingExpanded;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerBottomSpacingLast;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerConditionKey;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerSpacingKey;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerTopSpacing;
CALENDARUI_EXPORT extern NSString * const EKUIGadgetContainerTopSpacingExpanded;
CALENDARUI_EXPORT extern NSString * const RecurrenceOrdinalDayPickerValueStrings[11];
CALENDARUI_EXPORT extern NSString * const RecurrenceOrdinalValueStrings[7];
CALENDARUI_EXPORT extern NSString * const aifCALSoundFileExtension;
CALENDARUI_EXPORT extern NSString * const aiffCALSoundFileExtension;
CALENDARUI_EXPORT extern NSString * const dayStrings[8];
CALENDARUI_EXPORT extern NSString * const frequencyStrings[5];
CALENDARUI_EXPORT extern NSString * const monthlyRuleTypeStrings[2];
CALENDARUI_EXPORT extern NSString * const searchingContacts;
CALENDARUI_EXPORT extern NSString * const searchingCurrentLocation;
CALENDARUI_EXPORT extern NSString * const searchingMK;
CALENDARUI_EXPORT extern NSString * const searchingMeCard;
CALENDARUI_EXPORT extern NSString * const searchingRecents;
CALENDARUI_EXPORT extern NSString * const searchingVirtualConference;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierCandidate;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierCustomAlert;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDatePicker;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDatePickerAccessoryAllDay;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDatePickerAccessoryDateScrubber;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDateScrubber;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDateScrubberTodayButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierDoneButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewCalendarPicker;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewCalendarPickerPopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewEscButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewEscSecondaryButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInspectorFields;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInspectorInviteesPopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInspectorLocationPopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInspectorTimePopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInspectorToggle;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInvitation;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInvitationDelete;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInvitationReportJunk;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierEventViewInvitationResponse;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierPopoverCloseButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderDatePicker;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderDatePickerDayScrubber;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderDatePickerTimeWheel;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderShareExtension;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewAddButton;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewCompleteToggle;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewInspectorFields;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewInspectorLocationPopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewInspectorTimePopover;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierReminderViewInspectorToggle;
CALENDARUI_EXPORT extern NSString * const touchBarIdentifierRemoveButton;

/* GUESS: signatures unknown. */
CALENDARUI_EXPORT void *CALPixelAlignedPoint(void);
CALENDARUI_EXPORT void *CALPixelAlignedRect(void);
CALENDARUI_EXPORT void *CALPixelAlignedSize(void);
CALENDARUI_EXPORT void *CalOffsetToCenterNumberWithFont(void);
CALENDARUI_EXPORT void *CalRoundToScreenScale(void);
CALENDARUI_EXPORT void *CalTextDirectionIsLeftToRight(void);
CALENDARUI_EXPORT void *CalendarUIBundle(void);
CALENDARUI_EXPORT void *directoryPathForCALSoundType(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CALENDARUI_EXPORT extern const void *CustomMenuItemTag;
CALENDARUI_EXPORT extern const void *DIFFERENCE_DIAMETER;
CALENDARUI_EXPORT extern const void *DOT_DIAMETER;
CALENDARUI_EXPORT extern const void *FloatingMenuItemTag;
CALENDARUI_EXPORT extern const void *MaxRecentlyUsedTimeZones;
CALENDARUI_EXPORT extern const void *MinNumOfNewTimeOptions;
CALENDARUI_EXPORT extern const void *NoneMenuItemTag;
CALENDARUI_EXPORT extern const void *PADDING_BOTTOM;
CALENDARUI_EXPORT extern const void *PADDING_LEFT;
CALENDARUI_EXPORT extern const void *PADDING_RIGHT;
CALENDARUI_EXPORT extern const void *PADDING_TOP;
CALENDARUI_EXPORT extern const void *SCROLLVIEW_INSET_BOTTOM;
CALENDARUI_EXPORT extern const void *SCROLLVIEW_INSET_HORIZONTAL;
CALENDARUI_EXPORT extern const void *SCROLLVIEW_INSET_TOP;
CALENDARUI_EXPORT extern const void *SCROLLVIEW_SPACING;
CALENDARUI_EXPORT extern const void *SELECTION_DIAMETER;
CALENDARUI_EXPORT extern const void *SELECTION_SPACING;
CALENDARUI_EXPORT extern const void *UTCMenuItemTag;
CALENDARUI_EXPORT extern const void *_sharedCustomRecurrenceWindowController;
CALENDARUI_EXPORT extern const void *_sharedInstance;
CALENDARUI_EXPORT extern const void *defaultAllowsMultipleMonthlyDayButtonsValue;
CALENDARUI_EXPORT extern const void *defaultAllowsMultipleYearlyMonthButtonsValue;
CALENDARUI_EXPORT extern const void *defaultAllowsYearlyIntervalChange;
CALENDARUI_EXPORT extern const void *defaultFrequencyValue;
CALENDARUI_EXPORT extern const void *defaultIntervalValue;
CALENDARUI_EXPORT extern const void *defaultMonthlyOrdinalDayValue;
CALENDARUI_EXPORT extern const void *defaultMonthlyOrdinalPickerValue;
CALENDARUI_EXPORT extern const void *defaultMonthlyRuleType;
CALENDARUI_EXPORT extern const void *defaultWeekDayEnabledState;
CALENDARUI_EXPORT extern const void *defaultYearlyByDaySwitch;
CALENDARUI_EXPORT extern const void *defaultYearlyOrdinalDayValue;
CALENDARUI_EXPORT extern const void *defaultYearlyOrdinalPickerValue;
CALENDARUI_EXPORT extern const void *numberOfVisibleCandidates;
CALENDARUI_EXPORT extern const void *touchBarButtonGroupSpacingSmall;
CALENDARUI_EXPORT extern const void *touchBarButtonHeight;
CALENDARUI_EXPORT extern const void *touchBarButtonWidthEscape;
CALENDARUI_EXPORT extern const void *touchBarButtonWidthLarge;
CALENDARUI_EXPORT extern const void *touchBarButtonWidthMedium;
CALENDARUI_EXPORT extern const void *touchBarButtonWidthSmall;
CALENDARUI_EXPORT extern const void *touchBarStackViewSpacingQuickType;
CALENDARUI_EXPORT extern const void *touchBarStackViewSpacingSmall;
CALENDARUI_EXPORT extern const void *touchBarStackViewWidthIcon;
CALENDARUI_EXPORT extern const void *touchBarStackViewWidthQuickType;
CALENDARUI_EXPORT extern const void *touchBarStackViewWidthStandard;

/* Not in AppKit's public headers. */
@interface NSTokenAttachmentCell : NSTextAttachmentCell @end
CALENDARUI_EXPORT @interface CALSoundFile : NSObject @end
CALENDARUI_EXPORT @interface CALSoundFileManager : NSObject @end
CALENDARUI_EXPORT @interface CachedMenuElement : NSObject @end
CALENDARUI_EXPORT @interface CalUIAlarmUtilities : NSObject @end
CALENDARUI_EXPORT @interface CalUIAutoLayout : NSObject
+ (NSLayoutConstraint *)alignView:(NSView *)view toView:(NSView *)otherView withAttribute:(NSLayoutAttribute)attribute;
+ (NSLayoutConstraint *)setHeight:(CGFloat)height forView:(NSView *)view;
+ (NSArray<NSLayoutConstraint *> *)spanWidthOfView:(NSView *)view withView:(NSView *)otherView;
+ (NSArray<NSLayoutConstraint *> *)fillContainerWithView:(NSView *)view;
@end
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
CALENDARUI_EXPORT @interface EKUIAttendeeFreeBusyInfo : NSObject @end
CALENDARUI_EXPORT @interface EKUIFileItem : NSObject @end
CALENDARUI_EXPORT @interface EKUIGadget : NSObject @end
CALENDARUI_EXPORT @interface EKUIGadgetContainer : NSObject @end
CALENDARUI_EXPORT @interface EKUIGadgetContainerAnimation : NSObject @end
CALENDARUI_EXPORT @interface EKUIGadgetContainerAnimator : NSObject @end
CALENDARUI_EXPORT @interface EKUIMapGadgetMapAnnotation : NSObject @end
CALENDARUI_EXPORT @interface EKUIParticipantDisplayState : NSObject @end
CALENDARUI_EXPORT @interface EKUIVirtualConference : NSObject @end
CALENDARUI_EXPORT @interface EKViewControllerSettings : NSObject @end
CALENDARUI_EXPORT @interface GroupedTableViewController : NSObject @end
CALENDARUI_EXPORT @interface SwappableViewControllerImplementationFactory : NSObject @end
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
CALENDARUI_EXPORT @interface CalUIVoiceOverFriendlyMatrix : NSMatrix @end
CALENDARUI_EXPORT @interface DottedLineView : NSView @end
CALENDARUI_EXPORT @interface EKEventViewController : NSViewController @end
CALENDARUI_EXPORT @interface EKEventViewControllerSettings : EKViewControllerSettings @end
CALENDARUI_EXPORT @interface EKUIAlarmButton : NSButton @end
CALENDARUI_EXPORT @interface EKUIAlarmContainerView : NSView @end
CALENDARUI_EXPORT @interface EKUIAttachmentCellView : NSTableCellView @end
CALENDARUI_EXPORT @interface EKUIAttachmentLinkCellView : NSTableCellView @end
CALENDARUI_EXPORT @interface EKUIAttachmentTableView : NSTableView @end
CALENDARUI_EXPORT @interface EKUIAttendeesControlContainer : NSView @end
CALENDARUI_EXPORT @interface EKUIAutocompleteView : NSTableCellView @end
CALENDARUI_EXPORT @interface EKUIButton : NSButton @end
CALENDARUI_EXPORT @interface EKUICalendarPopUpButton : NSPopUpButton @end
CALENDARUI_EXPORT @interface EKUICallButton : NSButton @end
CALENDARUI_EXPORT @interface EKUIClickThoughTextField : NSTextField @end
CALENDARUI_EXPORT @interface EKUIClickThroughImage : NSImageView @end
CALENDARUI_EXPORT @interface EKUIColorBarGadgetContainer : EKUIGadgetContainer @end
CALENDARUI_EXPORT @interface EKUICompositeGadget : EKUIGadget @end
CALENDARUI_EXPORT @interface EKUICountField : NSTextField @end
CALENDARUI_EXPORT @interface EKUICustomAlarmView : NSView @end
CALENDARUI_EXPORT @interface EKUICustomAlarmViewController : NSViewController @end
CALENDARUI_EXPORT @interface EKUIDateTimeGadgetContainer : EKUIGadgetContainer @end
CALENDARUI_EXPORT @interface EKUIErrorButton : NSButton @end
CALENDARUI_EXPORT @interface EKUIFlexibleItemView : NSView @end
CALENDARUI_EXPORT @interface EKUIFlexibleLayoutItem : EKUIGadget @end
CALENDARUI_EXPORT @interface EKUIGadgetContainerView : NSView @end
CALENDARUI_EXPORT @interface EKUIGadgetScrollView : NSScrollView @end
CALENDARUI_EXPORT @interface EKUIGadgetView : NSView @end
CALENDARUI_EXPORT @interface EKUIKeyViewButton : NSButton @end
CALENDARUI_EXPORT @interface EKUILabeledGadget : EKUIGadget @end
CALENDARUI_EXPORT @interface EKUILocationTableCellView : NSTableCellView @end
CALENDARUI_EXPORT @interface EKUIMapContainerView : NSView @end
CALENDARUI_EXPORT @interface EKUIMapView : MKMapView @end
CALENDARUI_EXPORT @interface EKUIPlusButton : NSButton @end
CALENDARUI_EXPORT @interface EKUIPopUpButton : NSPopUpButton @end
CALENDARUI_EXPORT @interface EKUIPopUpButtonCell : NSPopUpButtonCell @end
CALENDARUI_EXPORT @interface EKUIProposedTimeResponseView : NSView @end
CALENDARUI_EXPORT @interface EKUIProximityCircle : MKCircle @end
CALENDARUI_EXPORT @interface EKUIRadialMapController : NSViewController @end
CALENDARUI_EXPORT @interface EKUIReverseCircleRenderer : MKCircleRenderer @end
CALENDARUI_EXPORT @interface EKUIShareeControlContainer : NSView @end
CALENDARUI_EXPORT @interface EKUISingleViewGadget : EKUIGadget @end
CALENDARUI_EXPORT @interface EKUITextButton : NSButton @end
CALENDARUI_EXPORT @interface EKUITextButtonCell : NSButtonCell @end
CALENDARUI_EXPORT @interface EKUITokenAttachmentCell : NSTokenAttachmentCell @end
CALENDARUI_EXPORT @interface EKUITokenButton : NSView @end
CALENDARUI_EXPORT @interface EKUITokenField : NSTokenField @end
CALENDARUI_EXPORT @interface EKUITokenFieldCell : NSTokenFieldCell @end
CALENDARUI_EXPORT @interface EKUITravelTimeCustomViewController : NSViewController @end
CALENDARUI_EXPORT @interface EKUITravelTimeSpinnerView : NSView @end
CALENDARUI_EXPORT @interface EKUIVibrantView : NSView @end
CALENDARUI_EXPORT @interface EKUIWeatherBox : NSView @end
CALENDARUI_EXPORT @interface EKView : NSView @end
CALENDARUI_EXPORT @interface EKViewController : NSViewController @end
CALENDARUI_EXPORT @interface EKViewScrollView : NSScrollView @end
CALENDARUI_EXPORT @interface HourLabel : NSTextField @end
CALENDARUI_EXPORT @interface IGPopupContentView : NSView @end
CALENDARUI_EXPORT @interface IGPopupWindow : NSWindow @end
CALENDARUI_EXPORT @interface IGPopupWindowController : NSWindowController @end
CALENDARUI_EXPORT @interface IIClosableDatePicker : NSDatePicker @end
CALENDARUI_EXPORT @interface IIDatePicker : NSDatePicker @end
CALENDARUI_EXPORT @interface IIDatePickerPanel : NSPanel @end
CALENDARUI_EXPORT @interface IIDatePickerPanelContentView : NSView @end
CALENDARUI_EXPORT @interface IIDatePickerWithMiniCal : NSView @end
CALENDARUI_EXPORT @interface IIInsetImageCell : NSImageCell @end
CALENDARUI_EXPORT @interface IITimeSuggestionPanelContentView : NSView @end
CALENDARUI_EXPORT @interface LeadingIconAndTextView : NSView @end
CALENDARUI_EXPORT @interface MapDragHandleView : NSView @end
CALENDARUI_EXPORT @interface MapDragRadiusView : NSView @end
CALENDARUI_EXPORT @interface NSMinimumSizeButtonCell : NSButtonCell @end
CALENDARUI_EXPORT @interface NowLabel : NSTextField @end
CALENDARUI_EXPORT @interface ReminderContentView : NSView @end
CALENDARUI_EXPORT @interface ReminderStackContentView : NSView @end
CALENDARUI_EXPORT @interface TrailingIconsAndTextView : NSView @end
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
CALENDARUI_EXPORT @interface CalUITimeZonePicker : EKUIPopUpButton
- (instancetype)initForToolbar;
@end

@interface NSImage (CalendarUI)
+ (NSImage *)calSymbolImageNamed:(NSString *)name;
@end
CALENDARUI_EXPORT @interface CalUIViewWithCornerRadius : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface EKCalendarViewController : EKViewController @end
CALENDARUI_EXPORT @interface EKEventViewControllerDefaultImpl : EKViewController @end
CALENDARUI_EXPORT @interface EKUIAbstractTimeZoneGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIAlarmCompositeGadget : EKUICompositeGadget @end
CALENDARUI_EXPORT @interface EKUIAlarmGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIAttachmentTokenAttachmentCell : EKUITokenAttachmentCell @end
CALENDARUI_EXPORT @interface EKUIAttachmentTokenAttachmentLinkCell : EKUITokenAttachmentCell @end
CALENDARUI_EXPORT @interface EKUIAttendeeCommentCompositeGadget : EKUICompositeGadget @end
CALENDARUI_EXPORT @interface EKUIAttendeeCommentSingleGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIAttendeeTokenAttachmentCell : EKUITokenAttachmentCell @end
CALENDARUI_EXPORT @interface EKUIAttendeesGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIAvailabilityGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUICalendarGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUICalendarPopUpButtonCell : EKUIPopUpButtonCell @end
CALENDARUI_EXPORT @interface EKUICompositeView : EKUIGadgetView @end
CALENDARUI_EXPORT @interface EKUIConferenceToken : EKUITokenButton @end
CALENDARUI_EXPORT @interface EKUIConferenceURLGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIContactAllAttendeesGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIDateTimeGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIDateTimeSummaryGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIGadgetIconView : EKUIGadgetView @end
CALENDARUI_EXPORT @interface EKUIIsolateableSingleViewGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIJunkBannerGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUILabeledCheckboxGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUILabeledToggleGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUILabelledCalendarGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUILabledTextFieldGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUILocationGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIMapGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUINewTimeOptionView : CalUIControlView @end
CALENDARUI_EXPORT @interface EKUINewTimeOptionsGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIPriorityGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIProposedTimeCompositeGadget : EKUICompositeGadget @end
CALENDARUI_EXPORT @interface EKUIProposedTimeGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIPublicCalendarGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIRecurrenceSummaryGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIRepeatGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIResizingTextField : CalUIResizingTextField @end
CALENDARUI_EXPORT @interface EKUIShareeTokenAttachmentCell : EKUITokenAttachmentCell @end
CALENDARUI_EXPORT @interface EKUIShareesGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIShowMoreOptionView : CalUIControlView @end
CALENDARUI_EXPORT @interface EKUIStatusGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUISubscriptionURLGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIThreeButtonGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUITitleCalendarCompositeGadget : EKUICompositeGadget @end
CALENDARUI_EXPORT @interface EKUITitleGadget : EKUISingleViewGadget @end
CALENDARUI_EXPORT @interface EKUITokenFieldWithCustomFieldEditor : EKUITokenField @end
CALENDARUI_EXPORT @interface EKUITravelTimeGadget : EKUILabeledGadget @end
CALENDARUI_EXPORT @interface EKUIVirtualConferenceNewPopupButtonCell : EKUIPopUpButtonCell @end
CALENDARUI_EXPORT @interface EKUIVirtualConferencePopupButton : EKUIPopUpButton @end
CALENDARUI_EXPORT @interface EKUIVirtualConferencePopupButtonCell : EKUIPopUpButtonCell @end
CALENDARUI_EXPORT @interface IIDatePickerForPanel : IIDatePicker @end
CALENDARUI_EXPORT @interface TimedContentView : CalUILayerBackedView @end
CALENDARUI_EXPORT @interface CalUIAutoCompleteField : CalUISuggestionsField @end
CALENDARUI_EXPORT @interface CalUIDayViewGadgetOccurrence : CalUIBoxOccurrenceContentView @end
CALENDARUI_EXPORT @interface EKUIAcceptMaybeDeclineGadget : EKUIThreeButtonGadget @end
CALENDARUI_EXPORT @interface EKUIAddIgnoreGadget : EKUIThreeButtonGadget @end
CALENDARUI_EXPORT @interface EKUIAllDayGadget : EKUILabeledCheckboxGadget @end
CALENDARUI_EXPORT @interface EKUIAllDayToggleGadget : EKUILabeledToggleGadget @end
CALENDARUI_EXPORT @interface EKUIAttachmentGadget : EKUIIsolateableSingleViewGadget @end
CALENDARUI_EXPORT @interface EKUICommentGadget : EKUILabledTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUICustomRepeatDescriptionField : EKUIResizingTextField @end
CALENDARUI_EXPORT @interface EKUICustomRepeatDescriptionGadget : EKUIRepeatGadget @end
CALENDARUI_EXPORT @interface EKUIDoneButtonGadget : EKUIThreeButtonGadget @end
CALENDARUI_EXPORT @interface EKUIDueGadget : EKUIDateTimeGadget @end
CALENDARUI_EXPORT @interface EKUIEndRepeatGadget : EKUIDateTimeGadget @end
CALENDARUI_EXPORT @interface EKUIEndTimeGadget : EKUIDateTimeGadget @end
CALENDARUI_EXPORT @interface EKUIEndTimeZoneGadget : EKUIAbstractTimeZoneGadget @end
CALENDARUI_EXPORT @interface EKUIPrivateGadget : EKUILabeledCheckboxGadget @end
CALENDARUI_EXPORT @interface EKUIPrivateToggleGadget : EKUILabeledToggleGadget @end
CALENDARUI_EXPORT @interface EKUIProposedTimeDateTimeGadget : EKUIDateTimeGadget @end
CALENDARUI_EXPORT @interface EKUIRepeatPickerGadget : EKUIRepeatGadget @end
CALENDARUI_EXPORT @interface EKUISendRevertGadget : EKUIThreeButtonGadget @end
CALENDARUI_EXPORT @interface EKUISingleTextFieldGadget : EKUIIsolateableSingleViewGadget @end
CALENDARUI_EXPORT @interface EKUIStartTimeGadget : EKUIDateTimeGadget @end
CALENDARUI_EXPORT @interface EKUIStartTimeZoneGadget : EKUIAbstractTimeZoneGadget @end
CALENDARUI_EXPORT @interface EKUISummaryTextButton : EKUIResizingTextField @end
CALENDARUI_EXPORT @interface EKUITimeZoneGadget : EKUIAbstractTimeZoneGadget @end
CALENDARUI_EXPORT @interface EKUIUnsubscribeGadget : EKUIThreeButtonGadget @end
CALENDARUI_EXPORT @interface EKUIEditingField : CalUIAutoCompleteField @end
CALENDARUI_EXPORT @interface EKUIImportedEventNoticeGadget : EKUISingleTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUINoteGadget : EKUISingleTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUIReminderEndRepeatGadget : EKUIEndRepeatGadget @end
CALENDARUI_EXPORT @interface EKUIReminderRepeatPickerGadget : EKUIRepeatPickerGadget @end
CALENDARUI_EXPORT @interface EKUISummaryGadget : EKUISingleTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUIURLGadget : EKUISingleTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUIUnlabelledCommentGadget : EKUISingleTextFieldGadget @end
CALENDARUI_EXPORT @interface EKUIAlarmSummaryGadget : EKUISummaryGadget @end
CALENDARUI_EXPORT @interface EKUIConferenceNoteGadget : EKUINoteGadget @end
CALENDARUI_EXPORT @interface EKUIFamilySummaryGadget : EKUISummaryGadget @end
CALENDARUI_EXPORT @interface EKUINoteURLAttachmentSummaryGadget : EKUISummaryGadget @end
CALENDARUI_EXPORT @interface EKUIOptionsSummaryGadget : EKUISummaryGadget @end
CALENDARUI_EXPORT @interface EKUIProposeNewTimeSummaryGadget : EKUISummaryGadget @end
CALENDARUI_EXPORT @interface EKUITravelTimeSummaryGadget : EKUISummaryGadget @end

#endif
