/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailCore/EmailCore.h>
#import <darling-stub-forwarding.h>
#import <EmailAddressing/EmailAddressing.h>
#include <errno.h>
#include <objc/runtime.h>

#if __has_feature(objc_arc)
#error "EmailCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

EMAILCORE_EXPORT NSString * const ECAccountCacheKeyEnabled = @"ECAccountCacheKeyEnabled";
EMAILCORE_EXPORT NSString * const ECAccountCacheKeyParentAccount = @"ECAccountCacheKeyParentAccount";
EMAILCORE_EXPORT NSString * const ECAuthSchemeAPOP = @"X-APOP";
EMAILCORE_EXPORT NSString * const ECAuthSchemeAppleToken = @"ATOKEN";
EMAILCORE_EXPORT NSString * const ECAuthSchemeAppleToken2 = @"ATOKEN2";
EMAILCORE_EXPORT NSString * const ECAuthSchemeClearText = @"";
EMAILCORE_EXPORT NSString * const ECAuthSchemeCramMD5 = @"CRAM-MD5";
EMAILCORE_EXPORT NSString * const ECAuthSchemeDigestMD5 = @"DIGEST-MD5";
EMAILCORE_EXPORT NSString * const ECAuthSchemeExternal = @"EXTERNAL";
EMAILCORE_EXPORT NSString * const ECAuthSchemeGSSAPI = @"GSSAPI";
EMAILCORE_EXPORT NSString * const ECAuthSchemeKPop = @"X-KPOP";
EMAILCORE_EXPORT NSString * const ECAuthSchemeKerberos4 = @"KERBEROS_V4";
EMAILCORE_EXPORT NSString * const ECAuthSchemeNTLM = @"NTLM";
EMAILCORE_EXPORT NSString * const ECAuthSchemeNoAuthentication = @"X-NONE";
EMAILCORE_EXPORT NSString * const ECAuthSchemeOAuth2 = @"XOAUTH2";
EMAILCORE_EXPORT NSString * const ECAuthenticationErrorDomain = @"ECAuthenticationErrorDomain";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeAPOP = @"X-APOP";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeCramMD5 = @"CRAM-MD5";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeDigestMD5 = @"DIGEST-MD5";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeGSSAPI = @"GSSAPI";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeKerberos4 = @"KERBEROS_V4";
EMAILCORE_EXPORT NSString * const ECAuthenticationSchemeNTLM = @"NTLM";
EMAILCORE_EXPORT NSString * const ECCMSErrorDomain = @"ECCMSErrorDomain";
EMAILCORE_EXPORT NSString * const ECCMSRecipientErrorsKey = @"ECCMS_Recipient";
EMAILCORE_EXPORT NSString * const ECDKIMMessageHeaderParseErrorDomain = @"ECDKIMMessageHeaderParseError";
EMAILCORE_EXPORT NSString * const ECDKIMVerifierErrorDomain = @"ECDKIMVerifier";
EMAILCORE_EXPORT NSString * const ECEmailAddressAttributedStringKey = @"ECEmailAddressAttributedStringKey";
EMAILCORE_EXPORT NSString * const ECGmailLabelDrafts = @"\\Drafts";
EMAILCORE_EXPORT NSString * const ECGmailLabelImportant = @"\\Important";
EMAILCORE_EXPORT NSString * const ECGmailLabelInbox = @"\\Inbox";
EMAILCORE_EXPORT NSString * const ECGmailLabelSent = @"\\Sent";
EMAILCORE_EXPORT NSString * const ECGmailLabelSpam = @"\\Spam";
EMAILCORE_EXPORT NSString * const ECGmailLabelStarred = @"\\Starred";
EMAILCORE_EXPORT NSString * const ECGmailLabelTrash = @"\\Trash";
EMAILCORE_EXPORT NSString * const ECHeaderAuthenticationResultPropertyTypeBody = @"body";
EMAILCORE_EXPORT NSString * const ECHeaderAuthenticationResultPropertyTypeHeader = @"header";
EMAILCORE_EXPORT NSString * const ECHeaderAuthenticationResultPropertyTypePolicy = @"policy";
EMAILCORE_EXPORT NSString * const ECHeaderAuthenticationResultPropertyTypeSMTP = @"smtp";
EMAILCORE_EXPORT NSString * const ECLocalActionReplayErrorDomain = @"ECLocalActionReplayErrorDomain";
EMAILCORE_EXPORT NSString * const ECMIMEDispositionAttachment = @"attachment";
EMAILCORE_EXPORT NSString * const ECMIMEDispositionInline = @"inline";
EMAILCORE_EXPORT NSString * const ECMIMEParameterAccessType = @"access-type";
EMAILCORE_EXPORT NSString * const ECMIMEParameterAutoArchive = @"x-mac-auto-archive";
EMAILCORE_EXPORT NSString * const ECMIMEParameterBoundary = @"boundary";
EMAILCORE_EXPORT NSString * const ECMIMEParameterCharset = @"charset";
EMAILCORE_EXPORT NSString * const ECMIMEParameterCreatorCode = @"x-mac-creator";
EMAILCORE_EXPORT NSString * const ECMIMEParameterDelSp = @"delsp";
EMAILCORE_EXPORT NSString * const ECMIMEParameterExpirationDate = @"expiration-date";
EMAILCORE_EXPORT NSString * const ECMIMEParameterFilename = @"filename";
EMAILCORE_EXPORT NSString * const ECMIMEParameterFilesize = @"filesize";
EMAILCORE_EXPORT NSString * const ECMIMEParameterFormat = @"format";
EMAILCORE_EXPORT NSString * const ECMIMEParameterHideExtension = @"x-mac-hide-extension";
EMAILCORE_EXPORT NSString * const ECMIMEParameterICloudImage = @"x-icloud-image";
EMAILCORE_EXPORT NSString * const ECMIMEParameterID = @"id";
EMAILCORE_EXPORT NSString * const ECMIMEParameterImageBytes = @"image-bytes";
EMAILCORE_EXPORT NSString * const ECMIMEParameterImageSize = @"image-size";
EMAILCORE_EXPORT NSString * const ECMIMEParameterMICAlg = @"micalg";
EMAILCORE_EXPORT NSString * const ECMIMEParameterMethod = @"method";
EMAILCORE_EXPORT NSString * const ECMIMEParameterMimeType = @"mimeType";
EMAILCORE_EXPORT NSString * const ECMIMEParameterName = @"name";
EMAILCORE_EXPORT NSString * const ECMIMEParameterNumber = @"number";
EMAILCORE_EXPORT NSString * const ECMIMEParameterPreserveFidelity = @"x-mac-preserve-fidelity";
EMAILCORE_EXPORT NSString * const ECMIMEParameterProtocol = @"protocol";
EMAILCORE_EXPORT NSString * const ECMIMEParameterRemoteICloudImage = @"remote-icloud-image";
EMAILCORE_EXPORT NSString * const ECMIMEParameterRemoteImage = @"remote-image";
EMAILCORE_EXPORT NSString * const ECMIMEParameterReportType = @"report-type";
EMAILCORE_EXPORT NSString * const ECMIMEParameterSMIMEType = @"smime-type";
EMAILCORE_EXPORT NSString * const ECMIMEParameterSize = @"size";
EMAILCORE_EXPORT NSString * const ECMIMEParameterStartPart = @"start";
EMAILCORE_EXPORT NSString * const ECMIMEParameterTotal = @"total";
EMAILCORE_EXPORT NSString * const ECMIMEParameterType = @"type";
EMAILCORE_EXPORT NSString * const ECMIMEParameterTypeCode = @"x-mac-type";
EMAILCORE_EXPORT NSString * const ECMIMEParameterUNIXMode = @"x-unix-mode";
EMAILCORE_EXPORT NSString * const ECMIMEParameterURL = @"url";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeAlternative = @"alternative";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeAppleDouble = @"appledouble";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeAppleFile = @"applefile";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeBasic = @"basic";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeCalendar = @"calendar";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeDeliveryStatus = @"delivery-status";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeDigest = @"digest";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeDirectory = @"directory";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeEarthlinkXML = @"earthlink-xml";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeEnriched = @"enriched";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeExternalBody = @"external-body";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeFolder = @"vnd.apple.folder";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeGIF = @"gif";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeHTML = @"html";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeJPEG = @"jpeg";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeMPEG = @"mpeg";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeMixed = @"mixed";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeOctetStream = @"octet-stream";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePDF = @"pdf";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePKCS7MIME = @"pkcs7-mime";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePKCSSignature = @"pkcs7-signature";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePNG = @"png";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePartial = @"partial";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePlain = @"plain";
EMAILCORE_EXPORT NSString * const ECMIMESubtypePostScript = @"postscript";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeRFC822 = @"rfc822";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeRelated = @"related";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeReport = @"report";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeSigned = @"signed";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeTIFF = @"tiff";
EMAILCORE_EXPORT NSString * const ECMIMESubtypeZip = @"zip";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncoding7Bit = @"7bit";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncoding8Bit = @"8bit";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncodingBase64 = @"base64";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncodingBinary = @"binary";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncodingMSUUEncode = @"uuencode";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncodingQuotedPrintable = @"quoted-printable";
EMAILCORE_EXPORT NSString * const ECMIMETransferEncodingUUEncode = @"x-uuencode";
EMAILCORE_EXPORT NSString * const ECMIMETypeApplication = @"application";
EMAILCORE_EXPORT NSString * const ECMIMETypeAudio = @"audio";
EMAILCORE_EXPORT NSString * const ECMIMETypeImage = @"image";
EMAILCORE_EXPORT NSString * const ECMIMETypeMessage = @"message";
EMAILCORE_EXPORT NSString * const ECMIMETypeMultipart = @"multipart";
EMAILCORE_EXPORT NSString * const ECMIMETypeText = @"text";
EMAILCORE_EXPORT NSString * const ECMIMETypeVideo = @"video";
EMAILCORE_EXPORT NSString * const ECMIMEValueASCII = @"us-ascii";
EMAILCORE_EXPORT NSString * const ECMIMEValueAuthEnvelopedData = @"authEnveloped-data";
EMAILCORE_EXPORT NSString * const ECMIMEValueDeliveryStatus = @"delivery-status";
EMAILCORE_EXPORT NSString * const ECMIMEValueEnvelopedData = @"enveloped-data";
EMAILCORE_EXPORT NSString * const ECMIMEValueFlowed = @"flowed";
EMAILCORE_EXPORT NSString * const ECMIMEValueLocalFile = @"local-file";
EMAILCORE_EXPORT NSString * const ECMIMEValueSHA256 = @"sha-256";
EMAILCORE_EXPORT NSString * const ECMIMEValueSignatureProtocol = @"application/pkcs7-signature";
EMAILCORE_EXPORT NSString * const ECMIMEValueSignedData = @"signed-data";
EMAILCORE_EXPORT NSString * const ECMIMEValueURL = @"url";
EMAILCORE_EXPORT NSString * const ECMIMEVersion1_0 = @"1.0";
EMAILCORE_EXPORT NSString * const ECMailAccountsDidChangeNotification = @"ECMailAccountsChangedNotification";
EMAILCORE_EXPORT NSString * const ECMailAccountsDidChangeNotificationAccountsNeedInitializationKey = @"ECMailAccountInitialization";
EMAILCORE_EXPORT NSString * const ECMailAccountsDidChangeNotificationKeyAccountIdentifiers = @"identifiersOfDisplayedAccounts";
EMAILCORE_EXPORT NSString * const ECMailAccountsDidChangeNotificationKeyPreviousAccountIdentifiers = @"identifiersOfPreviouslyDisplayedAccounts";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyAccountDirectoryTildeAbbreviatedPath = @"AccountDirectoryTildeAbbreviatedPath";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyArchiveMailboxName = @"ArchiveMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyBigMessageWarningSize = @"BigMessageWarningSize";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyCompactWhenClosingMailboxes = @"CompactWhenClosingMailboxes";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDateOfLastSync = @"DateOfLastSync";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDaysAfterDownloadToDeleteMessagesFromServer = @"DaysAfterDownloadToDeleteMessagesFromServer";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDaysBetweenSyncs = @"DaysBetweenSyncs";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDeleteMessagesInPlace = @"DeleteMessagesInPlace";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDeletionPolicy = @"DeletionPolicy";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyDraftsMailboxName = @"DraftsMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyFolderHierarchySyncState = @"FolderHierarchySyncState";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasNotFinishedFirstTimeSync = @"HasNotFinishedFirstTimeSync";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedAllMailMailbox = @"HasServerDefinedAllMailMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedArchiveMailbox = @"HasServerDefinedArchiveMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedDraftsMailbox = @"HasServerDefinedDraftsMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedJunkMailbox = @"HasServerDefinedJunkMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedSentMailbox = @"HasServerDefinedSentMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyHasServerDefinedTrashMailbox = @"HasServerDefinedTrashMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyIgnoreServerDefinedArchiveMailbox = @"IgnoreServerDefinedArchiveMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyIgnoreServerDefinedDraftsMailbox = @"IgnoreServerDefinedDraftsMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyIgnoreServerDefinedJunkMailbox = @"IgnoreServerDefinedJunkMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyIgnoreServerDefinedSentMailbox = @"IgnoreServerDefinedSentMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyIgnoreServerDefinedTrashMailbox = @"IgnoreServerDefinedTrashMailbox";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyInboxMailboxName = @"InboxMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyJournalMailboxName = @"JournalMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyJunkMailboxName = @"JunkMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyNeedsGmailLabelsCleanup = @"NeedsGmailLabelsCleanup";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyNotesMailboxName = @"NotesMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyNumberOfDaysToKeepJunk = @"NumberOfDaysToKeepJunk";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyNumberOfDaysToKeepTrash = @"NumberOfDaysToKeepTrash";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyOutboxMailboxName = @"OutboxMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyQueriedUserToSetPathPrefix = @"QueriedUserToSetPathPrefix";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertySentMessagesMailboxName = @"SentMessagesMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyShouldUseGmailLabelStores = @"ShouldUseGmailLabelStores";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyToDosMailboxName = @"ToDosMailboxName";
EMAILCORE_EXPORT NSString * const ECMailDataclassPropertyTrashMailboxName = @"TrashMailboxName";
EMAILCORE_EXPORT NSString * const ECMessageBodyHTMLParserErrorDomain = @"ECMessageBodyHTMLParserErrorDomain";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyAttachments = @"attachments";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyAuthenticationResults = @"authentication-results";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyAutoSubmitted = @"auto-submitted";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyBCC = @"bcc";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyBIMIIndicator = @"bimi-indicator";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyBIMILocation = @"bimi-location";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyCC = @"cc";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentDescription = @"content-description";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentDisposition = @"content-disposition";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentID = @"content-id";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentLanguage = @"content-language";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentLocation = @"content-location";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentTransferEncoding = @"content-transfer-encoding";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyContentType = @"content-type";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyDKIMSignature = @"dkim-signature";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyDate = @"date";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyFrom = @"from";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyHMEAddress = @"x-icloud-hme";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyHMEDraft = @"x-apple-hme-draft";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyHMEReplyAddress = @"x-apple-hme-reply-address";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyImageArchiveURL = @"image-archive-url";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyInReplyTo = @"in-reply-to";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyListID = @"list-id";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyListUnsubscribe = @"list-unsubscribe";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyListUnsubscribePost = @"list-unsubscribe-post";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyMIMEVersion = @"mime-version";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyMessageID = @"message-id";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyReceived = @"received";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyReferences = @"references";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyRemoteAttachmentURL = @"remote-attachment-url";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyReplyTo = @"reply-to";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyResentCC = @"resent-cc";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyResentDate = @"resent-date";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyResentFrom = @"resent-from";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyResentMessageID = @"resent-message-id";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyResentTo = @"resent-to";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeySubject = @"subject";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyTo = @"to";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyUserAgent = @"user-agent";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXAppleUUID = @"x-apple-uuid";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXAppleUnsubscribe = @"x-apple-unsubscribe";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXBIMIIndicatorHash = @"x-bimi-indicator-hash";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXMailer = @"x-mailer";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXNotifyThread = @"x-apple-notify-thread";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXPriority = @"x-priority";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXSMIMEEncrypt = @"x-apple-message-smime-encrypt";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXSMIMEOriginalMessageEncrypted = @"x-apple-message-smime-original-message-encrypted";
EMAILCORE_EXPORT NSString * const ECMessageHeaderKeyXUniversallyUniqueIdentifier = @"x-universally-unique-identifier";
EMAILCORE_EXPORT NSString * const ECMessagePropertyNumberOfAttachments = @"ECMessagePropertyNumberOfAttachments";
EMAILCORE_EXPORT NSString * const ECMessagePropertySubject = @"ECMessagePropertySubject";
EMAILCORE_EXPORT NSString * const ECMessagePropertySummary = @"ECMessagePropertySummary";
EMAILCORE_EXPORT NSString * const ECSASLMechanismAppleToken = @"ATOKEN";
EMAILCORE_EXPORT NSString * const ECSASLMechanismAppleToken2 = @"ATOKEN2";
EMAILCORE_EXPORT NSString * const ECSASLMechanismCramMD5 = @"CRAM-MD5";
EMAILCORE_EXPORT NSString * const ECSASLMechanismDigestMD5 = @"DIGEST-MD5";
EMAILCORE_EXPORT NSString * const ECSASLMechanismExternal = @"EXTERNAL";
EMAILCORE_EXPORT NSString * const ECSASLMechanismGSSAPI = @"GSSAPI";
EMAILCORE_EXPORT NSString * const ECSASLMechanismLogin = @"LOGIN";
EMAILCORE_EXPORT NSString * const ECSASLMechanismNTLM = @"NTLM";
EMAILCORE_EXPORT NSString * const ECSASLMechanismOAuth2 = @"XOAUTH2";
EMAILCORE_EXPORT NSString * const ECSASLMechanismPlain = @"PLAIN";
EMAILCORE_EXPORT NSString * const ECSASLMechanismPlainClientToken = @"PLAIN-CLIENTTOKEN";
EMAILCORE_EXPORT NSString * const ECTagValueListErrorDomain = @"ECTagValueListErrorDomain";
EMAILCORE_EXPORT NSString * const ECWhiteMailboxNameGmail = @"[Gmail]";
EMAILCORE_EXPORT NSString * const ECWhiteMailboxNameGoogleMail = @"[GoogleMail]";
EMAILCORE_EXPORT NSString * const ECWhiteMailboxNameGoogleSpaceMail = @"[Google Mail]";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define EMAILCORE_STUB_FN(fn) EMAILCORE_EXPORT void *fn(void) { return NULL; }
EMAILCORE_STUB_FN(ECAllowNetworkActivityButLog)
EMAILCORE_STUB_FN(ECAssertNetworkActivityAllowed)
EMAILCORE_STUB_FN(ECBeginDisallowingNetworkActivity)
EMAILCORE_STUB_FN(ECBytesInEncodingCanBeConcatenated)
EMAILCORE_STUB_FN(ECConvertCharacterSetNameToEncoding)
EMAILCORE_STUB_FN(ECConvertEncodingToCharacterSetName)
EMAILCORE_EXPORT const int64_t ECDefaultNumberOfDaysToKeepJunk = -1;
EMAILCORE_EXPORT const int64_t ECDefaultNumberOfDaysToKeepTrash = -1;
EMAILCORE_STUB_FN(ECEncodingIsASCIISuperset)
EMAILCORE_STUB_FN(ECEndDisallowingNetworkActivity)
EMAILCORE_STUB_FN(ECFindHTMLEntity)
EMAILCORE_STUB_FN(ECGetNextHeaderFromData)
EMAILCORE_STUB_FN(ECGetNextHeaderFromDataInRange)
EMAILCORE_STUB_FN(ECNSStringFromMailboxMailboxType)
EMAILCORE_STUB_FN(ECNetworkAllowedLog)
EMAILCORE_STUB_FN(ECPrettyDescriptionFromMailboxType)
EMAILCORE_STUB_FN(ECSMIMELog)
EMAILCORE_STUB_FN(_ECBeginAllowingMainThreadNetworking)
EMAILCORE_STUB_FN(_ECEndAllowingMainThreadNetworking)
EMAILCORE_STUB_FN(_ECIsNetworkActivityAllowed)
EMAILCORE_STUB_FN(_ef_log_ECCMSEncoder)
EMAILCORE_STUB_FN(_ef_log_ECDKIMCryptoUtil)
EMAILCORE_STUB_FN(_ef_log_ECDKIMVerifier)
EMAILCORE_STUB_FN(_ef_log_ECHeaderAuthenticationResults)
EMAILCORE_STUB_FN(_ef_log_ECMessageBodyParser)
EMAILCORE_STUB_FN(_ef_log_ECTagValueList)
#undef EMAILCORE_STUB_FN

static inline void EmailCoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EMAILCORE_FWD_CLASS(Cls) \
	EMAILCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailCoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailCoreForwardInvocation(self, inv); } \
	@end

EMAILCORE_FWD_CLASS(ECAccount)
EMAILCORE_FWD_CLASS(ECAccountFactory)
EMAILCORE_FWD_CLASS(ECAccountsObserver)
EMAILCORE_FWD_CLASS(ECAuthScheme)
EMAILCORE_FWD_CLASS(ECAuthenticationScheme)
EMAILCORE_FWD_CLASS(ECBIMIInfo)
EMAILCORE_FWD_CLASS(ECCMSDecoder)
EMAILCORE_FWD_CLASS(ECCMSEncoder)
EMAILCORE_FWD_CLASS(ECCMSRecipient)
EMAILCORE_FWD_CLASS(ECDKIMCryptoUtil)
EMAILCORE_FWD_CLASS(ECDKIMMessageHeader)
EMAILCORE_FWD_CLASS(ECDKIMPublicKey)
EMAILCORE_FWD_CLASS(ECDKIMServerStatement)
EMAILCORE_FWD_CLASS(ECDKIMVerifiableMessage)
EMAILCORE_FWD_CLASS(ECDKIMVerificationContext)
EMAILCORE_FWD_CLASS(ECDKIMVerifier)
EMAILCORE_FWD_CLASS(ECDMARCVerifier)
EMAILCORE_FWD_CLASS(ECDNSClient)
EMAILCORE_FWD_CLASS(ECEmailAddress)
EMAILCORE_FWD_CLASS(ECEmailAddressComponents)
EMAILCORE_FWD_CLASS(ECEmailAddressLists)
EMAILCORE_FWD_CLASS(ECEmailAddressParser)
EMAILCORE_FWD_CLASS(ECEmailCoreFramework)
EMAILCORE_FWD_CLASS(ECEncodedWordDecoder)
EMAILCORE_FWD_CLASS(ECEncodedWordEncoder)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageActionResultsBuilder)
EMAILCORE_FWD_CLASS(ECHTMLStringAndMIMECharset)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResultProperty)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResultStatement)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResults)
EMAILCORE_FWD_CLASS(ECIDNADecoder)
EMAILCORE_FWD_CLASS(ECIDNAEncoder)
EMAILCORE_FWD_CLASS(ECIMAPAppendInfo)
EMAILCORE_FWD_CLASS(ECIMAPCopyInfo)
EMAILCORE_FWD_CLASS(ECLocalActionReplayer)
EMAILCORE_FWD_CLASS(ECLocalMessageAction)
EMAILCORE_FWD_CLASS(ECLocalMessageActionID)
EMAILCORE_FWD_CLASS(ECLocalMessageActionResults)
EMAILCORE_FWD_CLASS(ECMessageAuthenticationResult)
EMAILCORE_FWD_CLASS(ECMessageAuthenticator)
EMAILCORE_FWD_CLASS(ECMessageBodyElement)
EMAILCORE_FWD_CLASS(ECMessageBodyParserObject)
EMAILCORE_FWD_CLASS(ECMessageBodyParsingUtils)
EMAILCORE_FWD_CLASS(ECMessageBodyStringAccumulator)
EMAILCORE_FWD_CLASS(ECMessageFlagChange)
EMAILCORE_FWD_CLASS(ECMessageFlags)
EMAILCORE_FWD_CLASS(ECNWActivity)
EMAILCORE_FWD_CLASS(ECPriceFormattingThresholds)
EMAILCORE_FWD_CLASS(ECRawMessageHeader)
EMAILCORE_FWD_CLASS(ECRawMessageHeaders)
EMAILCORE_FWD_CLASS(ECSASLAuthenticator)
EMAILCORE_FWD_CLASS(ECSASLClient)
EMAILCORE_FWD_CLASS(ECSecureMIMETrustEvaluation)
EMAILCORE_FWD_CLASS(ECServerMessage)
EMAILCORE_FWD_CLASS(ECSignatureInfo)
EMAILCORE_FWD_CLASS(ECSubject)
EMAILCORE_FWD_CLASS(ECSubjectParser)
EMAILCORE_FWD_CLASS(ECTagValueList)
EMAILCORE_FWD_CLASS(ECTransferMessageActionItem)
EMAILCORE_FWD_CLASS(_ECBIMIHeaderParser)
EMAILCORE_FWD_CLASS(_ECHeaderAuthenticationResultsParser)
EMAILCORE_FWD_CLASS(_ECMessageBodyConsumableNewline)
EMAILCORE_FWD_CLASS(_ECParsedHTMLNode)
EMAILCORE_FWD_CLASS(_ECSVGProfileExtractor)
EMAILCORE_FWD_CLASS(_ECSubjectFormatterContext)
EMAILCORE_FWD_CLASS(ECAPOPAuthScheme)
EMAILCORE_FWD_CLASS(ECAngleBracketIDHash)
EMAILCORE_FWD_CLASS(ECAppleToken2AuthScheme)
EMAILCORE_FWD_CLASS(ECAppleTokenAuthScheme)
EMAILCORE_FWD_CLASS(ECCramMD5AuthScheme)
EMAILCORE_FWD_CLASS(ECDigestMD5AuthScheme)
EMAILCORE_FWD_CLASS(ECEmailAddressFormatter)
EMAILCORE_FWD_CLASS(ECExchangeAccount)
EMAILCORE_FWD_CLASS(ECExternalAuthScheme)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageAction)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageActionResults)
EMAILCORE_FWD_CLASS(ECFlagChangeUndownloadedMessageAction)
EMAILCORE_FWD_CLASS(ECGSSAPIAuthScheme)
EMAILCORE_FWD_CLASS(ECGmailLabelChangeReplayer)
EMAILCORE_FWD_CLASS(ECIMAPAccount)
EMAILCORE_FWD_CLASS(ECIMAPFlagChangeActionReplayer)
EMAILCORE_FWD_CLASS(ECIMAPFlagChangeUndownloadedActionReplayer)
EMAILCORE_FWD_CLASS(ECLabelChangeMessageAction)
EMAILCORE_FWD_CLASS(ECMessageBodyParser)
EMAILCORE_FWD_CLASS(ECMessageBodySubparser)
EMAILCORE_FWD_CLASS(ECNTLMAuthScheme)
EMAILCORE_FWD_CLASS(ECOAuth2AuthScheme)
EMAILCORE_FWD_CLASS(ECPOPAccount)
EMAILCORE_FWD_CLASS(ECPlainAuthScheme)
EMAILCORE_FWD_CLASS(ECSMTPAccount)
EMAILCORE_FWD_CLASS(ECSubjectFormatter)
EMAILCORE_FWD_CLASS(ECTransferActionReplayer)
EMAILCORE_FWD_CLASS(ECTransferMessageAction)
EMAILCORE_FWD_CLASS(ECTransferMessageActionResults)
EMAILCORE_FWD_CLASS(ECTransferUndownloadedActionIMAPReplayer)
EMAILCORE_FWD_CLASS(ECTransferUndownloadedMessageAction)
EMAILCORE_FWD_CLASS(_ECMessageBodyHTMLElement)
EMAILCORE_FWD_CLASS(_ECParsedHTMLTag)
EMAILCORE_FWD_CLASS(_ECParsedHTMLText)
EMAILCORE_FWD_CLASS(ECMessageBodyHTMLParser)
EMAILCORE_FWD_CLASS(ECMessageBodyOriginalTextSubparser)
EMAILCORE_FWD_CLASS(ECTransferActionIMAPReplayer)

#undef EMAILCORE_FWD_CLASS

// C0, DEL, C1 and the line and paragraph separators. Format characters, as the joiners in names, are not meant.
static BOOL isControlOrLineBreak(unichar c)
{
	return c < 0x20 || (c >= 0x7f && c <= 0x9f) || c == 0x2028 || c == 0x2029;
}

// The text before the "<" of the address, without the quotes around it and without line breaks, or nil.
static NSString *displayNameOf(NSString *full)
{
	NSRange angle = [EAEmailAddressParser angleRangeInFullAddress:full];
	if (angle.location == NSNotFound) return nil;
	NSString *name = [[full substringToIndex:angle.location] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
	if (name.length >= 2 && [name hasPrefix:@"\""] && [name hasSuffix:@"\""]) {
		name = [name substringWithRange:NSMakeRange(1, name.length - 2)];
		name = [name stringByReplacingOccurrencesOfString:@"\\\"" withString:@"\""];
		name = [name stringByReplacingOccurrencesOfString:@"\\\\" withString:@"\\"];
	}
	NSMutableString *clean = [NSMutableString stringWithString:name];
	for (NSUInteger i = 0; i < clean.length; ++i) {
		if (isControlOrLineBreak([clean characterAtIndex:i])) [clean replaceCharactersInRange:NSMakeRange(i, 1) withString:@" "];
	}
	// Again: quotes can hold white space at their ends, which a second parse of the string value would lose.
	name = [clean stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
	return name.length ? name : nil;
}

// Whether nothing around the address in angle brackets (angle, or NSNotFound without one) could hold another one. Outside
// quotes and comments: no comma, semicolon or angle bracket before it and only white space after it. In any text, quotes
// and comments are closed, as an open comment would hide what follows it.
static BOOL isAloneInText(NSString *full, NSRange angle)
{
	BOOL quoted = NO, escaped = NO;
	NSUInteger depth = 0;
	for (NSUInteger i = 0; i < full.length; ++i) {
		if (angle.location != NSNotFound && NSLocationInRange(i, angle)) continue;
		unichar c = [full characterAtIndex:i];
		if (escaped) { escaped = NO; continue; }
		if (c == '\\' && (quoted || depth)) { escaped = YES; continue; }
		if (quoted) { quoted = c != '"'; continue; }
		if (c == '(') { ++depth; continue; }
		if (depth) { if (c == ')') --depth; continue; }
		if (angle.location != NSNotFound && i > angle.location) {
			if (![[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:c]) return NO;
		} else if (c == '"') {
			quoted = YES;
		} else if (angle.location != NSNotFound && (c == ',' || c == ';' || c == '<' || c == '>')) {
			return NO;
		}
	}
	return !quoted && !escaped && !depth;
}

// One address: no control character, no white space, comma, semicolon or angle bracket outside quotes, closed
// quotes, and one "@" with text on both sides.
static BOOL isSingleAddress(NSString *address)
{
	BOOL quoted = NO, escaped = NO;
	NSUInteger length = address.length, at = NSNotFound;
	for (NSUInteger i = 0; i < length; ++i) {
		unichar c = [address characterAtIndex:i];
		if (isControlOrLineBreak(c)) return NO;
		if (escaped) { escaped = NO; continue; }
		if (quoted && c == '\\') { escaped = YES; continue; }
		if (c == '"') { quoted = !quoted; continue; }
		if (quoted) continue;
		if (c == ',' || c == ';' || c == '<' || c == '>' || [[NSCharacterSet whitespaceCharacterSet] characterIsMember:c]) return NO;
		if (c == '@') {
			if (at != NSNotFound) return NO;
			at = i;
		}
	}
	return !quoted && at != NSNotFound && at > 0 && at + 1 < length;
}

static NSString *lowercaseASCII(NSString *string)
{
	NSMutableString *lower = [NSMutableString stringWithString:string];
	for (NSUInteger i = 0; i < lower.length; ++i) {
		unichar c = [lower characterAtIndex:i];
		if (c >= 'A' && c <= 'Z') [lower replaceCharactersInRange:NSMakeRange(i, 1) withString:[NSString stringWithFormat:@"%c", c - 'A' + 'a']];
	}
	return lower;
}

@implementation ECEmailAddress (Parsing)
- (NSString *)simpleAddress { return objc_getAssociatedObject(self, @selector(simpleAddress)); }
- (NSString *)displayName { return objc_getAssociatedObject(self, @selector(displayName)); }
- (ECEmailAddress *)emailAddressValue { return self; }

// "Name <address>", or the address alone; built from the checked parts, not from the text that was parsed.
- (NSString *)stringValue
{
	NSString *address = self.simpleAddress, *name = self.displayName;
	if (!name || !address) return address;
	if ([name rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"()<>[]:;@\\,.\""]].location != NSNotFound) {
		name = [name stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"];
		name = [name stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""];
		name = [NSString stringWithFormat:@"\"%@\"", name];
	}
	return [NSString stringWithFormat:@"%@ <%@>", name, address];
}
// Immutable, so it is its own copy.
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }

// An object without an address is equal only to itself.
- (BOOL)isEqual:(id)object
{
	if (self == object) return YES;
	if (![object isKindOfClass:[ECEmailAddress class]]) return NO;
	ECEmailAddress *other = object;
	if (!self.simpleAddress || !other.simpleAddress) return NO;
	return [lowercaseASCII(self.simpleAddress) isEqualToString:lowercaseASCII(other.simpleAddress)] &&
		(self.displayName == other.displayName || [self.displayName isEqualToString:other.displayName]);
}

- (NSUInteger)hash
{
	NSString *address = self.simpleAddress;
	return address ? [lowercaseASCII(address) hash] ^ [self.displayName hash] : (NSUInteger)self >> 4;
}
@end

@implementation NSString (DarlingEmailAddress)
- (NSString *)stringValue { return self; }

- (ECEmailAddress *)emailAddressValue
{
	NSString *address = [EAEmailAddressParser rawAddressFromFullAddress:self];
	if (!address || !isSingleAddress(address) || !isAloneInText(self, [EAEmailAddressParser angleRangeInFullAddress:self])) return nil;
	ECEmailAddress *value = [[[ECEmailAddress alloc] init] autorelease];
	objc_setAssociatedObject(value, @selector(simpleAddress), address, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(value, @selector(displayName), displayNameOf(self), OBJC_ASSOCIATION_COPY);
	return value;
}
@end
