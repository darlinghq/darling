/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailSupport/MailSupport.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MailSupport.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierBCCField = @"Mail.bccField";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierCCField = @"Mail.ccField";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierDatePickerCalendar = @"Mail.datePicker.calendar";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierDatePickerStepper = @"Mail.datePicker.stepper";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightArrivalAirport = @"Mail.instantAnswer.flight.arrivalAirport";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightArrivalTime = @"Mail.instantAnswer.flight.arrivalTime";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightArrowImage = @"Mail.instantAnswer.flight.arrowImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightCell = @"Mail.instantAnswer.flight.cell";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightDepartureAirport = @"Mail.instantAnswer.flight.departureAirport";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightDepartureDate = @"Mail.instantAnswer.flight.departureDate";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightDepartureTime = @"Mail.instantAnswer.flight.departureTime";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightImageIcon = @"Mail.instantAnswer.flight.imageIcon";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersFlightOpenLinkButton = @"Mail.instantAnswer.flight.openLinkButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelCell = @"Mail.instantAnswer.hotel.cell";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelCheckInDate = @"Mail.instantAnswer.hotel.checkInDate";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelCityName = @"Mail.instantAnswer.hotel.cityName";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelImageIcon = @"Mail.instantAnswer.hotel.imageIcon";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelName = @"Mail.instantAnswer.hotel.name";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersHotelOpenMapsButton = @"Mail.instantAnswer.hotel.openMapsButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierInstantAnswersViewMessageButton = @"Mail.instantAnswer.viewMessageButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewAddressLabel = @"Mail.messageList.cell.view.addressLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewAttachment = @"Mail.messageList.cell.view.attachment";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewBlockedSender = @"Mail.messageList.cell.view.blockedSender";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewDateLabel = @"Mail.messageList.cell.view.dateLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewDateSentLabel = @"Mail.messageList.cell.view.dateSentLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewDisclosureButton = @"Mail.messageList.cell.view.disclosureButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewFlagged = @"Mail.messageList.cell.view.flagged";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewFollowUpStatus = @"Mail.messageList.cell.view.followUpStatus";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewMailboxLocation = @"Mail.messageList.cell.view.mailboxLocation";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewMute = @"Mail.messageList.cell.view.mute";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewPriority = @"Mail.messageList.cell.view.priority";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewReceiverLabel = @"Mail.messageList.cell.view.receiverLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewRemindMeDate = @"Mail.messageList.cell.view.remindMeDate";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewReplyButton = @"Mail.messageList.cell.view.replyButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewSendLaterDate = @"Mail.messageList.cell.view.sendLaterDate";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewSize = @"Mail.messageList.cell.view.size";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewSubjectLabel = @"Mail.messageList.cell.view.subjectLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewUnread = @"Mail.messageList.cell.view.unread";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageCellViewVIP = @"Mail.messageList.cell.view.VIP";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageList = @"Mail.messageList";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenu = @"Mail.messageView.mailboxesChooserMenu";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenuMailboxMenuItem = @"Mail.messageView.mailboxesChooserMenu.mailboxMenuItem";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionTokenFormat = @"Mail.searchSuggestions.cell.%@";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestions = @"Mail.searchSuggestions";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCell = @"Mail.searchSuggestions.cell";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCellContactImage = @"Mail.searchSuggestions.cell.contactImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCellDocumentImage = @"Mail.searchSuggestions.cell.documentImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCellLinkImage = @"Mail.searchSuggestions.cell.linkImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCellListRowImage = @"Mail.searchSuggestions.cell.listRowImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierMailSearchSuggestionsCellLocationImage = @"Mail.searchSuggestions.cell.locationImage";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierRemindMeTimeSelectionMenu = @"Mail.remindMe.timePickerMenu";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierReplyToField = @"Mail.replyToField";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierSubjectField = @"Mail.subjectField";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatBoldButton = @"Mail.boldButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatFontButton = @"Mail.fontButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatFontSizeButton = @"Mail.fontSizeButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatIndentPopUpButton = @"Mail.indentPopUpButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatItalicButton = @"Mail.italicButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatJustifyCenterButton = @"Mail.justifyCenterButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatJustifyLeftButton = @"Mail.justifyLeftButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatJustifyRightButton = @"Mail.justifyRightButton";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MAILSUPPORT_STUB_FN(fn) MAILSUPPORT_EXPORT void *fn(void) { return NULL; }
MAILSUPPORT_STUB_FN(MSUserNotificationsLog)
#undef MAILSUPPORT_STUB_FN

static inline void MailSupportForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MAILSUPPORT_FWD_CLASS(Cls) \
	MAILSUPPORT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailSupportForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailSupportForwardInvocation(self, inv); } \
	@end

MAILSUPPORT_FWD_CLASS(MSAttachmentInfo)
MAILSUPPORT_FWD_CLASS(MSComposeAnalytics)
MAILSUPPORT_FWD_CLASS(MSCustomProtocolURLSchemeHandler)
MAILSUPPORT_FWD_CLASS(MSInputContextHistory)
MAILSUPPORT_FWD_CLASS(MSMessageListItemSelection)
MAILSUPPORT_FWD_CLASS(MSRadarInteraction)
MAILSUPPORT_FWD_CLASS(MSRadarURLBuilder)
MAILSUPPORT_FWD_CLASS(MSRichLinkGenerator)
MAILSUPPORT_FWD_CLASS(MSSearchFeedbackProxy)
MAILSUPPORT_FWD_CLASS(MSSendLaterContext)
MAILSUPPORT_FWD_CLASS(MSSiriIntelligenceSettings)
MAILSUPPORT_FWD_CLASS(MSTriageAction)
MAILSUPPORT_FWD_CLASS(MSUserNotificationCenterAnalyticsLogger)
MAILSUPPORT_FWD_CLASS(MSWebKitWebViewConfigurationFactory)
MAILSUPPORT_FWD_CLASS(MSFlagChangeTriageAction)
MAILSUPPORT_FWD_CLASS(MSMoveTriageAction)
MAILSUPPORT_FWD_CLASS(MSRemoveFollowUpTriageAction)
MAILSUPPORT_FWD_CLASS(MSRestoreModelCategoryForAllMessagesTriageAction)
MAILSUPPORT_FWD_CLASS(MSSenderBlockingTriageAction)
MAILSUPPORT_FWD_CLASS(MSFlagTriageAction)
MAILSUPPORT_FWD_CLASS(MSJunkTriageAction)
MAILSUPPORT_FWD_CLASS(MSReadTriageAction)

#undef MAILSUPPORT_FWD_CLASS
