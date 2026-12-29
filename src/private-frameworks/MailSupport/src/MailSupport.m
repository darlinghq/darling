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
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatListPopUpButton = @"Mail.listPopUpButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatStrikethroughButton = @"Mail.strikethroughButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatTextBackgroundColorButton = @"Mail.textBackgroundColorButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatTextColorButton = @"Mail.textColorButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTextFormatUnderlineButton = @"Mail.underlineButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTimePickerClock = @"Mail.timePicker.clock";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTimePickerStepper = @"Mail.timePicker.stepper";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierToField = @"Mail.toField";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTryCategoriesOnboardingButton = @"Mail.categories.onboarding.button.tryCategories";
MAILSUPPORT_EXPORT NSString * const MSAccessibilityIdentifierTurnOffCategoriesOnboardingButton = @"Mail.categories.onboarding.button.turnOffCategories";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierAddAccountPanel = @"Mail.addAccountPanel";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierAddFavoritesPanel = @"Mail.addFavoritePanel";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierMessageViewerWindowFormat = @"Mail.messageViewer.window.%@";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierNewMailboxPanel = @"Mail.newMailboxPanel";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedAttachmentAlert = @"Mail.omittedAttachmentAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertAddRecipient = @"Mail.omittedAttachmentRecipientAlert.addRecipientButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertCancel = @"Mail.omittedAttachmentRecipientAlert.cancelButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertSendAnyway = @"Mail.omittedAttachmentRecipientAlert.sendAnywayButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedCCRecipientAlert = @"Mail.omittedCCRecipientAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierOmittedRecipientAlert = @"Mail.omittedRecipientAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierQuickReplyComposeWebView = @"Mail.conversationView.quickReplyView.composeWebView";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierQuickReplyPlaceholderLabel = @"Mail.conversationView.quickReplyView.placeholderLabel";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierQuickReplySendButton = @"Mail.conversationView.quickReplyView.sendButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierQuickReplyView = @"Mail.conversationView.quickReplyView";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlert = @"Mail.smimeAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertDigitallySignButton = @"Mail.smimeAlert.digitallySignButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertEncryptedAndUnsigned = @"Mail.smimeAlert.encryptedAndUnsigned";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertEncryptedWithSigningError = @"Mail.smimeAlert.encryptedWithSigningError";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertOKButton = @"Mail.smimeAlert.OKButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertRemoveDigitalSignatureButton = @"Mail.smimeAlert.removeDigitalSignatureButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptMessageButton = @"Mail.smimeAlert.encryptMessageButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptionButton = @"Mail.smimeAlert.removeEncryptionButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertSigned = @"Mail.smimeAlert.signed";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertSignedAndEncrypted = @"Mail.smimeAlert.signedAndEncrypted";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToError = @"Mail.smimeAlert.signedAndUnencryptedDueToError";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToNoValidCertificates = @"Mail.smimeAlert.signedAndUnencryptedDueToNoValidCertificates";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToError = @"Mail.smimeAlert.unencryptedDueToError";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToNoValidCertificates = @"Mail.smimeAlert.unencryptedDueToNoValidCertificates";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertUnsigned = @"Mail.smimeAlert.unsigned";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSMIMEAlertUnsignedAndUnencrypted = @"Mail.smimeAlert.unsignedAndUnencrypted";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSendLaterAlert = @"Mail.sendLaterAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSendLaterAlertOKButton = @"Mail.sendLaterAlert.OKButton";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSendMessageAlert = @"Mail.sendMessageAlert";
MAILSUPPORT_EXPORT NSString * const MSAccessibiltyIdentifierSmartMailboxPanel = @"Mail.smartMailboxPanel";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffBrowseMailboxKeyRemoteMailboxURL = @"remoteMailboxURL";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffBrowseMailboxKeySpecialMailboxType = @"specialMailboxType";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeAllInboxes = @"allInboxes";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeVIP = @"VIPMailbox";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffDisplayMessageKeyURL = @"messageURL";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffTypeBrowseMailbox = @"com.apple.mail.mailbox";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffTypeComposeWithStreams = @"com.apple.mail.compose";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffTypeDisplayMessage = @"com.apple.mail.message";
MAILSUPPORT_EXPORT NSString * const MSMailActivityHandoffTypeKey = @"mailActivityType";
MAILSUPPORT_EXPORT NSString * const MSMailReturnToSenderActivityType = @"com.apple.mail.message.returntosender";
MAILSUPPORT_EXPORT NSString * const MSSearchFeedbackSectionTitleInstantAnswers = @"Quick Answers";
MAILSUPPORT_EXPORT NSString * const MSSearchFeedbackSectionTitleMessages = @"Mail Found";
MAILSUPPORT_EXPORT NSString * const MSSearchFeedbackSectionTitlePriority = @"Important Mail";
MAILSUPPORT_EXPORT NSString * const MSSearchFeedbackSectionTitleSuggestions = @"Search Ideas";
MAILSUPPORT_EXPORT NSString * const MSSearchFeedbackSectionTitleTopHits = @"Best Results";
MAILSUPPORT_EXPORT NSString * const MSUserNotificationContentKeyAccountReference = @"com.apple.mail.accountReference";
MAILSUPPORT_EXPORT NSString * const MSUserNotificationContentKeyMessageReference = @"com.apple.mail.messageReference";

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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		MailSupportForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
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

@implementation MSWebKitWebViewConfigurationFactory (Configuration)
// Mail makes a WKWebView with the result, and WebKit raises for nil. A new object each time: WKWebView copies it, and Mail
// changes what it gets. The class is looked up by name so that programs without a web view need not load WebKit.
+ (WKWebViewConfiguration *)commonWebViewConfiguration
{
	return [[[NSClassFromString(@"WKWebViewConfiguration") alloc] init] autorelease];
}
@end

@protocol DarlingMSURLSchemeTask <NSObject>
- (void)didFailWithError:(NSError *)error;
@end

@implementation MSCustomProtocolURLSchemeHandler (SchemeHandler)
+ (instancetype)sharedHandler
{
	return DarlingStubSharedObject(self);
}
- (void)webView:(WKWebView *)webView startURLSchemeTask:(id)urlSchemeTask
{
	(void)webView;
	if ([urlSchemeTask respondsToSelector:@selector(didFailWithError:)]) {
		[(id<DarlingMSURLSchemeTask>)urlSchemeTask didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorUnsupportedURL userInfo:nil]];
	}
}
- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id)urlSchemeTask
{
	(void)webView;
	(void)urlSchemeTask;
}
@end

@implementation MSRichLinkGenerator (Generator)
+ (instancetype)linkGenerator
{
	return DarlingStubSharedObject(self);
}
@end

@implementation MSUserNotificationCenterAnalyticsLogger (Analytics)
- (instancetype)initWithCoreAnalyticsCollector:(id)collector
{
	if ((self = [super init])) {
		@synchronized (self) {
			objc_setAssociatedObject(self, @selector(coreAnalyticsCollector), collector, OBJC_ASSOCIATION_RETAIN);
		}
	}
	return self;
}
- (id)coreAnalyticsCollector
{
	id collector = nil;
	@autoreleasepool {
		@synchronized (self) {
			collector = [objc_getAssociatedObject(self, @selector(coreAnalyticsCollector)) retain];
		}
	}
	return [collector autorelease];
}
- (void)setGeneratedSummarySupported:(BOOL)supported
{
	@autoreleasepool {
		@synchronized (self) {
			objc_setAssociatedObject(self, @selector(isGeneratedSummarySupported), [NSNumber numberWithBool:supported], OBJC_ASSOCIATION_RETAIN);
		}
	}
}
- (BOOL)isGeneratedSummarySupported
{
	BOOL supported = NO;
	@autoreleasepool {
		@synchronized (self) {
			supported = [objc_getAssociatedObject(self, @selector(isGeneratedSummarySupported)) boolValue];
		}
	}
	return supported;
}
@end
