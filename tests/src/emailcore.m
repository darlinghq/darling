// CFLAGS: -Isrc/private-frameworks/EmailCore/include -Isrc/private-frameworks/EmailFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework EmailCore -framework EmailFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for EmailCore.framework (MRC). */

#if !defined(__LP64__)
#error "emailcore.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <EmailCore/EmailCore.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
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
#error "emailcore.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/EmailCore.framework/Versions/A/EmailCore";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_ECAccountCacheKeyEnabled", "_ECAccountCacheKeyParentAccount", "_ECAllowNetworkActivityButLog", "_ECAssertNetworkActivityAllowed",
	"_ECAuthSchemeAPOP", "_ECAuthSchemeAppleToken", "_ECAuthSchemeAppleToken2", "_ECAuthSchemeClearText", "_ECAuthSchemeCramMD5", "_ECAuthSchemeDigestMD5",
	"_ECAuthSchemeExternal", "_ECAuthSchemeGSSAPI", "_ECAuthSchemeKPop", "_ECAuthSchemeKerberos4", "_ECAuthSchemeNTLM", "_ECAuthSchemeNoAuthentication",
	"_ECAuthSchemeOAuth2", "_ECAuthenticationErrorDomain", "_ECAuthenticationSchemeAPOP", "_ECAuthenticationSchemeCramMD5",
	"_ECAuthenticationSchemeDigestMD5", "_ECAuthenticationSchemeGSSAPI", "_ECAuthenticationSchemeKerberos4", "_ECAuthenticationSchemeNTLM",
	"_ECBeginDisallowingNetworkActivity", "_ECBytesInEncodingCanBeConcatenated", "_ECCMSErrorDomain", "_ECCMSRecipientErrorsKey",
	"_ECConvertCharacterSetNameToEncoding", "_ECConvertEncodingToCharacterSetName", "_ECDKIMMessageHeaderParseErrorDomain", "_ECDKIMVerifierErrorDomain",
	"_ECDefaultNumberOfDaysToKeepJunk", "_ECDefaultNumberOfDaysToKeepTrash", "_ECEmailAddressAttributedStringKey", "_ECEncodingIsASCIISuperset",
	"_ECEndDisallowingNetworkActivity", "_ECFindHTMLEntity", "_ECGetNextHeaderFromData", "_ECGetNextHeaderFromDataInRange", "_ECGmailLabelDrafts",
	"_ECGmailLabelImportant", "_ECGmailLabelInbox", "_ECGmailLabelSent", "_ECGmailLabelSpam", "_ECGmailLabelStarred", "_ECGmailLabelTrash",
	"_ECHeaderAuthenticationResultPropertyTypeBody", "_ECHeaderAuthenticationResultPropertyTypeHeader", "_ECHeaderAuthenticationResultPropertyTypePolicy",
	"_ECHeaderAuthenticationResultPropertyTypeSMTP", "_ECLocalActionReplayErrorDomain", "_ECMIMEDispositionAttachment", "_ECMIMEDispositionInline",
	"_ECMIMEParameterAccessType", "_ECMIMEParameterAutoArchive", "_ECMIMEParameterBoundary", "_ECMIMEParameterCharset", "_ECMIMEParameterCreatorCode",
	"_ECMIMEParameterDelSp", "_ECMIMEParameterExpirationDate", "_ECMIMEParameterFilename", "_ECMIMEParameterFilesize", "_ECMIMEParameterFormat",
	"_ECMIMEParameterHideExtension", "_ECMIMEParameterICloudImage", "_ECMIMEParameterID", "_ECMIMEParameterImageBytes", "_ECMIMEParameterImageSize",
	"_ECMIMEParameterMICAlg", "_ECMIMEParameterMethod", "_ECMIMEParameterMimeType", "_ECMIMEParameterName", "_ECMIMEParameterNumber",
	"_ECMIMEParameterPreserveFidelity", "_ECMIMEParameterProtocol", "_ECMIMEParameterRemoteICloudImage", "_ECMIMEParameterRemoteImage",
	"_ECMIMEParameterReportType", "_ECMIMEParameterSMIMEType", "_ECMIMEParameterSize", "_ECMIMEParameterStartPart", "_ECMIMEParameterTotal",
	"_ECMIMEParameterType", "_ECMIMEParameterTypeCode", "_ECMIMEParameterUNIXMode", "_ECMIMEParameterURL", "_ECMIMESubtypeAlternative",
	"_ECMIMESubtypeAppleDouble", "_ECMIMESubtypeAppleFile", "_ECMIMESubtypeBasic", "_ECMIMESubtypeCalendar", "_ECMIMESubtypeDeliveryStatus",
	"_ECMIMESubtypeDigest", "_ECMIMESubtypeDirectory", "_ECMIMESubtypeEarthlinkXML", "_ECMIMESubtypeEnriched", "_ECMIMESubtypeExternalBody",
	"_ECMIMESubtypeFolder", "_ECMIMESubtypeGIF", "_ECMIMESubtypeHTML", "_ECMIMESubtypeJPEG", "_ECMIMESubtypeMPEG", "_ECMIMESubtypeMixed",
	"_ECMIMESubtypeOctetStream", "_ECMIMESubtypePDF", "_ECMIMESubtypePKCS7MIME", "_ECMIMESubtypePKCSSignature", "_ECMIMESubtypePNG",
	"_ECMIMESubtypePartial", "_ECMIMESubtypePlain", "_ECMIMESubtypePostScript", "_ECMIMESubtypeRFC822", "_ECMIMESubtypeRelated", "_ECMIMESubtypeReport",
	"_ECMIMESubtypeSigned", "_ECMIMESubtypeTIFF", "_ECMIMESubtypeZip", "_ECMIMETransferEncoding7Bit", "_ECMIMETransferEncoding8Bit",
	"_ECMIMETransferEncodingBase64", "_ECMIMETransferEncodingBinary", "_ECMIMETransferEncodingMSUUEncode", "_ECMIMETransferEncodingQuotedPrintable",
	"_ECMIMETransferEncodingUUEncode", "_ECMIMETypeApplication", "_ECMIMETypeAudio", "_ECMIMETypeImage", "_ECMIMETypeMessage", "_ECMIMETypeMultipart",
	"_ECMIMETypeText", "_ECMIMETypeVideo", "_ECMIMEValueASCII", "_ECMIMEValueAuthEnvelopedData", "_ECMIMEValueDeliveryStatus", "_ECMIMEValueEnvelopedData",
	"_ECMIMEValueFlowed", "_ECMIMEValueLocalFile", "_ECMIMEValueSHA256", "_ECMIMEValueSignatureProtocol", "_ECMIMEValueSignedData", "_ECMIMEValueURL",
	"_ECMIMEVersion1_0", "_ECMailAccountsDidChangeNotification", "_ECMailAccountsDidChangeNotificationAccountsNeedInitializationKey",
	"_ECMailAccountsDidChangeNotificationKeyAccountIdentifiers", "_ECMailAccountsDidChangeNotificationKeyPreviousAccountIdentifiers",
	"_ECMailDataclassPropertyAccountDirectoryTildeAbbreviatedPath", "_ECMailDataclassPropertyArchiveMailboxName",
	"_ECMailDataclassPropertyBigMessageWarningSize", "_ECMailDataclassPropertyCompactWhenClosingMailboxes", "_ECMailDataclassPropertyDateOfLastSync",
	"_ECMailDataclassPropertyDaysAfterDownloadToDeleteMessagesFromServer", "_ECMailDataclassPropertyDaysBetweenSyncs",
	"_ECMailDataclassPropertyDeleteMessagesInPlace", "_ECMailDataclassPropertyDeletionPolicy", "_ECMailDataclassPropertyDraftsMailboxName",
	"_ECMailDataclassPropertyFolderHierarchySyncState", "_ECMailDataclassPropertyHasNotFinishedFirstTimeSync",
	"_ECMailDataclassPropertyHasServerDefinedAllMailMailbox", "_ECMailDataclassPropertyHasServerDefinedArchiveMailbox",
	"_ECMailDataclassPropertyHasServerDefinedDraftsMailbox", "_ECMailDataclassPropertyHasServerDefinedJunkMailbox",
	"_ECMailDataclassPropertyHasServerDefinedSentMailbox", "_ECMailDataclassPropertyHasServerDefinedTrashMailbox",
	"_ECMailDataclassPropertyIgnoreServerDefinedArchiveMailbox", "_ECMailDataclassPropertyIgnoreServerDefinedDraftsMailbox",
	"_ECMailDataclassPropertyIgnoreServerDefinedJunkMailbox", "_ECMailDataclassPropertyIgnoreServerDefinedSentMailbox",
	"_ECMailDataclassPropertyIgnoreServerDefinedTrashMailbox", "_ECMailDataclassPropertyInboxMailboxName", "_ECMailDataclassPropertyJournalMailboxName",
	"_ECMailDataclassPropertyJunkMailboxName", "_ECMailDataclassPropertyNeedsGmailLabelsCleanup", "_ECMailDataclassPropertyNotesMailboxName",
	"_ECMailDataclassPropertyNumberOfDaysToKeepJunk", "_ECMailDataclassPropertyNumberOfDaysToKeepTrash", "_ECMailDataclassPropertyOutboxMailboxName",
	"_ECMailDataclassPropertyQueriedUserToSetPathPrefix", "_ECMailDataclassPropertySentMessagesMailboxName",
	"_ECMailDataclassPropertyShouldUseGmailLabelStores", "_ECMailDataclassPropertyToDosMailboxName", "_ECMailDataclassPropertyTrashMailboxName",
	"_ECMessageBodyHTMLParserErrorDomain", "_ECMessageHeaderKeyAttachments", "_ECMessageHeaderKeyAuthenticationResults",
	"_ECMessageHeaderKeyAutoSubmitted", "_ECMessageHeaderKeyBCC", "_ECMessageHeaderKeyBIMIIndicator", "_ECMessageHeaderKeyBIMILocation",
	"_ECMessageHeaderKeyCC", "_ECMessageHeaderKeyContentDescription", "_ECMessageHeaderKeyContentDisposition", "_ECMessageHeaderKeyContentID",
	"_ECMessageHeaderKeyContentLanguage", "_ECMessageHeaderKeyContentLocation", "_ECMessageHeaderKeyContentTransferEncoding",
	"_ECMessageHeaderKeyContentType", "_ECMessageHeaderKeyDKIMSignature", "_ECMessageHeaderKeyDate", "_ECMessageHeaderKeyFrom",
	"_ECMessageHeaderKeyHMEAddress", "_ECMessageHeaderKeyHMEDraft", "_ECMessageHeaderKeyHMEReplyAddress", "_ECMessageHeaderKeyImageArchiveURL",
	"_ECMessageHeaderKeyInReplyTo", "_ECMessageHeaderKeyListID", "_ECMessageHeaderKeyListUnsubscribe", "_ECMessageHeaderKeyListUnsubscribePost",
	"_ECMessageHeaderKeyMIMEVersion", "_ECMessageHeaderKeyMessageID", "_ECMessageHeaderKeyReceived", "_ECMessageHeaderKeyReferences",
	"_ECMessageHeaderKeyRemoteAttachmentURL", "_ECMessageHeaderKeyReplyTo", "_ECMessageHeaderKeyResentCC", "_ECMessageHeaderKeyResentDate",
	"_ECMessageHeaderKeyResentFrom", "_ECMessageHeaderKeyResentMessageID", "_ECMessageHeaderKeyResentTo", "_ECMessageHeaderKeySubject",
	"_ECMessageHeaderKeyTo", "_ECMessageHeaderKeyUserAgent", "_ECMessageHeaderKeyXAppleUUID", "_ECMessageHeaderKeyXAppleUnsubscribe",
	"_ECMessageHeaderKeyXBIMIIndicatorHash", "_ECMessageHeaderKeyXMailer", "_ECMessageHeaderKeyXNotifyThread", "_ECMessageHeaderKeyXPriority",
	"_ECMessageHeaderKeyXSMIMEEncrypt", "_ECMessageHeaderKeyXSMIMEOriginalMessageEncrypted", "_ECMessageHeaderKeyXUniversallyUniqueIdentifier",
	"_ECMessagePropertyNumberOfAttachments", "_ECMessagePropertySubject", "_ECMessagePropertySummary", "_ECNSStringFromMailboxMailboxType",
	"_ECNetworkAllowedLog", "_ECPrettyDescriptionFromMailboxType", "_ECSASLMechanismAppleToken", "_ECSASLMechanismAppleToken2", "_ECSASLMechanismCramMD5",
	"_ECSASLMechanismDigestMD5", "_ECSASLMechanismExternal", "_ECSASLMechanismGSSAPI", "_ECSASLMechanismLogin", "_ECSASLMechanismNTLM",
	"_ECSASLMechanismOAuth2", "_ECSASLMechanismPlain", "_ECSASLMechanismPlainClientToken", "_ECSMIMELog", "_ECTagValueListErrorDomain",
	"_ECWhiteMailboxNameGmail", "_ECWhiteMailboxNameGoogleMail", "_ECWhiteMailboxNameGoogleSpaceMail", "_OBJC_CLASS_$_ECAPOPAuthScheme",
	"_OBJC_CLASS_$_ECAccount", "_OBJC_CLASS_$_ECAccountFactory", "_OBJC_CLASS_$_ECAccountsObserver", "_OBJC_CLASS_$_ECAngleBracketIDHash",
	"_OBJC_CLASS_$_ECAppleToken2AuthScheme", "_OBJC_CLASS_$_ECAppleTokenAuthScheme", "_OBJC_CLASS_$_ECAuthScheme", "_OBJC_CLASS_$_ECAuthenticationScheme",
	"_OBJC_CLASS_$_ECBIMIInfo", "_OBJC_CLASS_$_ECCMSDecoder", "_OBJC_CLASS_$_ECCMSEncoder", "_OBJC_CLASS_$_ECCMSRecipient",
	"_OBJC_CLASS_$_ECCramMD5AuthScheme", "_OBJC_CLASS_$_ECDKIMCryptoUtil", "_OBJC_CLASS_$_ECDKIMMessageHeader", "_OBJC_CLASS_$_ECDKIMPublicKey",
	"_OBJC_CLASS_$_ECDKIMServerStatement", "_OBJC_CLASS_$_ECDKIMVerifiableMessage", "_OBJC_CLASS_$_ECDKIMVerificationContext",
	"_OBJC_CLASS_$_ECDKIMVerifier", "_OBJC_CLASS_$_ECDMARCVerifier", "_OBJC_CLASS_$_ECDNSClient", "_OBJC_CLASS_$_ECDigestMD5AuthScheme",
	"_OBJC_CLASS_$_ECEmailAddress", "_OBJC_CLASS_$_ECEmailAddressComponents", "_OBJC_CLASS_$_ECEmailAddressFormatter", "_OBJC_CLASS_$_ECEmailAddressLists",
	"_OBJC_CLASS_$_ECEmailAddressParser", "_OBJC_CLASS_$_ECEmailCoreFramework", "_OBJC_CLASS_$_ECEncodedWordDecoder", "_OBJC_CLASS_$_ECEncodedWordEncoder",
	"_OBJC_CLASS_$_ECExchangeAccount", "_OBJC_CLASS_$_ECExternalAuthScheme", "_OBJC_CLASS_$_ECFlagChangeMessageAction",
	"_OBJC_CLASS_$_ECFlagChangeMessageActionResults", "_OBJC_CLASS_$_ECFlagChangeMessageActionResultsBuilder",
	"_OBJC_CLASS_$_ECFlagChangeUndownloadedMessageAction", "_OBJC_CLASS_$_ECGSSAPIAuthScheme", "_OBJC_CLASS_$_ECGmailLabelChangeReplayer",
	"_OBJC_CLASS_$_ECHTMLStringAndMIMECharset", "_OBJC_CLASS_$_ECHeaderAuthenticationResultProperty",
	"_OBJC_CLASS_$_ECHeaderAuthenticationResultStatement", "_OBJC_CLASS_$_ECHeaderAuthenticationResults", "_OBJC_CLASS_$_ECIDNADecoder",
	"_OBJC_CLASS_$_ECIDNAEncoder", "_OBJC_CLASS_$_ECIMAPAccount", "_OBJC_CLASS_$_ECIMAPAppendInfo", "_OBJC_CLASS_$_ECIMAPCopyInfo",
	"_OBJC_CLASS_$_ECIMAPFlagChangeActionReplayer", "_OBJC_CLASS_$_ECIMAPFlagChangeUndownloadedActionReplayer", "_OBJC_CLASS_$_ECLabelChangeMessageAction",
	"_OBJC_CLASS_$_ECLocalActionReplayer", "_OBJC_CLASS_$_ECLocalMessageAction", "_OBJC_CLASS_$_ECLocalMessageActionID",
	"_OBJC_CLASS_$_ECLocalMessageActionResults", "_OBJC_CLASS_$_ECMessageAuthenticationResult", "_OBJC_CLASS_$_ECMessageAuthenticator",
	"_OBJC_CLASS_$_ECMessageBodyElement", "_OBJC_CLASS_$_ECMessageBodyHTMLParser", "_OBJC_CLASS_$_ECMessageBodyOriginalTextSubparser",
	"_OBJC_CLASS_$_ECMessageBodyParser", "_OBJC_CLASS_$_ECMessageBodyParserObject", "_OBJC_CLASS_$_ECMessageBodyParsingUtils",
	"_OBJC_CLASS_$_ECMessageBodyStringAccumulator", "_OBJC_CLASS_$_ECMessageBodySubparser", "_OBJC_CLASS_$_ECMessageFlagChange",
	"_OBJC_CLASS_$_ECMessageFlags", "_OBJC_CLASS_$_ECNTLMAuthScheme", "_OBJC_CLASS_$_ECNWActivity", "_OBJC_CLASS_$_ECOAuth2AuthScheme",
	"_OBJC_CLASS_$_ECPOPAccount", "_OBJC_CLASS_$_ECPlainAuthScheme", "_OBJC_CLASS_$_ECPriceFormattingThresholds", "_OBJC_CLASS_$_ECRawMessageHeader",
	"_OBJC_CLASS_$_ECRawMessageHeaders", "_OBJC_CLASS_$_ECSASLAuthenticator", "_OBJC_CLASS_$_ECSASLClient", "_OBJC_CLASS_$_ECSMTPAccount",
	"_OBJC_CLASS_$_ECSecureMIMETrustEvaluation", "_OBJC_CLASS_$_ECServerMessage", "_OBJC_CLASS_$_ECSignatureInfo", "_OBJC_CLASS_$_ECSubject",
	"_OBJC_CLASS_$_ECSubjectFormatter", "_OBJC_CLASS_$_ECSubjectParser", "_OBJC_CLASS_$_ECTagValueList", "_OBJC_CLASS_$_ECTransferActionIMAPReplayer",
	"_OBJC_CLASS_$_ECTransferActionReplayer", "_OBJC_CLASS_$_ECTransferMessageAction", "_OBJC_CLASS_$_ECTransferMessageActionItem",
	"_OBJC_CLASS_$_ECTransferMessageActionResults", "_OBJC_CLASS_$_ECTransferUndownloadedActionIMAPReplayer",
	"_OBJC_CLASS_$_ECTransferUndownloadedMessageAction", "_OBJC_CLASS_$__ECBIMIHeaderParser", "_OBJC_CLASS_$__ECHeaderAuthenticationResultsParser",
	"_OBJC_CLASS_$__ECMessageBodyConsumableNewline", "_OBJC_CLASS_$__ECMessageBodyHTMLElement", "_OBJC_CLASS_$__ECParsedHTMLNode",
	"_OBJC_CLASS_$__ECParsedHTMLTag", "_OBJC_CLASS_$__ECParsedHTMLText", "_OBJC_CLASS_$__ECSVGProfileExtractor",
	"_OBJC_CLASS_$__ECSubjectFormatterContext", "_OBJC_METACLASS_$_ECAPOPAuthScheme", "_OBJC_METACLASS_$_ECAccount", "_OBJC_METACLASS_$_ECAccountFactory",
	"_OBJC_METACLASS_$_ECAccountsObserver", "_OBJC_METACLASS_$_ECAngleBracketIDHash", "_OBJC_METACLASS_$_ECAppleToken2AuthScheme",
	"_OBJC_METACLASS_$_ECAppleTokenAuthScheme", "_OBJC_METACLASS_$_ECAuthScheme", "_OBJC_METACLASS_$_ECAuthenticationScheme",
	"_OBJC_METACLASS_$_ECBIMIInfo", "_OBJC_METACLASS_$_ECCMSDecoder", "_OBJC_METACLASS_$_ECCMSEncoder", "_OBJC_METACLASS_$_ECCMSRecipient",
	"_OBJC_METACLASS_$_ECCramMD5AuthScheme", "_OBJC_METACLASS_$_ECDKIMCryptoUtil", "_OBJC_METACLASS_$_ECDKIMMessageHeader",
	"_OBJC_METACLASS_$_ECDKIMPublicKey", "_OBJC_METACLASS_$_ECDKIMServerStatement", "_OBJC_METACLASS_$_ECDKIMVerifiableMessage",
	"_OBJC_METACLASS_$_ECDKIMVerificationContext", "_OBJC_METACLASS_$_ECDKIMVerifier", "_OBJC_METACLASS_$_ECDMARCVerifier",
	"_OBJC_METACLASS_$_ECDNSClient", "_OBJC_METACLASS_$_ECDigestMD5AuthScheme", "_OBJC_METACLASS_$_ECEmailAddress",
	"_OBJC_METACLASS_$_ECEmailAddressComponents", "_OBJC_METACLASS_$_ECEmailAddressFormatter", "_OBJC_METACLASS_$_ECEmailAddressLists",
	"_OBJC_METACLASS_$_ECEmailAddressParser", "_OBJC_METACLASS_$_ECEmailCoreFramework", "_OBJC_METACLASS_$_ECEncodedWordDecoder",
	"_OBJC_METACLASS_$_ECEncodedWordEncoder", "_OBJC_METACLASS_$_ECExchangeAccount", "_OBJC_METACLASS_$_ECExternalAuthScheme",
	"_OBJC_METACLASS_$_ECFlagChangeMessageAction", "_OBJC_METACLASS_$_ECFlagChangeMessageActionResults",
	"_OBJC_METACLASS_$_ECFlagChangeMessageActionResultsBuilder", "_OBJC_METACLASS_$_ECFlagChangeUndownloadedMessageAction",
	"_OBJC_METACLASS_$_ECGSSAPIAuthScheme", "_OBJC_METACLASS_$_ECGmailLabelChangeReplayer", "_OBJC_METACLASS_$_ECHTMLStringAndMIMECharset",
	"_OBJC_METACLASS_$_ECHeaderAuthenticationResultProperty", "_OBJC_METACLASS_$_ECHeaderAuthenticationResultStatement",
	"_OBJC_METACLASS_$_ECHeaderAuthenticationResults", "_OBJC_METACLASS_$_ECIDNADecoder", "_OBJC_METACLASS_$_ECIDNAEncoder",
	"_OBJC_METACLASS_$_ECIMAPAccount", "_OBJC_METACLASS_$_ECIMAPAppendInfo", "_OBJC_METACLASS_$_ECIMAPCopyInfo",
	"_OBJC_METACLASS_$_ECIMAPFlagChangeActionReplayer", "_OBJC_METACLASS_$_ECIMAPFlagChangeUndownloadedActionReplayer",
	"_OBJC_METACLASS_$_ECLabelChangeMessageAction", "_OBJC_METACLASS_$_ECLocalActionReplayer", "_OBJC_METACLASS_$_ECLocalMessageAction",
	"_OBJC_METACLASS_$_ECLocalMessageActionID", "_OBJC_METACLASS_$_ECLocalMessageActionResults", "_OBJC_METACLASS_$_ECMessageAuthenticationResult",
	"_OBJC_METACLASS_$_ECMessageAuthenticator", "_OBJC_METACLASS_$_ECMessageBodyElement", "_OBJC_METACLASS_$_ECMessageBodyHTMLParser",
	"_OBJC_METACLASS_$_ECMessageBodyOriginalTextSubparser", "_OBJC_METACLASS_$_ECMessageBodyParser", "_OBJC_METACLASS_$_ECMessageBodyParserObject",
	"_OBJC_METACLASS_$_ECMessageBodyParsingUtils", "_OBJC_METACLASS_$_ECMessageBodyStringAccumulator", "_OBJC_METACLASS_$_ECMessageBodySubparser",
	"_OBJC_METACLASS_$_ECMessageFlagChange", "_OBJC_METACLASS_$_ECMessageFlags", "_OBJC_METACLASS_$_ECNTLMAuthScheme", "_OBJC_METACLASS_$_ECNWActivity",
	"_OBJC_METACLASS_$_ECOAuth2AuthScheme", "_OBJC_METACLASS_$_ECPOPAccount", "_OBJC_METACLASS_$_ECPlainAuthScheme",
	"_OBJC_METACLASS_$_ECPriceFormattingThresholds", "_OBJC_METACLASS_$_ECRawMessageHeader", "_OBJC_METACLASS_$_ECRawMessageHeaders",
	"_OBJC_METACLASS_$_ECSASLAuthenticator", "_OBJC_METACLASS_$_ECSASLClient", "_OBJC_METACLASS_$_ECSMTPAccount",
	"_OBJC_METACLASS_$_ECSecureMIMETrustEvaluation", "_OBJC_METACLASS_$_ECServerMessage", "_OBJC_METACLASS_$_ECSignatureInfo",
	"_OBJC_METACLASS_$_ECSubject", "_OBJC_METACLASS_$_ECSubjectFormatter", "_OBJC_METACLASS_$_ECSubjectParser", "_OBJC_METACLASS_$_ECTagValueList",
	"_OBJC_METACLASS_$_ECTransferActionIMAPReplayer", "_OBJC_METACLASS_$_ECTransferActionReplayer", "_OBJC_METACLASS_$_ECTransferMessageAction",
	"_OBJC_METACLASS_$_ECTransferMessageActionItem", "_OBJC_METACLASS_$_ECTransferMessageActionResults",
	"_OBJC_METACLASS_$_ECTransferUndownloadedActionIMAPReplayer", "_OBJC_METACLASS_$_ECTransferUndownloadedMessageAction",
	"_OBJC_METACLASS_$__ECBIMIHeaderParser", "_OBJC_METACLASS_$__ECHeaderAuthenticationResultsParser", "_OBJC_METACLASS_$__ECMessageBodyConsumableNewline",
	"_OBJC_METACLASS_$__ECMessageBodyHTMLElement", "_OBJC_METACLASS_$__ECParsedHTMLNode", "_OBJC_METACLASS_$__ECParsedHTMLTag",
	"_OBJC_METACLASS_$__ECParsedHTMLText", "_OBJC_METACLASS_$__ECSVGProfileExtractor", "_OBJC_METACLASS_$__ECSubjectFormatterContext",
	"__ECBeginAllowingMainThreadNetworking", "__ECEndAllowingMainThreadNetworking", "__ECIsNetworkActivityAllowed", "__ef_log_ECCMSEncoder",
	"__ef_log_ECDKIMCryptoUtil", "__ef_log_ECDKIMVerifier", "__ef_log_ECHeaderAuthenticationResults", "__ef_log_ECMessageBodyParser",
	"__ef_log_ECTagValueList",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"ECAccountCacheKeyEnabled", "ECAccountCacheKeyEnabled"}, {"ECAccountCacheKeyParentAccount", "ECAccountCacheKeyParentAccount"},
	{"ECAuthSchemeAPOP", "X-APOP"}, {"ECAuthSchemeAppleToken", "ATOKEN"}, {"ECAuthSchemeAppleToken2", "ATOKEN2"}, {"ECAuthSchemeClearText", ""},
	{"ECAuthSchemeCramMD5", "CRAM-MD5"}, {"ECAuthSchemeDigestMD5", "DIGEST-MD5"}, {"ECAuthSchemeExternal", "EXTERNAL"}, {"ECAuthSchemeGSSAPI", "GSSAPI"},
	{"ECAuthSchemeKPop", "X-KPOP"}, {"ECAuthSchemeKerberos4", "KERBEROS_V4"}, {"ECAuthSchemeNTLM", "NTLM"}, {"ECAuthSchemeNoAuthentication", "X-NONE"},
	{"ECAuthSchemeOAuth2", "XOAUTH2"}, {"ECAuthenticationErrorDomain", "ECAuthenticationErrorDomain"}, {"ECAuthenticationSchemeAPOP", "X-APOP"},
	{"ECAuthenticationSchemeCramMD5", "CRAM-MD5"}, {"ECAuthenticationSchemeDigestMD5", "DIGEST-MD5"}, {"ECAuthenticationSchemeGSSAPI", "GSSAPI"},
	{"ECAuthenticationSchemeKerberos4", "KERBEROS_V4"}, {"ECAuthenticationSchemeNTLM", "NTLM"}, {"ECCMSErrorDomain", "ECCMSErrorDomain"},
	{"ECCMSRecipientErrorsKey", "ECCMS_Recipient"}, {"ECDKIMMessageHeaderParseErrorDomain", "ECDKIMMessageHeaderParseError"},
	{"ECDKIMVerifierErrorDomain", "ECDKIMVerifier"}, {"ECEmailAddressAttributedStringKey", "ECEmailAddressAttributedStringKey"},
	{"ECGmailLabelDrafts", "\\Drafts"}, {"ECGmailLabelImportant", "\\Important"}, {"ECGmailLabelInbox", "\\Inbox"}, {"ECGmailLabelSent", "\\Sent"},
	{"ECGmailLabelSpam", "\\Spam"}, {"ECGmailLabelStarred", "\\Starred"}, {"ECGmailLabelTrash", "\\Trash"},
	{"ECHeaderAuthenticationResultPropertyTypeBody", "body"}, {"ECHeaderAuthenticationResultPropertyTypeHeader", "header"},
	{"ECHeaderAuthenticationResultPropertyTypePolicy", "policy"}, {"ECHeaderAuthenticationResultPropertyTypeSMTP", "smtp"},
	{"ECLocalActionReplayErrorDomain", "ECLocalActionReplayErrorDomain"}, {"ECMIMEDispositionAttachment", "attachment"},
	{"ECMIMEDispositionInline", "inline"}, {"ECMIMEParameterAccessType", "access-type"}, {"ECMIMEParameterAutoArchive", "x-mac-auto-archive"},
	{"ECMIMEParameterBoundary", "boundary"}, {"ECMIMEParameterCharset", "charset"}, {"ECMIMEParameterCreatorCode", "x-mac-creator"},
	{"ECMIMEParameterDelSp", "delsp"}, {"ECMIMEParameterExpirationDate", "expiration-date"}, {"ECMIMEParameterFilename", "filename"},
	{"ECMIMEParameterFilesize", "filesize"}, {"ECMIMEParameterFormat", "format"}, {"ECMIMEParameterHideExtension", "x-mac-hide-extension"},
	{"ECMIMEParameterICloudImage", "x-icloud-image"}, {"ECMIMEParameterID", "id"}, {"ECMIMEParameterImageBytes", "image-bytes"},
	{"ECMIMEParameterImageSize", "image-size"}, {"ECMIMEParameterMICAlg", "micalg"}, {"ECMIMEParameterMethod", "method"},
	{"ECMIMEParameterMimeType", "mimeType"}, {"ECMIMEParameterName", "name"}, {"ECMIMEParameterNumber", "number"},
	{"ECMIMEParameterPreserveFidelity", "x-mac-preserve-fidelity"}, {"ECMIMEParameterProtocol", "protocol"},
	{"ECMIMEParameterRemoteICloudImage", "remote-icloud-image"}, {"ECMIMEParameterRemoteImage", "remote-image"},
	{"ECMIMEParameterReportType", "report-type"}, {"ECMIMEParameterSMIMEType", "smime-type"}, {"ECMIMEParameterSize", "size"},
	{"ECMIMEParameterStartPart", "start"}, {"ECMIMEParameterTotal", "total"}, {"ECMIMEParameterType", "type"}, {"ECMIMEParameterTypeCode", "x-mac-type"},
	{"ECMIMEParameterUNIXMode", "x-unix-mode"}, {"ECMIMEParameterURL", "url"}, {"ECMIMESubtypeAlternative", "alternative"},
	{"ECMIMESubtypeAppleDouble", "appledouble"}, {"ECMIMESubtypeAppleFile", "applefile"}, {"ECMIMESubtypeBasic", "basic"},
	{"ECMIMESubtypeCalendar", "calendar"}, {"ECMIMESubtypeDeliveryStatus", "delivery-status"}, {"ECMIMESubtypeDigest", "digest"},
	{"ECMIMESubtypeDirectory", "directory"}, {"ECMIMESubtypeEarthlinkXML", "earthlink-xml"}, {"ECMIMESubtypeEnriched", "enriched"},
	{"ECMIMESubtypeExternalBody", "external-body"}, {"ECMIMESubtypeFolder", "vnd.apple.folder"}, {"ECMIMESubtypeGIF", "gif"},
	{"ECMIMESubtypeHTML", "html"}, {"ECMIMESubtypeJPEG", "jpeg"}, {"ECMIMESubtypeMPEG", "mpeg"}, {"ECMIMESubtypeMixed", "mixed"},
	{"ECMIMESubtypeOctetStream", "octet-stream"}, {"ECMIMESubtypePDF", "pdf"}, {"ECMIMESubtypePKCS7MIME", "pkcs7-mime"},
	{"ECMIMESubtypePKCSSignature", "pkcs7-signature"}, {"ECMIMESubtypePNG", "png"}, {"ECMIMESubtypePartial", "partial"}, {"ECMIMESubtypePlain", "plain"},
	{"ECMIMESubtypePostScript", "postscript"}, {"ECMIMESubtypeRFC822", "rfc822"}, {"ECMIMESubtypeRelated", "related"}, {"ECMIMESubtypeReport", "report"},
	{"ECMIMESubtypeSigned", "signed"}, {"ECMIMESubtypeTIFF", "tiff"}, {"ECMIMESubtypeZip", "zip"}, {"ECMIMETransferEncoding7Bit", "7bit"},
	{"ECMIMETransferEncoding8Bit", "8bit"}, {"ECMIMETransferEncodingBase64", "base64"}, {"ECMIMETransferEncodingBinary", "binary"},
	{"ECMIMETransferEncodingMSUUEncode", "uuencode"}, {"ECMIMETransferEncodingQuotedPrintable", "quoted-printable"},
	{"ECMIMETransferEncodingUUEncode", "x-uuencode"}, {"ECMIMETypeApplication", "application"}, {"ECMIMETypeAudio", "audio"}, {"ECMIMETypeImage", "image"},
	{"ECMIMETypeMessage", "message"}, {"ECMIMETypeMultipart", "multipart"}, {"ECMIMETypeText", "text"}, {"ECMIMETypeVideo", "video"},
	{"ECMIMEValueASCII", "us-ascii"}, {"ECMIMEValueAuthEnvelopedData", "authEnveloped-data"}, {"ECMIMEValueDeliveryStatus", "delivery-status"},
	{"ECMIMEValueEnvelopedData", "enveloped-data"}, {"ECMIMEValueFlowed", "flowed"}, {"ECMIMEValueLocalFile", "local-file"},
	{"ECMIMEValueSHA256", "sha-256"}, {"ECMIMEValueSignatureProtocol", "application/pkcs7-signature"}, {"ECMIMEValueSignedData", "signed-data"},
	{"ECMIMEValueURL", "url"}, {"ECMIMEVersion1_0", "1.0"}, {"ECMailAccountsDidChangeNotification", "ECMailAccountsChangedNotification"},
	{"ECMailAccountsDidChangeNotificationAccountsNeedInitializationKey", "ECMailAccountInitialization"},
	{"ECMailAccountsDidChangeNotificationKeyAccountIdentifiers", "identifiersOfDisplayedAccounts"},
	{"ECMailAccountsDidChangeNotificationKeyPreviousAccountIdentifiers", "identifiersOfPreviouslyDisplayedAccounts"},
	{"ECMailDataclassPropertyAccountDirectoryTildeAbbreviatedPath", "AccountDirectoryTildeAbbreviatedPath"},
	{"ECMailDataclassPropertyArchiveMailboxName", "ArchiveMailboxName"}, {"ECMailDataclassPropertyBigMessageWarningSize", "BigMessageWarningSize"},
	{"ECMailDataclassPropertyCompactWhenClosingMailboxes", "CompactWhenClosingMailboxes"}, {"ECMailDataclassPropertyDateOfLastSync", "DateOfLastSync"},
	{"ECMailDataclassPropertyDaysAfterDownloadToDeleteMessagesFromServer", "DaysAfterDownloadToDeleteMessagesFromServer"},
	{"ECMailDataclassPropertyDaysBetweenSyncs", "DaysBetweenSyncs"}, {"ECMailDataclassPropertyDeleteMessagesInPlace", "DeleteMessagesInPlace"},
	{"ECMailDataclassPropertyDeletionPolicy", "DeletionPolicy"}, {"ECMailDataclassPropertyDraftsMailboxName", "DraftsMailboxName"},
	{"ECMailDataclassPropertyFolderHierarchySyncState", "FolderHierarchySyncState"},
	{"ECMailDataclassPropertyHasNotFinishedFirstTimeSync", "HasNotFinishedFirstTimeSync"},
	{"ECMailDataclassPropertyHasServerDefinedAllMailMailbox", "HasServerDefinedAllMailMailbox"},
	{"ECMailDataclassPropertyHasServerDefinedArchiveMailbox", "HasServerDefinedArchiveMailbox"},
	{"ECMailDataclassPropertyHasServerDefinedDraftsMailbox", "HasServerDefinedDraftsMailbox"},
	{"ECMailDataclassPropertyHasServerDefinedJunkMailbox", "HasServerDefinedJunkMailbox"},
	{"ECMailDataclassPropertyHasServerDefinedSentMailbox", "HasServerDefinedSentMailbox"},
	{"ECMailDataclassPropertyHasServerDefinedTrashMailbox", "HasServerDefinedTrashMailbox"},
	{"ECMailDataclassPropertyIgnoreServerDefinedArchiveMailbox", "IgnoreServerDefinedArchiveMailbox"},
	{"ECMailDataclassPropertyIgnoreServerDefinedDraftsMailbox", "IgnoreServerDefinedDraftsMailbox"},
	{"ECMailDataclassPropertyIgnoreServerDefinedJunkMailbox", "IgnoreServerDefinedJunkMailbox"},
	{"ECMailDataclassPropertyIgnoreServerDefinedSentMailbox", "IgnoreServerDefinedSentMailbox"},
	{"ECMailDataclassPropertyIgnoreServerDefinedTrashMailbox", "IgnoreServerDefinedTrashMailbox"},
	{"ECMailDataclassPropertyInboxMailboxName", "InboxMailboxName"}, {"ECMailDataclassPropertyJournalMailboxName", "JournalMailboxName"},
	{"ECMailDataclassPropertyJunkMailboxName", "JunkMailboxName"}, {"ECMailDataclassPropertyNeedsGmailLabelsCleanup", "NeedsGmailLabelsCleanup"},
	{"ECMailDataclassPropertyNotesMailboxName", "NotesMailboxName"}, {"ECMailDataclassPropertyNumberOfDaysToKeepJunk", "NumberOfDaysToKeepJunk"},
	{"ECMailDataclassPropertyNumberOfDaysToKeepTrash", "NumberOfDaysToKeepTrash"}, {"ECMailDataclassPropertyOutboxMailboxName", "OutboxMailboxName"},
	{"ECMailDataclassPropertyQueriedUserToSetPathPrefix", "QueriedUserToSetPathPrefix"},
	{"ECMailDataclassPropertySentMessagesMailboxName", "SentMessagesMailboxName"},
	{"ECMailDataclassPropertyShouldUseGmailLabelStores", "ShouldUseGmailLabelStores"}, {"ECMailDataclassPropertyToDosMailboxName", "ToDosMailboxName"},
	{"ECMailDataclassPropertyTrashMailboxName", "TrashMailboxName"}, {"ECMessageBodyHTMLParserErrorDomain", "ECMessageBodyHTMLParserErrorDomain"},
	{"ECMessageHeaderKeyAttachments", "attachments"}, {"ECMessageHeaderKeyAuthenticationResults", "authentication-results"},
	{"ECMessageHeaderKeyAutoSubmitted", "auto-submitted"}, {"ECMessageHeaderKeyBCC", "bcc"}, {"ECMessageHeaderKeyBIMIIndicator", "bimi-indicator"},
	{"ECMessageHeaderKeyBIMILocation", "bimi-location"}, {"ECMessageHeaderKeyCC", "cc"}, {"ECMessageHeaderKeyContentDescription", "content-description"},
	{"ECMessageHeaderKeyContentDisposition", "content-disposition"}, {"ECMessageHeaderKeyContentID", "content-id"},
	{"ECMessageHeaderKeyContentLanguage", "content-language"}, {"ECMessageHeaderKeyContentLocation", "content-location"},
	{"ECMessageHeaderKeyContentTransferEncoding", "content-transfer-encoding"}, {"ECMessageHeaderKeyContentType", "content-type"},
	{"ECMessageHeaderKeyDKIMSignature", "dkim-signature"}, {"ECMessageHeaderKeyDate", "date"}, {"ECMessageHeaderKeyFrom", "from"},
	{"ECMessageHeaderKeyHMEAddress", "x-icloud-hme"}, {"ECMessageHeaderKeyHMEDraft", "x-apple-hme-draft"},
	{"ECMessageHeaderKeyHMEReplyAddress", "x-apple-hme-reply-address"}, {"ECMessageHeaderKeyImageArchiveURL", "image-archive-url"},
	{"ECMessageHeaderKeyInReplyTo", "in-reply-to"}, {"ECMessageHeaderKeyListID", "list-id"}, {"ECMessageHeaderKeyListUnsubscribe", "list-unsubscribe"},
	{"ECMessageHeaderKeyListUnsubscribePost", "list-unsubscribe-post"}, {"ECMessageHeaderKeyMIMEVersion", "mime-version"},
	{"ECMessageHeaderKeyMessageID", "message-id"}, {"ECMessageHeaderKeyReceived", "received"}, {"ECMessageHeaderKeyReferences", "references"},
	{"ECMessageHeaderKeyRemoteAttachmentURL", "remote-attachment-url"}, {"ECMessageHeaderKeyReplyTo", "reply-to"},
	{"ECMessageHeaderKeyResentCC", "resent-cc"}, {"ECMessageHeaderKeyResentDate", "resent-date"}, {"ECMessageHeaderKeyResentFrom", "resent-from"},
	{"ECMessageHeaderKeyResentMessageID", "resent-message-id"}, {"ECMessageHeaderKeyResentTo", "resent-to"}, {"ECMessageHeaderKeySubject", "subject"},
	{"ECMessageHeaderKeyTo", "to"}, {"ECMessageHeaderKeyUserAgent", "user-agent"}, {"ECMessageHeaderKeyXAppleUUID", "x-apple-uuid"},
	{"ECMessageHeaderKeyXAppleUnsubscribe", "x-apple-unsubscribe"}, {"ECMessageHeaderKeyXBIMIIndicatorHash", "x-bimi-indicator-hash"},
	{"ECMessageHeaderKeyXMailer", "x-mailer"}, {"ECMessageHeaderKeyXNotifyThread", "x-apple-notify-thread"}, {"ECMessageHeaderKeyXPriority", "x-priority"},
	{"ECMessageHeaderKeyXSMIMEEncrypt", "x-apple-message-smime-encrypt"},
	{"ECMessageHeaderKeyXSMIMEOriginalMessageEncrypted", "x-apple-message-smime-original-message-encrypted"},
	{"ECMessageHeaderKeyXUniversallyUniqueIdentifier", "x-universally-unique-identifier"},
	{"ECMessagePropertyNumberOfAttachments", "ECMessagePropertyNumberOfAttachments"}, {"ECMessagePropertySubject", "ECMessagePropertySubject"},
	{"ECMessagePropertySummary", "ECMessagePropertySummary"}, {"ECSASLMechanismAppleToken", "ATOKEN"}, {"ECSASLMechanismAppleToken2", "ATOKEN2"},
	{"ECSASLMechanismCramMD5", "CRAM-MD5"}, {"ECSASLMechanismDigestMD5", "DIGEST-MD5"}, {"ECSASLMechanismExternal", "EXTERNAL"},
	{"ECSASLMechanismGSSAPI", "GSSAPI"}, {"ECSASLMechanismLogin", "LOGIN"}, {"ECSASLMechanismNTLM", "NTLM"}, {"ECSASLMechanismOAuth2", "XOAUTH2"},
	{"ECSASLMechanismPlain", "PLAIN"}, {"ECSASLMechanismPlainClientToken", "PLAIN-CLIENTTOKEN"},
	{"ECTagValueListErrorDomain", "ECTagValueListErrorDomain"}, {"ECWhiteMailboxNameGmail", "[Gmail]"}, {"ECWhiteMailboxNameGoogleMail", "[GoogleMail]"},
	{"ECWhiteMailboxNameGoogleSpaceMail", "[Google Mail]"},
};

static const char *const kFunctions[] = {
	"ECAllowNetworkActivityButLog", "ECAssertNetworkActivityAllowed", "ECBeginDisallowingNetworkActivity", "ECBytesInEncodingCanBeConcatenated",
	"ECConvertCharacterSetNameToEncoding", "ECConvertEncodingToCharacterSetName",
	"ECEncodingIsASCIISuperset", "ECEndDisallowingNetworkActivity", "ECFindHTMLEntity", "ECGetNextHeaderFromData", "ECGetNextHeaderFromDataInRange",
	"ECNSStringFromMailboxMailboxType", "ECNetworkAllowedLog", "ECPrettyDescriptionFromMailboxType", "ECSMIMELog", "_ECBeginAllowingMainThreadNetworking",
	"_ECEndAllowingMainThreadNetworking", "_ECIsNetworkActivityAllowed", "_ef_log_ECCMSEncoder", "_ef_log_ECDKIMCryptoUtil", "_ef_log_ECDKIMVerifier",
	"_ef_log_ECHeaderAuthenticationResults", "_ef_log_ECMessageBodyParser", "_ef_log_ECTagValueList",
};

// Constants: data in __TEXT,__const with the bytes that macOS 26.7.3 has.
static const struct { const char *name; size_t size; unsigned long long bytes; } kConstants[] = {
	{"ECDefaultNumberOfDaysToKeepJunk", 8, 0xffffffffffffffffULL},
	{"ECDefaultNumberOfDaysToKeepTrash", 8, 0xffffffffffffffffULL},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 102,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, has_ea = 0, nextdef = 0;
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
				else if (strstr(nm, "/EmailFoundation.framework/") && ends_with(nm, "/EmailFoundation")) ++has_ext;
				else if (strstr(nm, "/EmailAddressing.framework/") && ends_with(nm, "/EmailAddressing")) ++has_ea;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_ea != 1 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
	{"ECAPOPAuthScheme", "ECAuthScheme"},
	{"ECAngleBracketIDHash", "EFStringHash"},
	{"ECAppleToken2AuthScheme", "ECAuthScheme"},
	{"ECAppleTokenAuthScheme", "ECAuthScheme"},
	{"ECCramMD5AuthScheme", "ECAuthScheme"},
	{"ECDigestMD5AuthScheme", "ECAuthScheme"},
	{"ECEmailAddressFormatter", "NSFormatter"},
	{"ECExchangeAccount", "ECAccount"},
	{"ECExternalAuthScheme", "ECAuthScheme"},
	{"ECFlagChangeMessageAction", "ECLocalMessageAction"},
	{"ECFlagChangeMessageActionResults", "ECLocalMessageActionResults"},
	{"ECFlagChangeUndownloadedMessageAction", "ECLocalMessageAction"},
	{"ECGSSAPIAuthScheme", "ECAuthScheme"},
	{"ECGmailLabelChangeReplayer", "ECLocalActionReplayer"},
	{"ECIMAPAccount", "ECAccount"},
	{"ECIMAPFlagChangeActionReplayer", "ECLocalActionReplayer"},
	{"ECIMAPFlagChangeUndownloadedActionReplayer", "ECLocalActionReplayer"},
	{"ECLabelChangeMessageAction", "ECLocalMessageAction"},
	{"ECMessageBodyHTMLParser", "ECMessageBodyParser"},
	{"ECMessageBodyOriginalTextSubparser", "ECMessageBodySubparser"},
	{"ECMessageBodyParser", "ECMessageBodyParserObject"},
	{"ECMessageBodySubparser", "ECMessageBodyParserObject"},
	{"ECNTLMAuthScheme", "ECAuthScheme"},
	{"ECOAuth2AuthScheme", "ECAuthScheme"},
	{"ECPOPAccount", "ECAccount"},
	{"ECPlainAuthScheme", "ECAuthScheme"},
	{"ECSMTPAccount", "ECAccount"},
	{"ECSubjectFormatter", "NSFormatter"},
	{"ECTransferActionIMAPReplayer", "ECTransferActionReplayer"},
	{"ECTransferActionReplayer", "ECLocalActionReplayer"},
	{"ECTransferMessageAction", "ECLocalMessageAction"},
	{"ECTransferMessageActionResults", "ECLocalMessageActionResults"},
	{"ECTransferUndownloadedActionIMAPReplayer", "ECLocalActionReplayer"},
	{"ECTransferUndownloadedMessageAction", "ECLocalMessageAction"},
	{"_ECMessageBodyHTMLElement", "ECMessageBodyElement"},
	{"_ECParsedHTMLTag", "_ECParsedHTMLNode"},
	{"_ECParsedHTMLText", "_ECParsedHTMLNode"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"ecPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"ecPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"ecPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"ecPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"ecClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"ecClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"ecClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"ecClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

static int check_address_values(void)
{
	static NSString *const cases[][3] = {
		{@"a@example.org", @"a@example.org", nil},
		{@"Ann Example <a@example.org>", @"a@example.org", @"Ann Example"},
		{@"\"Example, Ann\" <a@example.org>", @"a@example.org", @"Example, Ann"},
		{@"no address here", nil, nil},
		{@"", nil, nil},
		{@"\"  Ann \" <a@example.org>", @"a@example.org", @"Ann"},
		{@"\"   \" <a@example.org>", @"a@example.org", nil},
		{@"a+b@x.org", @"a+b@x.org", nil},
		{@"a@b\u00fccher.example", @"a@b\u00fccher.example", nil},
		{@"a@[192.0.2.1]", @"a@[192.0.2.1]", nil},
		{@"Ann\u200dBo <a@example.org>", @"a@example.org", @"Ann\u200dBo"},
		{@"<a@b.c\r\nBcc: x@y>", nil, nil},
		{@"Team: a@x, b@y;", nil, nil},
		{@"a@x, b@y", nil, nil},
		{@"@", nil, nil},
		{@"a@", nil, nil},
		{@"\"a@b", nil, nil},
		{@"\"a b\"@example.org", @"\"a b\"@example.org", nil},
		{@"a@b.c (see <x>)", @"a@b.c", nil},
		{@"Ann\r\nExample <a@example.org>", @"a@example.org", @"Ann  Example"},
		// More than one recipient, or an open comment that would hide one.
		{@"Ann <a@x.org>, Bob <b@x.org>", nil, nil},
		{@"a@x.org, Bob <b@x.org>", nil, nil},
		{@"Ann <a@x.org>, b@x.org", nil, nil},
		{@"Ann <a@x.org>;", @"a@x.org", @"Ann"},
		{@"<a@x.org> <b@x.org>", nil, nil},
		{@"a@x.org (, b@x.org", nil, nil},
		{@"Example, Ann <a@x.org>", nil, nil},
		// QUIRK (see EmailAddressing.m): a name with an "@" leaves the address in the brackets.
		{@"a@x.org Bob <b@x.org>", @"b@x.org", @"a@x.org Bob"},
		{@"bob@x.org <ann@x.org>", @"ann@x.org", @"bob@x.org"},
		{@"Ann @ Work <a@x.org>", @"a@x.org", @"Ann @ Work"},
		{@"[a@x.org] <b@x.org>", nil, nil},
		{@"a@x.org\r\nBob <b@x.org>", nil, nil},
		{@"a@x.org\uFF0CBob <b@x.org>", nil, nil},
		{@"Ann \uFF1Ca@x.org\uFF1E\uFF0CBob <b@x.org>", nil, nil},
		{@"Team:a@x.org", nil, nil},
		{@"mailto:a@x.org", nil, nil},
		{@"Ann\uFF1Ca@x.org\uFF1E", nil, nil},
		{@"a@x.org) <b@x.org>", nil, nil},
		{@"Ann :) <a@x.org>", nil, nil},
		{@"Ann 5\" Doe <a@x.org>", nil, nil},
		{@"a@x.org,,", nil, nil},
		{@"ann@x.org <ann@x.org>", @"ann@x.org", @"ann@x.org"},
		{@"O'Brien <o'brien@x.org>", @"o'brien@x.org", @"O'Brien"},
		{@"John Q. Public <jqp@x.org>", @"jqp@x.org", @"John Q. Public"},
		{@"Ann (Work) <a@x.org>", @"a@x.org", @"Ann (Work)"},
		{@"a@x.org (one (two@y), three:)", @"a@x.org", nil},
		{@"a@x.org,", @"a@x.org", nil},
		{@"<a@x.org> ; ", @"a@x.org", nil},
		{@"a@[IPv6:2001:db8::1]", @"a@[IPv6:2001:db8::1]", nil},
		{@"Ann@X.org <ann@x.org>", @"ann@x.org", @"Ann@X.org"},
		{@"a@X.ORG <a@x.org>", @"a@x.org", @"a@X.ORG"},
		{@"a@x.org\uFF1B", nil, nil},
		{@"Team\uFF1Aa@x.org", nil, nil},
		{@"\uFEFFa@x.org", nil, nil},
		{@"Ann <a@x\u200B.org>", nil, nil},
		{@"a@x.org(c)b", nil, nil},
		{@"Ann(x)Lee <a@x.org>", @"a@x.org", @"Ann(x)Lee"},
		{@"a\u00ADb@x.org", nil, nil},
		{@"a@x\u061C.org", nil, nil},
		{@"a@x.org\u200E", nil, nil},
		{@"\u202Ea@x.org", nil, nil},
		{@"<a@x\u2066.org>", nil, nil},
		{@"An\u00ADn\u200F\u202E\u2069 <a@x.org>", @"a@x.org", @"An\u00ADn\u200F\u202E\u2069"},
		{@"a\uFF20x.org <b@x.org>", @"b@x.org", @"a\uFF20x.org"},
		{@"a@x.org (Example, Ann)", @"a@x.org", nil},
		{@"<a@x.org> (Bob (b), \\) <c@x.org>)", @"a@x.org", nil},
		{@"\"A\\\", <B>\" <a@x.org> \r\n ", @"a@x.org", @"A\", <B>"},
	};
	if (![@"" respondsToSelector:@selector(emailAddressValue)]) { fprintf(stderr, "FAIL no emailAddressValue\n"); return 1; }
	int f = 0;
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		ECEmailAddress *value = [cases[i][0] emailAddressValue];
		NSString *address = [value simpleAddress], *name = [value displayName];
		if ((value != nil) != (cases[i][1] != nil) || (cases[i][1] && ![address isEqual:cases[i][1]]) ||
		    (cases[i][2] ? ![name isEqual:cases[i][2]] : name != nil) || [value emailAddressValue] != value) {
			fprintf(stderr, "FAIL emailAddressValue case %zu\n", i); ++f;
		}
	}
	static NSString *const texts[][2] = {
		{@"a@example.org", @"a@example.org"},
		{@"ann@x.org <ann@x.org>", @"\"ann@x.org\" <ann@x.org>"},
		{@"Ann Example <a@example.org>", @"Ann Example <a@example.org>"},
		{@"\"  Ann \" <a@example.org>", @"Ann <a@example.org>"},
		{@"\"   \" <a@example.org>", @"a@example.org"},
		{@"\"Example, \\\"Ann\\\"\" <a@example.org>", @"\"Example, \\\"Ann\\\"\" <a@example.org>"},
	};
	NSString *plain = @"no address here";
	if (![plain respondsToSelector:@selector(stringValue)] || [plain stringValue] != plain ||
	    ![ECEmailAddress instancesRespondToSelector:@selector(stringValue)]) {
		fprintf(stderr, "FAIL no stringValue\n"); return f + 1;
	}
	for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); ++i) {
		ECEmailAddress *value = [texts[i][0] emailAddressValue];
		if (![[value stringValue] isEqual:texts[i][1]] || ![[[value stringValue] emailAddressValue] isEqual:value]) {
			fprintf(stderr, "FAIL stringValue case %zu\n", i); ++f;
		}
	}
	ECEmailAddress *one = [@"Ann <A@Example.org>" emailAddressValue], *two = [@"Ann <a@example.org>" emailAddressValue];
	if (![one conformsToProtocol:@protocol(NSCopying)] || ![one isEqual:two] || [one hash] != [two hash] ||
	    ![[@{one: @"Ann"} objectForKey:two] isEqual:@"Ann"] || [one isEqual:[@"a@example.org" emailAddressValue]]) {
		fprintf(stderr, "FAIL an address as a dictionary key\n"); ++f;
	}
	return f;
}

int main(void)
{
	@autoreleasepool {
		if (check_address_values()) return 1;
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
		for (size_t i = 0; i < sizeof(kConstants) / sizeof(kConstants[0]); ++i) {
			const void *value = dlsym(h, kConstants[i].name);
			f += check_sym_owner((void *)value, hdr, kConstants[i].name);
			Dl_info info;
			unsigned long size = 0;
			const uint8_t *text = value && dladdr(value, &info) ? getsectiondata((const struct mach_header_64 *)info.dli_fbase, "__TEXT", "__const", &size) : NULL;
			if (!text || (const uint8_t *)value < text || (const uint8_t *)value >= text + size || memcmp(value, &kConstants[i].bytes, kConstants[i].size)) {
				fprintf(stderr, "FAIL constant %s\n", kConstants[i].name);
				++f;
			}
		}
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
		if (f != 0) { fprintf(stderr, "FAIL emailcore_test: %d\n", f); return 1; }
		printf("PASS: emailcore_test\n");
		return 0;
	}
}
