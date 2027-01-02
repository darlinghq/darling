/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarUI/CalendarUI.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALENDARUI_EXPORT NSString * const CALGroupPboardType = @"CALGroupPboardType";
CALENDARUI_EXPORT NSString * const CALLocationPboardType = @"CALLocationPboardType";
CALENDARUI_EXPORT NSString * const CALResourcePboardType = @"CALResourcePboardType";
CALENDARUI_EXPORT NSString * const CalAccountsNS_CertificatePanel = @"com.apple.calendar.accounts.certificate.panel";
CALENDARUI_EXPORT NSString * const CalLaunchSuggestedEventURLString = @"calshow://launchSuggestedEvent";
CALENDARUI_EXPORT NSString * const CalLinkColorAttributeName = @"CalLinkColorName";
CALENDARUI_EXPORT NSString * const CalUILocationErrorDomain = @"CalUILocationErrorDomain";
CALENDARUI_EXPORT NSString * const CalUIRecentlyUsedTimeZonesKey = @"RecentlyUsedTimeZones";
CALENDARUI_EXPORT NSString * const EKUIAttendeePasteboardType = @"EKUIAttendeePasteboardType";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerBetweenSpacing = @"betweenSpacing";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerBetweenSpacingExpanded = @"betweenSpacingExpanded";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerBottomSpacing = @"bottomSpacing";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerBottomSpacingExpanded = @"bottomSpacingExpanded";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerBottomSpacingLast = @"bottomSpacingLast";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerConditionKey = @"condition";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerSpacingKey = @"spacing";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerTopSpacing = @"topSpacing";
CALENDARUI_EXPORT NSString * const EKUIGadgetContainerTopSpacingExpanded = @"topSpacingExpanded";
CALENDARUI_EXPORT NSString * const RecurrenceOrdinalDayPickerValueStrings[11] = {@"", @"Sunday", @"Monday", @"Tuesday", @"Wednesday", @"Thursday", @"Friday", @"Saturday", @"Any day", @"Working day", @"Saturday or Sunday"};
CALENDARUI_EXPORT NSString * const RecurrenceOrdinalValueStrings[7] = {@"1st", @"2nd", @"3rd", @"4th", @"5th", @"One before the last", @"The last one"};
CALENDARUI_EXPORT NSString * const aifCALSoundFileExtension = @"aif";
CALENDARUI_EXPORT NSString * const aiffCALSoundFileExtension = @"aiff";
CALENDARUI_EXPORT NSString * const dayStrings[8] = {@"", @"Sunday", @"Monday", @"Tuesday", @"Wednesday", @"Thursday", @"Friday", @"Saturday"};
CALENDARUI_EXPORT NSString * const frequencyStrings[5] = {@"Every day", @"Every week", @"Every month", @"Every year", @"Something else"};
CALENDARUI_EXPORT NSString * const monthlyRuleTypeStrings[2] = {@"On fixed dates", @"On certain weekdays"};
CALENDARUI_EXPORT NSString * const searchingContacts = @"Contacts";
CALENDARUI_EXPORT NSString * const searchingCurrentLocation = @"CurrentLocation";
CALENDARUI_EXPORT NSString * const searchingMK = @"MapKit";
CALENDARUI_EXPORT NSString * const searchingMeCard = @"MeCard";
CALENDARUI_EXPORT NSString * const searchingRecents = @"Recents";
CALENDARUI_EXPORT NSString * const searchingVirtualConference = @"VirtualConference";
CALENDARUI_EXPORT NSString * const touchBarIdentifierCandidate = @"com.apple.calendar.candidate";
CALENDARUI_EXPORT NSString * const touchBarIdentifierCustomAlert = @"com.apple.calendar.customAlert";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDatePicker = @"com.apple.calendar.datePicker";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDatePickerAccessoryAllDay = @"com.apple.calendar.datePicker.accessory.allDay";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDatePickerAccessoryDateScrubber = @"com.apple.calendar.datePicker.accessory.dateScrubber";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDateScrubber = @"com.apple.calendar.dateScrubber";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDateScrubberTodayButton = @"com.apple.calendar.dateScrubber.todayButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierDoneButton = @"com.apple.calendar.doneButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewCalendarPicker = @"com.apple.calendar.eventView.calendarPicker";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewCalendarPickerPopover = @"com.apple.calendar.eventView.calendarPickerPopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewEscButton = @"com.apple.calendar.eventView.escButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewEscSecondaryButton = @"com.apple.calendar.eventView.escSecondaryButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInspectorFields = @"com.apple.calendar.eventView.inspectorFields";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInspectorInviteesPopover = @"com.apple.calendar.eventView.inspectorInviteesPopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInspectorLocationPopover = @"com.apple.calendar.eventView.inspectorLocationPopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInspectorTimePopover = @"com.apple.calendar.eventView.inspectorTimePopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInspectorToggle = @"com.apple.calendar.eventView.inspectorToggle";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInvitation = @"com.apple.calendar.eventView.invitation";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInvitationDelete = @"com.apple.calendar.eventView.invitationDelete";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInvitationReportJunk = @"com.apple.calendar.eventView.invitationReportJunk";
CALENDARUI_EXPORT NSString * const touchBarIdentifierEventViewInvitationResponse = @"com.apple.calendar.eventView.invitationResponse";
CALENDARUI_EXPORT NSString * const touchBarIdentifierPopoverCloseButton = @"com.apple.calendar.popoverCloseButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderDatePicker = @"com.apple.calendar.reminderDatePicker";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderDatePickerDayScrubber = @"com.apple.calendar.reminderDatePicker.dayScrubber";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderDatePickerTimeWheel = @"com.apple.calendar.reminderDatePicker.timeWheel";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderShareExtension = @"com.apple.reminders.reminderShareExtension";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewAddButton = @"com.apple.reminders.reminderView.addButton";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewCompleteToggle = @"com.apple.reminders.reminderView.completeToggle";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewInspectorFields = @"com.apple.reminders.reminderView.inspectorFields";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewInspectorLocationPopover = @"com.apple.reminders.reminderView.inspectorLocationPopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewInspectorTimePopover = @"com.apple.reminders.reminderView.inspectorTimePopover";
CALENDARUI_EXPORT NSString * const touchBarIdentifierReminderViewInspectorToggle = @"com.apple.reminders.reminderView.inspectorToggle";
CALENDARUI_EXPORT NSString * const touchBarIdentifierRemoveButton = @"com.apple.calendar.removeButton";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define CALENDARUI_STUB_FN(fn) CALENDARUI_EXPORT void *fn(void) { return NULL; }
CALENDARUI_STUB_FN(CALPixelAlignedPoint)
CALENDARUI_STUB_FN(CALPixelAlignedRect)
CALENDARUI_STUB_FN(CALPixelAlignedSize)
CALENDARUI_STUB_FN(CalOffsetToCenterNumberWithFont)
CALENDARUI_STUB_FN(CalRoundToScreenScale)
CALENDARUI_STUB_FN(CalTextDirectionIsLeftToRight)
CALENDARUI_STUB_FN(CalendarUIBundle)
CALENDARUI_STUB_FN(directoryPathForCALSoundType)
#undef CALENDARUI_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CALENDARUI_EXPORT const void *CustomMenuItemTag = NULL;
CALENDARUI_EXPORT const void *DIFFERENCE_DIAMETER = NULL;
CALENDARUI_EXPORT const void *DOT_DIAMETER = NULL;
CALENDARUI_EXPORT const void *FloatingMenuItemTag = NULL;
CALENDARUI_EXPORT const void *MaxRecentlyUsedTimeZones = NULL;
CALENDARUI_EXPORT const void *MinNumOfNewTimeOptions = NULL;
CALENDARUI_EXPORT const void *NoneMenuItemTag = NULL;
CALENDARUI_EXPORT const void *PADDING_BOTTOM = NULL;
CALENDARUI_EXPORT const void *PADDING_LEFT = NULL;
CALENDARUI_EXPORT const void *PADDING_RIGHT = NULL;
CALENDARUI_EXPORT const void *PADDING_TOP = NULL;
CALENDARUI_EXPORT const void *SCROLLVIEW_INSET_BOTTOM = NULL;
CALENDARUI_EXPORT const void *SCROLLVIEW_INSET_HORIZONTAL = NULL;
CALENDARUI_EXPORT const void *SCROLLVIEW_INSET_TOP = NULL;
CALENDARUI_EXPORT const void *SCROLLVIEW_SPACING = NULL;
CALENDARUI_EXPORT const void *SELECTION_DIAMETER = NULL;
CALENDARUI_EXPORT const void *SELECTION_SPACING = NULL;
CALENDARUI_EXPORT const void *UTCMenuItemTag = NULL;
CALENDARUI_EXPORT const void *_sharedCustomRecurrenceWindowController = NULL;
CALENDARUI_EXPORT const void *_sharedInstance = NULL;
CALENDARUI_EXPORT const void *defaultAllowsMultipleMonthlyDayButtonsValue = NULL;
CALENDARUI_EXPORT const void *defaultAllowsMultipleYearlyMonthButtonsValue = NULL;
CALENDARUI_EXPORT const void *defaultAllowsYearlyIntervalChange = NULL;
CALENDARUI_EXPORT const void *defaultFrequencyValue = NULL;
CALENDARUI_EXPORT const void *defaultIntervalValue = NULL;
CALENDARUI_EXPORT const void *defaultMonthlyOrdinalDayValue = NULL;
CALENDARUI_EXPORT const void *defaultMonthlyOrdinalPickerValue = NULL;
CALENDARUI_EXPORT const void *defaultMonthlyRuleType = NULL;
CALENDARUI_EXPORT const void *defaultWeekDayEnabledState = NULL;
CALENDARUI_EXPORT const void *defaultYearlyByDaySwitch = NULL;
CALENDARUI_EXPORT const void *defaultYearlyOrdinalDayValue = NULL;
CALENDARUI_EXPORT const void *defaultYearlyOrdinalPickerValue = NULL;
CALENDARUI_EXPORT const void *numberOfVisibleCandidates = NULL;
CALENDARUI_EXPORT const void *touchBarButtonGroupSpacingSmall = NULL;
CALENDARUI_EXPORT const void *touchBarButtonHeight = NULL;
CALENDARUI_EXPORT const void *touchBarButtonWidthEscape = NULL;
CALENDARUI_EXPORT const void *touchBarButtonWidthLarge = NULL;
CALENDARUI_EXPORT const void *touchBarButtonWidthMedium = NULL;
CALENDARUI_EXPORT const void *touchBarButtonWidthSmall = NULL;
CALENDARUI_EXPORT const void *touchBarStackViewSpacingQuickType = NULL;
CALENDARUI_EXPORT const void *touchBarStackViewSpacingSmall = NULL;
CALENDARUI_EXPORT const void *touchBarStackViewWidthIcon = NULL;
CALENDARUI_EXPORT const void *touchBarStackViewWidthQuickType = NULL;
CALENDARUI_EXPORT const void *touchBarStackViewWidthStandard = NULL;

static inline void CalendarUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

// Some of AppKit's own stub classes return a signature for every selector, so ask super only for real methods.
#define CALENDARUI_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return class_getInstanceMethod(object_getClass(self), s) ? [super methodSignatureForSelector:s] : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarUIForwardInvocation(self, inv); }

#define CALENDARUI_FWD_CLASS(Cls) \
	CALENDARUI_EXPORT @implementation Cls \
	CALENDARUI_FWD_METHODS \
	@end

static BOOL CalUIViewsShareAncestor(NSView *a, NSView *b)
{
	if (!a || !b) return NO;
	for (NSView *va = a; va != nil; va = [va superview]) {
		for (NSView *vb = b; vb != nil; vb = [vb superview]) {
			if (va == vb) return YES;
		}
	}
	return NO;
}

static void CalUIDisableMaskForDescendant(NSView *view, NSView *otherView)
{
	if (view == otherView) return;
	if ([otherView isDescendantOf:view]) [otherView setTranslatesAutoresizingMaskIntoConstraints:NO];
	else [view setTranslatesAutoresizingMaskIntoConstraints:NO];
}

// GUESS: creates and activates matching Auto Layout constraints; nil views or missing superviews return nil or empty arrays.
CALENDARUI_EXPORT @implementation CalUIAutoLayout
+ (NSLayoutConstraint *)alignView:(NSView *)view toView:(NSView *)otherView withAttribute:(NSLayoutAttribute)attribute
{
	if (!view || !otherView) return nil;
	CalUIDisableMaskForDescendant(view, otherView);
	NSLayoutConstraint *c = [NSLayoutConstraint constraintWithItem:view
		attribute:attribute relatedBy:NSLayoutRelationEqual
		toItem:otherView attribute:attribute multiplier:1.0 constant:0.0];
	if (CalUIViewsShareAncestor(view, otherView)) [c setActive:YES];
	return c;
}

+ (NSLayoutConstraint *)setHeight:(CGFloat)height forView:(NSView *)view
{
	if (!view) return nil;
	[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	NSLayoutConstraint *c = [NSLayoutConstraint constraintWithItem:view
		attribute:NSLayoutAttributeHeight relatedBy:NSLayoutRelationEqual
		toItem:nil attribute:NSLayoutAttributeNotAnAttribute multiplier:1.0 constant:height];
	[c setActive:YES];
	return c;
}

+ (NSArray<NSLayoutConstraint *> *)spanWidthOfView:(NSView *)view withView:(NSView *)otherView
{
	if (!view || !otherView) return [NSArray array];
	CalUIDisableMaskForDescendant(view, otherView);
	NSLayoutConstraint *leading = [NSLayoutConstraint constraintWithItem:view
		attribute:NSLayoutAttributeLeading relatedBy:NSLayoutRelationEqual
		toItem:otherView attribute:NSLayoutAttributeLeading multiplier:1.0 constant:0.0];
	NSLayoutConstraint *trailing = [NSLayoutConstraint constraintWithItem:view
		attribute:NSLayoutAttributeTrailing relatedBy:NSLayoutRelationEqual
		toItem:otherView attribute:NSLayoutAttributeTrailing multiplier:1.0 constant:0.0];
	NSArray<NSLayoutConstraint *> *constraints = [NSArray arrayWithObjects:leading, trailing, nil];
	if (CalUIViewsShareAncestor(view, otherView)) [NSLayoutConstraint activateConstraints:constraints];
	return constraints;
}

+ (NSArray<NSLayoutConstraint *> *)fillContainerWithView:(NSView *)view
{
	NSView *container = [view superview];
	if (!view || !container) return [NSArray array];
	[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	NSArray<NSLayoutConstraint *> *constraints = [NSArray arrayWithObjects:
		[NSLayoutConstraint constraintWithItem:view attribute:NSLayoutAttributeLeading relatedBy:NSLayoutRelationEqual toItem:container attribute:NSLayoutAttributeLeading multiplier:1.0 constant:0.0],
		[NSLayoutConstraint constraintWithItem:view attribute:NSLayoutAttributeTrailing relatedBy:NSLayoutRelationEqual toItem:container attribute:NSLayoutAttributeTrailing multiplier:1.0 constant:0.0],
		[NSLayoutConstraint constraintWithItem:view attribute:NSLayoutAttributeTop relatedBy:NSLayoutRelationEqual toItem:container attribute:NSLayoutAttributeTop multiplier:1.0 constant:0.0],
		[NSLayoutConstraint constraintWithItem:view attribute:NSLayoutAttributeBottom relatedBy:NSLayoutRelationEqual toItem:container attribute:NSLayoutAttributeBottom multiplier:1.0 constant:0.0],
		nil];
	[NSLayoutConstraint activateConstraints:constraints];
	return constraints;
}

CALENDARUI_FWD_METHODS
@end

@implementation NSImage (CalendarUI)
// GUESS: delegates to the public system-symbol lookup with no accessibility description.
+ (NSImage *)calSymbolImageNamed:(NSString *)name
{
	return name ? [self imageWithSystemSymbolName:name accessibilityDescription:nil] : nil;
}
@end

CALENDARUI_FWD_CLASS(CALSoundFile)
CALENDARUI_FWD_CLASS(CALSoundFileManager)
CALENDARUI_FWD_CLASS(CachedMenuElement)
CALENDARUI_FWD_CLASS(CalUIAlarmUtilities)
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
CALENDARUI_FWD_CLASS(EKUIAttendeeFreeBusyInfo)
CALENDARUI_FWD_CLASS(EKUIFileItem)
CALENDARUI_FWD_CLASS(EKUIGadget)
CALENDARUI_FWD_CLASS(EKUIGadgetContainer)
CALENDARUI_FWD_CLASS(EKUIGadgetContainerAnimation)
CALENDARUI_FWD_CLASS(EKUIGadgetContainerAnimator)
CALENDARUI_FWD_CLASS(EKUIMapGadgetMapAnnotation)
CALENDARUI_FWD_CLASS(EKUIParticipantDisplayState)
CALENDARUI_FWD_CLASS(EKUIVirtualConference)
CALENDARUI_FWD_CLASS(EKViewControllerSettings)
CALENDARUI_FWD_CLASS(GroupedTableViewController)
CALENDARUI_FWD_CLASS(SwappableViewControllerImplementationFactory)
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
CALENDARUI_FWD_CLASS(CalUIVoiceOverFriendlyMatrix)
CALENDARUI_FWD_CLASS(DottedLineView)
CALENDARUI_FWD_CLASS(EKEventViewController)
CALENDARUI_FWD_CLASS(EKEventViewControllerSettings)
CALENDARUI_FWD_CLASS(EKUIAlarmButton)
CALENDARUI_FWD_CLASS(EKUIAlarmContainerView)
CALENDARUI_FWD_CLASS(EKUIAttachmentCellView)
CALENDARUI_FWD_CLASS(EKUIAttachmentLinkCellView)
CALENDARUI_FWD_CLASS(EKUIAttachmentTableView)
CALENDARUI_FWD_CLASS(EKUIAttendeesControlContainer)
CALENDARUI_FWD_CLASS(EKUIAutocompleteView)
CALENDARUI_FWD_CLASS(EKUIButton)
CALENDARUI_FWD_CLASS(EKUICalendarPopUpButton)
CALENDARUI_FWD_CLASS(EKUICallButton)
CALENDARUI_FWD_CLASS(EKUIClickThoughTextField)
CALENDARUI_FWD_CLASS(EKUIClickThroughImage)
CALENDARUI_FWD_CLASS(EKUIColorBarGadgetContainer)
CALENDARUI_FWD_CLASS(EKUICompositeGadget)
CALENDARUI_FWD_CLASS(EKUICountField)
CALENDARUI_FWD_CLASS(EKUICustomAlarmView)
CALENDARUI_FWD_CLASS(EKUICustomAlarmViewController)
CALENDARUI_FWD_CLASS(EKUIDateTimeGadgetContainer)
CALENDARUI_FWD_CLASS(EKUIErrorButton)
CALENDARUI_FWD_CLASS(EKUIFlexibleItemView)
CALENDARUI_FWD_CLASS(EKUIFlexibleLayoutItem)
CALENDARUI_FWD_CLASS(EKUIGadgetContainerView)
CALENDARUI_FWD_CLASS(EKUIGadgetScrollView)
CALENDARUI_FWD_CLASS(EKUIGadgetView)
CALENDARUI_FWD_CLASS(EKUIKeyViewButton)
CALENDARUI_FWD_CLASS(EKUILabeledGadget)
CALENDARUI_FWD_CLASS(EKUILocationTableCellView)
CALENDARUI_FWD_CLASS(EKUIMapContainerView)
CALENDARUI_FWD_CLASS(EKUIMapView)
CALENDARUI_FWD_CLASS(EKUIPlusButton)
CALENDARUI_FWD_CLASS(EKUIPopUpButton)
CALENDARUI_FWD_CLASS(EKUIPopUpButtonCell)
CALENDARUI_FWD_CLASS(EKUIProposedTimeResponseView)
CALENDARUI_FWD_CLASS(EKUIProximityCircle)
CALENDARUI_FWD_CLASS(EKUIRadialMapController)
CALENDARUI_FWD_CLASS(EKUIReverseCircleRenderer)
CALENDARUI_FWD_CLASS(EKUIShareeControlContainer)
CALENDARUI_FWD_CLASS(EKUISingleViewGadget)
CALENDARUI_FWD_CLASS(EKUITextButton)
CALENDARUI_FWD_CLASS(EKUITextButtonCell)
CALENDARUI_FWD_CLASS(EKUITokenAttachmentCell)
CALENDARUI_FWD_CLASS(EKUITokenButton)
CALENDARUI_FWD_CLASS(EKUITokenField)
CALENDARUI_FWD_CLASS(EKUITokenFieldCell)
CALENDARUI_FWD_CLASS(EKUITravelTimeCustomViewController)
CALENDARUI_FWD_CLASS(EKUITravelTimeSpinnerView)
CALENDARUI_FWD_CLASS(EKUIVibrantView)
CALENDARUI_FWD_CLASS(EKUIWeatherBox)
CALENDARUI_FWD_CLASS(EKView)
CALENDARUI_FWD_CLASS(EKViewController)
CALENDARUI_FWD_CLASS(EKViewScrollView)
CALENDARUI_FWD_CLASS(HourLabel)
CALENDARUI_FWD_CLASS(IGPopupContentView)
CALENDARUI_FWD_CLASS(IGPopupWindow)
CALENDARUI_FWD_CLASS(IGPopupWindowController)
CALENDARUI_FWD_CLASS(IIClosableDatePicker)
CALENDARUI_FWD_CLASS(IIDatePicker)
CALENDARUI_FWD_CLASS(IIDatePickerPanel)
CALENDARUI_FWD_CLASS(IIDatePickerPanelContentView)
CALENDARUI_FWD_CLASS(IIDatePickerWithMiniCal)
CALENDARUI_FWD_CLASS(IIInsetImageCell)
CALENDARUI_FWD_CLASS(IITimeSuggestionPanelContentView)
CALENDARUI_FWD_CLASS(LeadingIconAndTextView)
CALENDARUI_FWD_CLASS(MapDragHandleView)
CALENDARUI_FWD_CLASS(MapDragRadiusView)
CALENDARUI_FWD_CLASS(NSMinimumSizeButtonCell)
CALENDARUI_FWD_CLASS(NowLabel)
CALENDARUI_FWD_CLASS(ReminderContentView)
CALENDARUI_FWD_CLASS(ReminderStackContentView)
CALENDARUI_FWD_CLASS(TrailingIconsAndTextView)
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
// GUESS: initializes as a zero-frame non-pulldown pop-up button for toolbar placement.
CALENDARUI_EXPORT @implementation CalUITimeZonePicker
- (instancetype)initForToolbar
{
	return [self initWithFrame:NSZeroRect pullsDown:NO];
}

CALENDARUI_FWD_METHODS
@end
CALENDARUI_FWD_CLASS(CalUIViewWithCornerRadius)
CALENDARUI_FWD_CLASS(EKCalendarViewController)
CALENDARUI_FWD_CLASS(EKEventViewControllerDefaultImpl)
CALENDARUI_FWD_CLASS(EKUIAbstractTimeZoneGadget)
CALENDARUI_FWD_CLASS(EKUIAlarmCompositeGadget)
CALENDARUI_FWD_CLASS(EKUIAlarmGadget)
CALENDARUI_FWD_CLASS(EKUIAttachmentTokenAttachmentCell)
CALENDARUI_FWD_CLASS(EKUIAttachmentTokenAttachmentLinkCell)
CALENDARUI_FWD_CLASS(EKUIAttendeeCommentCompositeGadget)
CALENDARUI_FWD_CLASS(EKUIAttendeeCommentSingleGadget)
CALENDARUI_FWD_CLASS(EKUIAttendeeTokenAttachmentCell)
CALENDARUI_FWD_CLASS(EKUIAttendeesGadget)
CALENDARUI_FWD_CLASS(EKUIAvailabilityGadget)
CALENDARUI_FWD_CLASS(EKUICalendarGadget)
CALENDARUI_FWD_CLASS(EKUICalendarPopUpButtonCell)
CALENDARUI_FWD_CLASS(EKUICompositeView)
CALENDARUI_FWD_CLASS(EKUIConferenceToken)
CALENDARUI_FWD_CLASS(EKUIConferenceURLGadget)
CALENDARUI_FWD_CLASS(EKUIContactAllAttendeesGadget)
CALENDARUI_FWD_CLASS(EKUIDateTimeGadget)
CALENDARUI_FWD_CLASS(EKUIDateTimeSummaryGadget)
CALENDARUI_FWD_CLASS(EKUIGadgetIconView)
CALENDARUI_FWD_CLASS(EKUIIsolateableSingleViewGadget)
CALENDARUI_FWD_CLASS(EKUIJunkBannerGadget)
CALENDARUI_FWD_CLASS(EKUILabeledCheckboxGadget)
CALENDARUI_FWD_CLASS(EKUILabeledToggleGadget)
CALENDARUI_FWD_CLASS(EKUILabelledCalendarGadget)
CALENDARUI_FWD_CLASS(EKUILabledTextFieldGadget)
CALENDARUI_FWD_CLASS(EKUILocationGadget)
CALENDARUI_FWD_CLASS(EKUIMapGadget)
CALENDARUI_FWD_CLASS(EKUINewTimeOptionView)
CALENDARUI_FWD_CLASS(EKUINewTimeOptionsGadget)
CALENDARUI_FWD_CLASS(EKUIPriorityGadget)
CALENDARUI_FWD_CLASS(EKUIProposedTimeCompositeGadget)
CALENDARUI_FWD_CLASS(EKUIProposedTimeGadget)
CALENDARUI_FWD_CLASS(EKUIPublicCalendarGadget)
CALENDARUI_FWD_CLASS(EKUIRecurrenceSummaryGadget)
CALENDARUI_FWD_CLASS(EKUIRepeatGadget)
CALENDARUI_FWD_CLASS(EKUIResizingTextField)
CALENDARUI_FWD_CLASS(EKUIShareeTokenAttachmentCell)
CALENDARUI_FWD_CLASS(EKUIShareesGadget)
CALENDARUI_FWD_CLASS(EKUIShowMoreOptionView)
CALENDARUI_FWD_CLASS(EKUIStatusGadget)
CALENDARUI_FWD_CLASS(EKUISubscriptionURLGadget)
CALENDARUI_FWD_CLASS(EKUIThreeButtonGadget)
CALENDARUI_FWD_CLASS(EKUITitleCalendarCompositeGadget)
CALENDARUI_FWD_CLASS(EKUITitleGadget)
CALENDARUI_FWD_CLASS(EKUITokenFieldWithCustomFieldEditor)
CALENDARUI_FWD_CLASS(EKUITravelTimeGadget)
CALENDARUI_FWD_CLASS(EKUIVirtualConferenceNewPopupButtonCell)
CALENDARUI_FWD_CLASS(EKUIVirtualConferencePopupButton)
CALENDARUI_FWD_CLASS(EKUIVirtualConferencePopupButtonCell)
CALENDARUI_FWD_CLASS(IIDatePickerForPanel)
CALENDARUI_FWD_CLASS(TimedContentView)
CALENDARUI_FWD_CLASS(CalUIAutoCompleteField)
CALENDARUI_FWD_CLASS(CalUIDayViewGadgetOccurrence)
CALENDARUI_FWD_CLASS(EKUIAcceptMaybeDeclineGadget)
CALENDARUI_FWD_CLASS(EKUIAddIgnoreGadget)
CALENDARUI_FWD_CLASS(EKUIAllDayGadget)
CALENDARUI_FWD_CLASS(EKUIAllDayToggleGadget)
CALENDARUI_FWD_CLASS(EKUIAttachmentGadget)
CALENDARUI_FWD_CLASS(EKUICommentGadget)
CALENDARUI_FWD_CLASS(EKUICustomRepeatDescriptionField)
CALENDARUI_FWD_CLASS(EKUICustomRepeatDescriptionGadget)
CALENDARUI_FWD_CLASS(EKUIDoneButtonGadget)
CALENDARUI_FWD_CLASS(EKUIDueGadget)
CALENDARUI_FWD_CLASS(EKUIEndRepeatGadget)
CALENDARUI_FWD_CLASS(EKUIEndTimeGadget)
CALENDARUI_FWD_CLASS(EKUIEndTimeZoneGadget)
CALENDARUI_FWD_CLASS(EKUIPrivateGadget)
CALENDARUI_FWD_CLASS(EKUIPrivateToggleGadget)
CALENDARUI_FWD_CLASS(EKUIProposedTimeDateTimeGadget)
CALENDARUI_FWD_CLASS(EKUIRepeatPickerGadget)
CALENDARUI_FWD_CLASS(EKUISendRevertGadget)
CALENDARUI_FWD_CLASS(EKUISingleTextFieldGadget)
CALENDARUI_FWD_CLASS(EKUIStartTimeGadget)
CALENDARUI_FWD_CLASS(EKUIStartTimeZoneGadget)
CALENDARUI_FWD_CLASS(EKUISummaryTextButton)
CALENDARUI_FWD_CLASS(EKUITimeZoneGadget)
CALENDARUI_FWD_CLASS(EKUIUnsubscribeGadget)
CALENDARUI_FWD_CLASS(EKUIEditingField)
CALENDARUI_FWD_CLASS(EKUIImportedEventNoticeGadget)
CALENDARUI_FWD_CLASS(EKUINoteGadget)
CALENDARUI_FWD_CLASS(EKUIReminderEndRepeatGadget)
CALENDARUI_FWD_CLASS(EKUIReminderRepeatPickerGadget)
CALENDARUI_FWD_CLASS(EKUISummaryGadget)
CALENDARUI_FWD_CLASS(EKUIURLGadget)
CALENDARUI_FWD_CLASS(EKUIUnlabelledCommentGadget)
CALENDARUI_FWD_CLASS(EKUIAlarmSummaryGadget)
CALENDARUI_FWD_CLASS(EKUIConferenceNoteGadget)
CALENDARUI_FWD_CLASS(EKUIFamilySummaryGadget)
CALENDARUI_FWD_CLASS(EKUINoteURLAttachmentSummaryGadget)
CALENDARUI_FWD_CLASS(EKUIOptionsSummaryGadget)
CALENDARUI_FWD_CLASS(EKUIProposeNewTimeSummaryGadget)
CALENDARUI_FWD_CLASS(EKUITravelTimeSummaryGadget)

#undef CALENDARUI_FWD_CLASS
#undef CALENDARUI_FWD_METHODS
