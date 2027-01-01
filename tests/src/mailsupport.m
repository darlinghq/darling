// CFLAGS: -Isrc/private-frameworks/MailSupport/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework MailSupport -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MailSupport.framework (MRC). */

#if !defined(__LP64__)
#error "mailsupport.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MailSupport/MailSupport.h>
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
#error "mailsupport.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/MailSupport.framework/Versions/A/MailSupport";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_MSAccessibilityIdentifierBCCField", "_MSAccessibilityIdentifierCCField", "_MSAccessibilityIdentifierDatePickerCalendar",
	"_MSAccessibilityIdentifierDatePickerStepper", "_MSAccessibilityIdentifierInstantAnswersFlightArrivalAirport",
	"_MSAccessibilityIdentifierInstantAnswersFlightArrivalTime", "_MSAccessibilityIdentifierInstantAnswersFlightArrowImage",
	"_MSAccessibilityIdentifierInstantAnswersFlightCell", "_MSAccessibilityIdentifierInstantAnswersFlightDepartureAirport",
	"_MSAccessibilityIdentifierInstantAnswersFlightDepartureDate", "_MSAccessibilityIdentifierInstantAnswersFlightDepartureTime",
	"_MSAccessibilityIdentifierInstantAnswersFlightImageIcon", "_MSAccessibilityIdentifierInstantAnswersFlightOpenLinkButton",
	"_MSAccessibilityIdentifierInstantAnswersHotelCell", "_MSAccessibilityIdentifierInstantAnswersHotelCheckInDate",
	"_MSAccessibilityIdentifierInstantAnswersHotelCityName", "_MSAccessibilityIdentifierInstantAnswersHotelImageIcon",
	"_MSAccessibilityIdentifierInstantAnswersHotelName", "_MSAccessibilityIdentifierInstantAnswersHotelOpenMapsButton",
	"_MSAccessibilityIdentifierInstantAnswersViewMessageButton", "_MSAccessibilityIdentifierMailMessageCellViewAddressLabel",
	"_MSAccessibilityIdentifierMailMessageCellViewAttachment", "_MSAccessibilityIdentifierMailMessageCellViewBlockedSender",
	"_MSAccessibilityIdentifierMailMessageCellViewDateLabel", "_MSAccessibilityIdentifierMailMessageCellViewDateSentLabel",
	"_MSAccessibilityIdentifierMailMessageCellViewDisclosureButton", "_MSAccessibilityIdentifierMailMessageCellViewFlagged",
	"_MSAccessibilityIdentifierMailMessageCellViewFollowUpStatus", "_MSAccessibilityIdentifierMailMessageCellViewMailboxLocation",
	"_MSAccessibilityIdentifierMailMessageCellViewMute", "_MSAccessibilityIdentifierMailMessageCellViewPriority",
	"_MSAccessibilityIdentifierMailMessageCellViewReceiverLabel", "_MSAccessibilityIdentifierMailMessageCellViewRemindMeDate",
	"_MSAccessibilityIdentifierMailMessageCellViewReplyButton", "_MSAccessibilityIdentifierMailMessageCellViewSendLaterDate",
	"_MSAccessibilityIdentifierMailMessageCellViewSize", "_MSAccessibilityIdentifierMailMessageCellViewSubjectLabel",
	"_MSAccessibilityIdentifierMailMessageCellViewUnread", "_MSAccessibilityIdentifierMailMessageCellViewVIP", "_MSAccessibilityIdentifierMailMessageList",
	"_MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenu", "_MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenuMailboxMenuItem",
	"_MSAccessibilityIdentifierMailSearchSuggestionTokenFormat", "_MSAccessibilityIdentifierMailSearchSuggestions",
	"_MSAccessibilityIdentifierMailSearchSuggestionsCell", "_MSAccessibilityIdentifierMailSearchSuggestionsCellContactImage",
	"_MSAccessibilityIdentifierMailSearchSuggestionsCellDocumentImage", "_MSAccessibilityIdentifierMailSearchSuggestionsCellLinkImage",
	"_MSAccessibilityIdentifierMailSearchSuggestionsCellListRowImage", "_MSAccessibilityIdentifierMailSearchSuggestionsCellLocationImage",
	"_MSAccessibilityIdentifierRemindMeTimeSelectionMenu", "_MSAccessibilityIdentifierReplyToField", "_MSAccessibilityIdentifierSubjectField",
	"_MSAccessibilityIdentifierTextFormatBoldButton", "_MSAccessibilityIdentifierTextFormatFontButton",
	"_MSAccessibilityIdentifierTextFormatFontSizeButton", "_MSAccessibilityIdentifierTextFormatIndentPopUpButton",
	"_MSAccessibilityIdentifierTextFormatItalicButton", "_MSAccessibilityIdentifierTextFormatJustifyCenterButton",
	"_MSAccessibilityIdentifierTextFormatJustifyLeftButton", "_MSAccessibilityIdentifierTextFormatJustifyRightButton",
	"_MSAccessibilityIdentifierTextFormatListPopUpButton", "_MSAccessibilityIdentifierTextFormatStrikethroughButton",
	"_MSAccessibilityIdentifierTextFormatTextBackgroundColorButton", "_MSAccessibilityIdentifierTextFormatTextColorButton",
	"_MSAccessibilityIdentifierTextFormatUnderlineButton", "_MSAccessibilityIdentifierTimePickerClock", "_MSAccessibilityIdentifierTimePickerStepper",
	"_MSAccessibilityIdentifierToField", "_MSAccessibilityIdentifierTryCategoriesOnboardingButton",
	"_MSAccessibilityIdentifierTurnOffCategoriesOnboardingButton", "_MSAccessibiltyIdentifierAddAccountPanel",
	"_MSAccessibiltyIdentifierAddFavoritesPanel", "_MSAccessibiltyIdentifierMessageViewerWindowFormat", "_MSAccessibiltyIdentifierNewMailboxPanel",
	"_MSAccessibiltyIdentifierOmittedAttachmentAlert", "_MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertAddRecipient",
	"_MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertCancel", "_MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertSendAnyway",
	"_MSAccessibiltyIdentifierOmittedCCRecipientAlert", "_MSAccessibiltyIdentifierOmittedRecipientAlert",
	"_MSAccessibiltyIdentifierQuickReplyComposeWebView", "_MSAccessibiltyIdentifierQuickReplyPlaceholderLabel",
	"_MSAccessibiltyIdentifierQuickReplySendButton", "_MSAccessibiltyIdentifierQuickReplyView", "_MSAccessibiltyIdentifierSMIMEAlert",
	"_MSAccessibiltyIdentifierSMIMEAlertDigitallySignButton", "_MSAccessibiltyIdentifierSMIMEAlertEncryptedAndUnsigned",
	"_MSAccessibiltyIdentifierSMIMEAlertEncryptedWithSigningError", "_MSAccessibiltyIdentifierSMIMEAlertOKButton",
	"_MSAccessibiltyIdentifierSMIMEAlertRemoveDigitalSignatureButton", "_MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptMessageButton",
	"_MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptionButton", "_MSAccessibiltyIdentifierSMIMEAlertSigned",
	"_MSAccessibiltyIdentifierSMIMEAlertSignedAndEncrypted", "_MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToError",
	"_MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToNoValidCertificates", "_MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToError",
	"_MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToNoValidCertificates", "_MSAccessibiltyIdentifierSMIMEAlertUnsigned",
	"_MSAccessibiltyIdentifierSMIMEAlertUnsignedAndUnencrypted", "_MSAccessibiltyIdentifierSendLaterAlert",
	"_MSAccessibiltyIdentifierSendLaterAlertOKButton", "_MSAccessibiltyIdentifierSendMessageAlert", "_MSAccessibiltyIdentifierSmartMailboxPanel",
	"_MSMailActivityHandoffBrowseMailboxKeyRemoteMailboxURL", "_MSMailActivityHandoffBrowseMailboxKeySpecialMailboxType",
	"_MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeAllInboxes", "_MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeVIP",
	"_MSMailActivityHandoffDisplayMessageKeyURL", "_MSMailActivityHandoffTypeBrowseMailbox", "_MSMailActivityHandoffTypeComposeWithStreams",
	"_MSMailActivityHandoffTypeDisplayMessage", "_MSMailActivityHandoffTypeKey", "_MSMailReturnToSenderActivityType",
	"_MSSearchFeedbackSectionTitleInstantAnswers", "_MSSearchFeedbackSectionTitleMessages", "_MSSearchFeedbackSectionTitlePriority",
	"_MSSearchFeedbackSectionTitleSuggestions", "_MSSearchFeedbackSectionTitleTopHits", "_MSUserNotificationContentKeyAccountReference",
	"_MSUserNotificationContentKeyMessageReference", "_MSUserNotificationsLog", "_OBJC_CLASS_$_MSAttachmentInfo", "_OBJC_CLASS_$_MSComposeAnalytics",
	"_OBJC_CLASS_$_MSCustomProtocolURLSchemeHandler", "_OBJC_CLASS_$_MSFlagChangeTriageAction", "_OBJC_CLASS_$_MSFlagTriageAction",
	"_OBJC_CLASS_$_MSInputContextHistory", "_OBJC_CLASS_$_MSJunkTriageAction", "_OBJC_CLASS_$_MSMessageListItemSelection",
	"_OBJC_CLASS_$_MSMoveTriageAction", "_OBJC_CLASS_$_MSRadarInteraction", "_OBJC_CLASS_$_MSRadarURLBuilder", "_OBJC_CLASS_$_MSReadTriageAction",
	"_OBJC_CLASS_$_MSRemoveFollowUpTriageAction", "_OBJC_CLASS_$_MSRestoreModelCategoryForAllMessagesTriageAction", "_OBJC_CLASS_$_MSRichLinkGenerator",
	"_OBJC_CLASS_$_MSSearchFeedbackProxy", "_OBJC_CLASS_$_MSSendLaterContext", "_OBJC_CLASS_$_MSSenderBlockingTriageAction",
	"_OBJC_CLASS_$_MSSiriIntelligenceSettings", "_OBJC_CLASS_$_MSTriageAction", "_OBJC_CLASS_$_MSUserNotificationCenterAnalyticsLogger",
	"_OBJC_CLASS_$_MSWebKitWebViewConfigurationFactory", "_OBJC_METACLASS_$_MSAttachmentInfo", "_OBJC_METACLASS_$_MSComposeAnalytics",
	"_OBJC_METACLASS_$_MSCustomProtocolURLSchemeHandler", "_OBJC_METACLASS_$_MSFlagChangeTriageAction", "_OBJC_METACLASS_$_MSFlagTriageAction",
	"_OBJC_METACLASS_$_MSInputContextHistory", "_OBJC_METACLASS_$_MSJunkTriageAction", "_OBJC_METACLASS_$_MSMessageListItemSelection",
	"_OBJC_METACLASS_$_MSMoveTriageAction", "_OBJC_METACLASS_$_MSRadarInteraction", "_OBJC_METACLASS_$_MSRadarURLBuilder",
	"_OBJC_METACLASS_$_MSReadTriageAction", "_OBJC_METACLASS_$_MSRemoveFollowUpTriageAction",
	"_OBJC_METACLASS_$_MSRestoreModelCategoryForAllMessagesTriageAction", "_OBJC_METACLASS_$_MSRichLinkGenerator",
	"_OBJC_METACLASS_$_MSSearchFeedbackProxy", "_OBJC_METACLASS_$_MSSendLaterContext", "_OBJC_METACLASS_$_MSSenderBlockingTriageAction",
	"_OBJC_METACLASS_$_MSSiriIntelligenceSettings", "_OBJC_METACLASS_$_MSTriageAction", "_OBJC_METACLASS_$_MSUserNotificationCenterAnalyticsLogger",
	"_OBJC_METACLASS_$_MSWebKitWebViewConfigurationFactory",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"MSAccessibilityIdentifierBCCField", "Mail.bccField"}, {"MSAccessibilityIdentifierCCField", "Mail.ccField"},
	{"MSAccessibilityIdentifierDatePickerCalendar", "Mail.datePicker.calendar"}, {"MSAccessibilityIdentifierDatePickerStepper", "Mail.datePicker.stepper"},
	{"MSAccessibilityIdentifierInstantAnswersFlightArrivalAirport", "Mail.instantAnswer.flight.arrivalAirport"},
	{"MSAccessibilityIdentifierInstantAnswersFlightArrivalTime", "Mail.instantAnswer.flight.arrivalTime"},
	{"MSAccessibilityIdentifierInstantAnswersFlightArrowImage", "Mail.instantAnswer.flight.arrowImage"},
	{"MSAccessibilityIdentifierInstantAnswersFlightCell", "Mail.instantAnswer.flight.cell"},
	{"MSAccessibilityIdentifierInstantAnswersFlightDepartureAirport", "Mail.instantAnswer.flight.departureAirport"},
	{"MSAccessibilityIdentifierInstantAnswersFlightDepartureDate", "Mail.instantAnswer.flight.departureDate"},
	{"MSAccessibilityIdentifierInstantAnswersFlightDepartureTime", "Mail.instantAnswer.flight.departureTime"},
	{"MSAccessibilityIdentifierInstantAnswersFlightImageIcon", "Mail.instantAnswer.flight.imageIcon"},
	{"MSAccessibilityIdentifierInstantAnswersFlightOpenLinkButton", "Mail.instantAnswer.flight.openLinkButton"},
	{"MSAccessibilityIdentifierInstantAnswersHotelCell", "Mail.instantAnswer.hotel.cell"},
	{"MSAccessibilityIdentifierInstantAnswersHotelCheckInDate", "Mail.instantAnswer.hotel.checkInDate"},
	{"MSAccessibilityIdentifierInstantAnswersHotelCityName", "Mail.instantAnswer.hotel.cityName"},
	{"MSAccessibilityIdentifierInstantAnswersHotelImageIcon", "Mail.instantAnswer.hotel.imageIcon"},
	{"MSAccessibilityIdentifierInstantAnswersHotelName", "Mail.instantAnswer.hotel.name"},
	{"MSAccessibilityIdentifierInstantAnswersHotelOpenMapsButton", "Mail.instantAnswer.hotel.openMapsButton"},
	{"MSAccessibilityIdentifierInstantAnswersViewMessageButton", "Mail.instantAnswer.viewMessageButton"},
	{"MSAccessibilityIdentifierMailMessageCellViewAddressLabel", "Mail.messageList.cell.view.addressLabel"},
	{"MSAccessibilityIdentifierMailMessageCellViewAttachment", "Mail.messageList.cell.view.attachment"},
	{"MSAccessibilityIdentifierMailMessageCellViewBlockedSender", "Mail.messageList.cell.view.blockedSender"},
	{"MSAccessibilityIdentifierMailMessageCellViewDateLabel", "Mail.messageList.cell.view.dateLabel"},
	{"MSAccessibilityIdentifierMailMessageCellViewDateSentLabel", "Mail.messageList.cell.view.dateSentLabel"},
	{"MSAccessibilityIdentifierMailMessageCellViewDisclosureButton", "Mail.messageList.cell.view.disclosureButton"},
	{"MSAccessibilityIdentifierMailMessageCellViewFlagged", "Mail.messageList.cell.view.flagged"},
	{"MSAccessibilityIdentifierMailMessageCellViewFollowUpStatus", "Mail.messageList.cell.view.followUpStatus"},
	{"MSAccessibilityIdentifierMailMessageCellViewMailboxLocation", "Mail.messageList.cell.view.mailboxLocation"},
	{"MSAccessibilityIdentifierMailMessageCellViewMute", "Mail.messageList.cell.view.mute"},
	{"MSAccessibilityIdentifierMailMessageCellViewPriority", "Mail.messageList.cell.view.priority"},
	{"MSAccessibilityIdentifierMailMessageCellViewReceiverLabel", "Mail.messageList.cell.view.receiverLabel"},
	{"MSAccessibilityIdentifierMailMessageCellViewRemindMeDate", "Mail.messageList.cell.view.remindMeDate"},
	{"MSAccessibilityIdentifierMailMessageCellViewReplyButton", "Mail.messageList.cell.view.replyButton"},
	{"MSAccessibilityIdentifierMailMessageCellViewSendLaterDate", "Mail.messageList.cell.view.sendLaterDate"},
	{"MSAccessibilityIdentifierMailMessageCellViewSize", "Mail.messageList.cell.view.size"},
	{"MSAccessibilityIdentifierMailMessageCellViewSubjectLabel", "Mail.messageList.cell.view.subjectLabel"},
	{"MSAccessibilityIdentifierMailMessageCellViewUnread", "Mail.messageList.cell.view.unread"},
	{"MSAccessibilityIdentifierMailMessageCellViewVIP", "Mail.messageList.cell.view.VIP"},
	{"MSAccessibilityIdentifierMailMessageList", "Mail.messageList"},
	{"MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenu", "Mail.messageView.mailboxesChooserMenu"},
	{"MSAccessibilityIdentifierMailMessageViewMailboxesChooserMenuMailboxMenuItem", "Mail.messageView.mailboxesChooserMenu.mailboxMenuItem"},
	{"MSAccessibilityIdentifierMailSearchSuggestionTokenFormat", "Mail.searchSuggestions.cell.%@"},
	{"MSAccessibilityIdentifierMailSearchSuggestions", "Mail.searchSuggestions"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCell", "Mail.searchSuggestions.cell"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCellContactImage", "Mail.searchSuggestions.cell.contactImage"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCellDocumentImage", "Mail.searchSuggestions.cell.documentImage"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCellLinkImage", "Mail.searchSuggestions.cell.linkImage"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCellListRowImage", "Mail.searchSuggestions.cell.listRowImage"},
	{"MSAccessibilityIdentifierMailSearchSuggestionsCellLocationImage", "Mail.searchSuggestions.cell.locationImage"},
	{"MSAccessibilityIdentifierRemindMeTimeSelectionMenu", "Mail.remindMe.timePickerMenu"}, {"MSAccessibilityIdentifierReplyToField", "Mail.replyToField"},
	{"MSAccessibilityIdentifierSubjectField", "Mail.subjectField"}, {"MSAccessibilityIdentifierTextFormatBoldButton", "Mail.boldButton"},
	{"MSAccessibilityIdentifierTextFormatFontButton", "Mail.fontButton"}, {"MSAccessibilityIdentifierTextFormatFontSizeButton", "Mail.fontSizeButton"},
	{"MSAccessibilityIdentifierTextFormatIndentPopUpButton", "Mail.indentPopUpButton"},
	{"MSAccessibilityIdentifierTextFormatItalicButton", "Mail.italicButton"},
	{"MSAccessibilityIdentifierTextFormatJustifyCenterButton", "Mail.justifyCenterButton"},
	{"MSAccessibilityIdentifierTextFormatJustifyLeftButton", "Mail.justifyLeftButton"},
	{"MSAccessibilityIdentifierTextFormatJustifyRightButton", "Mail.justifyRightButton"},
	{"MSAccessibilityIdentifierTextFormatListPopUpButton", "Mail.listPopUpButton"},
	{"MSAccessibilityIdentifierTextFormatStrikethroughButton", "Mail.strikethroughButton"},
	{"MSAccessibilityIdentifierTextFormatTextBackgroundColorButton", "Mail.textBackgroundColorButton"},
	{"MSAccessibilityIdentifierTextFormatTextColorButton", "Mail.textColorButton"},
	{"MSAccessibilityIdentifierTextFormatUnderlineButton", "Mail.underlineButton"}, {"MSAccessibilityIdentifierTimePickerClock", "Mail.timePicker.clock"},
	{"MSAccessibilityIdentifierTimePickerStepper", "Mail.timePicker.stepper"}, {"MSAccessibilityIdentifierToField", "Mail.toField"},
	{"MSAccessibilityIdentifierTryCategoriesOnboardingButton", "Mail.categories.onboarding.button.tryCategories"},
	{"MSAccessibilityIdentifierTurnOffCategoriesOnboardingButton", "Mail.categories.onboarding.button.turnOffCategories"},
	{"MSAccessibiltyIdentifierAddAccountPanel", "Mail.addAccountPanel"}, {"MSAccessibiltyIdentifierAddFavoritesPanel", "Mail.addFavoritePanel"},
	{"MSAccessibiltyIdentifierMessageViewerWindowFormat", "Mail.messageViewer.window.%@"},
	{"MSAccessibiltyIdentifierNewMailboxPanel", "Mail.newMailboxPanel"}, {"MSAccessibiltyIdentifierOmittedAttachmentAlert", "Mail.omittedAttachmentAlert"},
	{"MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertAddRecipient", "Mail.omittedAttachmentRecipientAlert.addRecipientButton"},
	{"MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertCancel", "Mail.omittedAttachmentRecipientAlert.cancelButton"},
	{"MSAccessibiltyIdentifierOmittedAttachmentRecipientAlertSendAnyway", "Mail.omittedAttachmentRecipientAlert.sendAnywayButton"},
	{"MSAccessibiltyIdentifierOmittedCCRecipientAlert", "Mail.omittedCCRecipientAlert"},
	{"MSAccessibiltyIdentifierOmittedRecipientAlert", "Mail.omittedRecipientAlert"},
	{"MSAccessibiltyIdentifierQuickReplyComposeWebView", "Mail.conversationView.quickReplyView.composeWebView"},
	{"MSAccessibiltyIdentifierQuickReplyPlaceholderLabel", "Mail.conversationView.quickReplyView.placeholderLabel"},
	{"MSAccessibiltyIdentifierQuickReplySendButton", "Mail.conversationView.quickReplyView.sendButton"},
	{"MSAccessibiltyIdentifierQuickReplyView", "Mail.conversationView.quickReplyView"}, {"MSAccessibiltyIdentifierSMIMEAlert", "Mail.smimeAlert"},
	{"MSAccessibiltyIdentifierSMIMEAlertDigitallySignButton", "Mail.smimeAlert.digitallySignButton"},
	{"MSAccessibiltyIdentifierSMIMEAlertEncryptedAndUnsigned", "Mail.smimeAlert.encryptedAndUnsigned"},
	{"MSAccessibiltyIdentifierSMIMEAlertEncryptedWithSigningError", "Mail.smimeAlert.encryptedWithSigningError"},
	{"MSAccessibiltyIdentifierSMIMEAlertOKButton", "Mail.smimeAlert.OKButton"},
	{"MSAccessibiltyIdentifierSMIMEAlertRemoveDigitalSignatureButton", "Mail.smimeAlert.removeDigitalSignatureButton"},
	{"MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptMessageButton", "Mail.smimeAlert.encryptMessageButton"},
	{"MSAccessibiltyIdentifierSMIMEAlertRemoveEncryptionButton", "Mail.smimeAlert.removeEncryptionButton"},
	{"MSAccessibiltyIdentifierSMIMEAlertSigned", "Mail.smimeAlert.signed"},
	{"MSAccessibiltyIdentifierSMIMEAlertSignedAndEncrypted", "Mail.smimeAlert.signedAndEncrypted"},
	{"MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToError", "Mail.smimeAlert.signedAndUnencryptedDueToError"},
	{"MSAccessibiltyIdentifierSMIMEAlertSignedAndUnencryptedDueToNoValidCertificates", "Mail.smimeAlert.signedAndUnencryptedDueToNoValidCertificates"},
	{"MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToError", "Mail.smimeAlert.unencryptedDueToError"},
	{"MSAccessibiltyIdentifierSMIMEAlertUnencryptedDueToNoValidCertificates", "Mail.smimeAlert.unencryptedDueToNoValidCertificates"},
	{"MSAccessibiltyIdentifierSMIMEAlertUnsigned", "Mail.smimeAlert.unsigned"},
	{"MSAccessibiltyIdentifierSMIMEAlertUnsignedAndUnencrypted", "Mail.smimeAlert.unsignedAndUnencrypted"},
	{"MSAccessibiltyIdentifierSendLaterAlert", "Mail.sendLaterAlert"}, {"MSAccessibiltyIdentifierSendLaterAlertOKButton", "Mail.sendLaterAlert.OKButton"},
	{"MSAccessibiltyIdentifierSendMessageAlert", "Mail.sendMessageAlert"}, {"MSAccessibiltyIdentifierSmartMailboxPanel", "Mail.smartMailboxPanel"},
	{"MSMailActivityHandoffBrowseMailboxKeyRemoteMailboxURL", "remoteMailboxURL"},
	{"MSMailActivityHandoffBrowseMailboxKeySpecialMailboxType", "specialMailboxType"},
	{"MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeAllInboxes", "allInboxes"},
	{"MSMailActivityHandoffBrowseMailboxSpecialMailboxTypeVIP", "VIPMailbox"}, {"MSMailActivityHandoffDisplayMessageKeyURL", "messageURL"},
	{"MSMailActivityHandoffTypeBrowseMailbox", "com.apple.mail.mailbox"}, {"MSMailActivityHandoffTypeComposeWithStreams", "com.apple.mail.compose"},
	{"MSMailActivityHandoffTypeDisplayMessage", "com.apple.mail.message"}, {"MSMailActivityHandoffTypeKey", "mailActivityType"},
	{"MSMailReturnToSenderActivityType", "com.apple.mail.message.returntosender"}, {"MSSearchFeedbackSectionTitleInstantAnswers", "Quick Answers"},
	{"MSSearchFeedbackSectionTitleMessages", "Mail Found"}, {"MSSearchFeedbackSectionTitlePriority", "Important Mail"},
	{"MSSearchFeedbackSectionTitleSuggestions", "Search Ideas"}, {"MSSearchFeedbackSectionTitleTopHits", "Best Results"},
	{"MSUserNotificationContentKeyAccountReference", "com.apple.mail.accountReference"},
	{"MSUserNotificationContentKeyMessageReference", "com.apple.mail.messageReference"},
};

static const char *const kFunctions[] = {
	"MSUserNotificationsLog",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 22,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
/* The Swift names, sorted by strcmp; present when the framework is built with Swift. */
static const char *const kSwiftNames[] = {
	"_$s11MailSupport0A11FeatureFlagO10quickReplyyA2CmFWC",
	"_$s11MailSupport0A11FeatureFlagO22dropToChangeCategoriesyA2CmFWC",
	"_$s11MailSupport0A11FeatureFlagO2eeoiySbAC_ACtFZ",
	"_$s11MailSupport0A11FeatureFlagO4hash4intoys6HasherVz_tF",
	"_$s11MailSupport0A11FeatureFlagO9hashValueSivg",
	"_$s11MailSupport0A11FeatureFlagO9hashValueSivpMV",
	"_$s11MailSupport0A11FeatureFlagO9isEnabledSbvg",
	"_$s11MailSupport0A11FeatureFlagO9isEnabledSbvpMV",
	"_$s11MailSupport0A11FeatureFlagOMa",
	"_$s11MailSupport0A11FeatureFlagOMn",
	"_$s11MailSupport0A11FeatureFlagON",
	"_$s11MailSupport0A11FeatureFlagOSHAAMc",
	"_$s11MailSupport0A11FeatureFlagOSQAAMc",
};
enum { kSwiftCount = (int)(sizeof(kSwiftNames) / sizeof(kSwiftNames[0])) };
static uint32_t swift_n; // 1 when the framework links libswiftCore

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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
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
			else if (strcmp(nm, "/usr/lib/swift/libswiftCore.dylib") == 0) ++swift_n;
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || swift_n > 1 || sym_n != 1 || dysym_n != 1 || nextdef != (uint32_t)(kExpectedCount + (swift_n ? kSwiftCount : 0)) || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1], *swift[kSwiftCount + 1]; int count = 0, swiftCount = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (swift_n && strncmp(nm, "_$s", 3) == 0) {
			if (swiftCount < kSwiftCount + 1) swift[swiftCount] = nm;
			++swiftCount;
			continue;
		}
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (swiftCount != (swift_n ? kSwiftCount : 0)) { fprintf(stderr, "FAIL Swift export count=%d\n", swiftCount); return f + 1; }
	qsort(swift, (size_t)swiftCount, sizeof(swift[0]), cmp_strp);
	for (int i = 0; i < swiftCount; ++i)
		if (strcmp(swift[i], kSwiftNames[i]) != 0) { fprintf(stderr, "FAIL Swift exp[%d]=%s\n", i, swift[i]); ++f; }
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
	{"MSFlagChangeTriageAction", "MSTriageAction"},
	{"MSFlagTriageAction", "MSFlagChangeTriageAction"},
	{"MSJunkTriageAction", "MSMoveTriageAction"},
	{"MSMoveTriageAction", "MSTriageAction"},
	{"MSReadTriageAction", "MSFlagChangeTriageAction"},
	{"MSRemoveFollowUpTriageAction", "MSTriageAction"},
	{"MSRestoreModelCategoryForAllMessagesTriageAction", "MSTriageAction"},
	{"MSSenderBlockingTriageAction", "MSTriageAction"},
};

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
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"msupPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"msupPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"msupPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"msupPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"msupClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"msupClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"msupClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"msupClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

@interface MockMSURLSchemeTask : NSObject {
	NSError *_failedError;
	int _failCount;
}
- (void)didFailWithError:(NSError *)error;
- (NSError *)failedError;
- (int)failCount;
@end
@implementation MockMSURLSchemeTask
- (void)didFailWithError:(NSError *)error
{
	++_failCount;
	[_failedError release];
	_failedError = [error retain];
}
- (NSError *)failedError { return _failedError; }
- (int)failCount { return _failCount; }
- (void)dealloc
{
	[_failedError release];
	[super dealloc];
}
@end

@interface MockMSCollector : NSObject {
	int *_deallocCount;
}
- (instancetype)initWithDeallocCount:(int *)count;
@end
@implementation MockMSCollector
- (instancetype)initWithDeallocCount:(int *)count
{
	if ((self = [super init])) _deallocCount = count;
	return self;
}
- (void)dealloc
{
	if (_deallocCount) ++(*_deallocCount);
	[super dealloc];
}
@end

static int check_compose_helpers(void)
{
	int f = 0;
	if (![MSCustomProtocolURLSchemeHandler respondsToSelector:@selector(sharedHandler)] ||
	    ![MSCustomProtocolURLSchemeHandler instancesRespondToSelector:@selector(webView:startURLSchemeTask:)] ||
	    ![MSCustomProtocolURLSchemeHandler instancesRespondToSelector:@selector(webView:stopURLSchemeTask:)] ||
	    ![MSRichLinkGenerator respondsToSelector:@selector(linkGenerator)] ||
	    ![MSUserNotificationCenterAnalyticsLogger instancesRespondToSelector:@selector(initWithCoreAnalyticsCollector:)] ||
	    ![MSUserNotificationCenterAnalyticsLogger instancesRespondToSelector:@selector(coreAnalyticsCollector)] ||
	    ![MSUserNotificationCenterAnalyticsLogger instancesRespondToSelector:@selector(setGeneratedSummarySupported:)] ||
	    ![MSUserNotificationCenterAnalyticsLogger instancesRespondToSelector:@selector(isGeneratedSummarySupported)]) {
		fprintf(stderr, "FAIL MailSupport compose selectors missing\n");
		return 1;
	}

	MSCustomProtocolURLSchemeHandler *h1 = nil, *h2 = nil;
	@autoreleasepool {
		h1 = [MSCustomProtocolURLSchemeHandler sharedHandler];
		h2 = [MSCustomProtocolURLSchemeHandler sharedHandler];
	}
	if (!h1 || h1 != h2 || ![h1 isKindOfClass:[MSCustomProtocolURLSchemeHandler class]]) {
		fprintf(stderr, "FAIL MSCustomProtocolURLSchemeHandler sharedHandler\n"); ++f;
	}
	MockMSURLSchemeTask *task = [MockMSURLSchemeTask new];
	[h1 webView:nil startURLSchemeTask:task];
	if ([task failCount] != 1 || ![[[task failedError] domain] isEqualToString:NSURLErrorDomain] ||
	    [[task failedError] code] != NSURLErrorUnsupportedURL) {
		fprintf(stderr, "FAIL startURLSchemeTask error\n"); ++f;
	}
	[h1 webView:nil startURLSchemeTask:nil];
	[h1 webView:nil startURLSchemeTask:[[NSObject new] autorelease]];
	[h1 webView:nil stopURLSchemeTask:task];
	[h1 webView:nil stopURLSchemeTask:nil];
	if ([task failCount] != 1) {
		fprintf(stderr, "FAIL stopURLSchemeTask mutated task\n"); ++f;
	}
	[task release];

	MSRichLinkGenerator *g1 = nil, *g2 = nil;
	@autoreleasepool {
		g1 = [MSRichLinkGenerator linkGenerator];
		g2 = [MSRichLinkGenerator linkGenerator];
	}
	if (!g1 || g1 != g2 || ![g1 isKindOfClass:[MSRichLinkGenerator class]]) {
		fprintf(stderr, "FAIL MSRichLinkGenerator linkGenerator\n"); ++f;
	}

	int collectorDealloc = 0;
	@autoreleasepool {
		MockMSCollector *collector = [[MockMSCollector alloc] initWithDeallocCount:&collectorDealloc];
		MSUserNotificationCenterAnalyticsLogger *logger = [[MSUserNotificationCenterAnalyticsLogger alloc] initWithCoreAnalyticsCollector:collector];
		[collector release];
		if (!logger || ![logger isKindOfClass:[MSUserNotificationCenterAnalyticsLogger class]]) {
			fprintf(stderr, "FAIL initWithCoreAnalyticsCollector:\n"); ++f;
		}
		if ([logger coreAnalyticsCollector] != collector || collectorDealloc != 0) {
			fprintf(stderr, "FAIL collector retention\n"); ++f;
		}
		if ([logger isGeneratedSummarySupported]) {
			fprintf(stderr, "FAIL default generatedSummarySupported\n"); ++f;
		}
		[logger setGeneratedSummarySupported:YES];
		if (![logger isGeneratedSummarySupported]) {
			fprintf(stderr, "FAIL setGeneratedSummarySupported:YES\n"); ++f;
		}
		[logger setGeneratedSummarySupported:NO];
		if ([logger isGeneratedSummarySupported]) {
			fprintf(stderr, "FAIL setGeneratedSummarySupported:NO\n"); ++f;
		}
		[logger release];
		if (collectorDealloc != 0) {
			fprintf(stderr, "FAIL coreAnalyticsCollector not autoreleased across logger release\n"); ++f;
		}
	}
	if (collectorDealloc != 1) {
		fprintf(stderr, "FAIL collector leaked on logger release: %d\n", collectorDealloc); ++f;
	}

	MSUserNotificationCenterAnalyticsLogger *nilLogger = [[MSUserNotificationCenterAnalyticsLogger alloc] initWithCoreAnalyticsCollector:nil];
	if (!nilLogger || [nilLogger coreAnalyticsCollector] != nil || [nilLogger isGeneratedSummarySupported]) {
		fprintf(stderr, "FAIL initWithCoreAnalyticsCollector:nil\n"); ++f;
	}
	[nilLogger release];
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
		id made = [NSClassFromString(@"MSUserNotificationCenterAnalyticsLogger") alloc];
		if ([made performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil] != made || [made performSelector:NSSelectorFromString(@"initialDarlingTest")]) { fprintf(stderr, "FAIL unknown initializer\n"); ++f; }
		[made release];
		if (NSClassFromString(@"WKWebViewConfiguration") != Nil ||
		    ![MSWebKitWebViewConfigurationFactory respondsToSelector:@selector(commonWebViewConfiguration)] ||
		    [MSWebKitWebViewConfigurationFactory commonWebViewConfiguration] != nil ||
		    NSClassFromString(@"WKWebViewConfiguration") != Nil) {
			fprintf(stderr, "FAIL commonWebViewConfiguration without WebKit\n"); ++f;
		}
		f += check_compose_helpers();
		if (NSClassFromString(@"WKWebViewConfiguration") != Nil) {
			fprintf(stderr, "FAIL compose helpers loaded WebKit\n"); ++f;
		}
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; swift_n && i < kSwiftCount; ++i) { // without the name: property descriptors can share an address
			Dl_info di; const void *p = dlsym(h, kSwiftNames[i] + 1);
			if (!p || dladdr(p, &di) == 0 || di.dli_fbase != hdr) { fprintf(stderr, "FAIL owner %s\n", kSwiftNames[i]); ++f; }
		}
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mailsupport_test: %d\n", f); return 1; }
		printf("PASS: mailsupport_test\n");
		return 0;
	}
}
