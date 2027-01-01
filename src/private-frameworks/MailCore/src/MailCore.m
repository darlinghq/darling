/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailCore/MailCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <objc/runtime.h>

#if __has_feature(objc_arc)
#error "MailCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAILCORE_EXPORT NSString * const DefaultsKeyUserOptedIntoAttachmentSending = @"UserOptedIntoAttachmentSending";
MAILCORE_EXPORT NSString * const ECMessageHeaderKeyReceivedSpf = @"received-spf";
MAILCORE_EXPORT NSString * const MCAccountBecameReachableNotification = @"AccountBecameReachableNotification";
MAILCORE_EXPORT NSString * const MCAccountTypeEWS = @"Exchange";
MAILCORE_EXPORT NSString * const MCAccountTypeIMAP = @"IMAP";
MAILCORE_EXPORT NSString * const MCAccountTypePOP = @"POP";
MAILCORE_EXPORT NSString * const MCAccountTypeSMTP = @"SMTP";
MAILCORE_EXPORT NSString * const MCArchiveNameMailDropImages = @"Images.zip";
MAILCORE_EXPORT NSString * const MCAttachmentDidFinishReadingNotification = @"MessageAttachmentDidFinishReading";
MAILCORE_EXPORT NSString * const MCCIDURLProtocolScheme = @"cid";
MAILCORE_EXPORT NSString * const MCCompositeImageNSCompositeOperationKey = @"CompositeImageNSCompositeOperation";
MAILCORE_EXPORT NSString * const MCCompositeImageNSImageKey = @"CompositeImageNSImage";
MAILCORE_EXPORT NSString * const MCCompositeImageNSRectKey = @"CompositeImageNSRect";
MAILCORE_EXPORT NSString * const MCContactsManagerDidChangeContactsNotification = @"MCContactsManagerDidChangeContactsNotification";
MAILCORE_EXPORT NSString * const MCConversationAlgorithmTracerIdentifier = @"com.apple.mail.threads";
MAILCORE_EXPORT NSString * const MCDefaultsKeyAutoSelectFont = @"AutoSelectFont";
MAILCORE_EXPORT NSString * const MCDefaultsKeyColorQuotedText = @"ColorQuoterColorIncoming";
MAILCORE_EXPORT NSString * const MCDefaultsKeyCustomHeaders = @"CustomHeaders";
MAILCORE_EXPORT NSString * const MCDefaultsKeyHeaderDetail = @"HeaderDetail";
MAILCORE_EXPORT NSString * const MCDefaultsKeyLogBodyHash = @"LogBodyHash";
MAILCORE_EXPORT NSString * const MCDefaultsKeyQuotingColorList = @"ColorQuoterColorList";
MAILCORE_EXPORT NSString * const MCDirectoryNameSavedAttachments = @"com.apple.mail.SavedAttachment";
MAILCORE_EXPORT NSString * const MCDisplayNameDidChangeNotification = @"MCDisplayNameDidChangeNotification";
MAILCORE_EXPORT NSString * const MCErrorKeyExpirationDate = @"ExpirationDate";
MAILCORE_EXPORT NSString * const MCErrorKeySMIMESignerStatus = @"SMIMESignerStatus";
MAILCORE_EXPORT NSString * const MCErrorKeySMIMETrustEvaluation = @"SMIMETrustEvaluation";
MAILCORE_EXPORT NSString * const MCErrorKeyServerResponse = @"ServerResponse";
MAILCORE_EXPORT NSString * const MCExchangeMessageTracerIdentifier = @"com.apple.exchange.mail";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyArchiveData = @"archiveData";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyArchiveType = @"archiveType";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyChildren = @"children";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyData = @"data";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyDestination = @"dest";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyFileAttributes = @"attrs";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyIcon = @"icon";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyName = @"name";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyPartNumber = @"partNumber";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyPlaceholder = @"placeholder";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyPrivateData = @"fileWrapper";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyRemoteURL = @"remote url";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyRemotelyAccessed = @"remotely accessed";
MAILCORE_EXPORT NSString * const MCFileWrapperKeyType = @"type";
MAILCORE_EXPORT NSString * const MCFlagKeyColorWasSetManually = @"MessageColorWasSetManually";
MAILCORE_EXPORT NSString * const MCFlagKeyDeleted = @"MessageIsDeleted";
MAILCORE_EXPORT NSString * const MCFlagKeyDraft = @"MessageIsDraft";
MAILCORE_EXPORT NSString * const MCFlagKeyEncrypted = @"MessageIsEncrypted";
MAILCORE_EXPORT NSString * const MCFlagKeyEncryptedByExtension = @"MessageEncryptedByExtension";
MAILCORE_EXPORT NSString * const MCFlagKeyFlagChangeReason = @"MessageFlagChangeReason";
MAILCORE_EXPORT NSString * const MCFlagKeyFlagColor = @"MessageFlagColor";
MAILCORE_EXPORT NSString * const MCFlagKeyFlagged = @"MessageIsFlagged";
MAILCORE_EXPORT NSString * const MCFlagKeyFontSizeDelta = @"MessageFontSizeDelta";
MAILCORE_EXPORT NSString * const MCFlagKeyForwarded = @"MessageWasForwarded";
MAILCORE_EXPORT NSString * const MCFlagKeyHighlightTextInTOC = @"MessageHighlightTextInTOC";
MAILCORE_EXPORT NSString * const MCFlagKeyIsJunk = @"MessageIsJunk";
MAILCORE_EXPORT NSString * const MCFlagKeyIsNotJunk = @"MessageIsNotJunk";
MAILCORE_EXPORT NSString * const MCFlagKeyIsPartial = @"MessageIsPartial";
MAILCORE_EXPORT NSString * const MCFlagKeyJunkMailLevel = @"MessageJunkMailLevel";
MAILCORE_EXPORT NSString * const MCFlagKeyJunkMailLevelRecorded = @"MessageJunkMailLevelRecorded";
MAILCORE_EXPORT NSString * const MCFlagKeyMailDropPlaceholderMessage = @"MessageMailDropPlaceholderMessage";
MAILCORE_EXPORT NSString * const MCFlagKeyMessageColor = @"MessageColor";
MAILCORE_EXPORT NSString * const MCFlagKeyMessageColorHasBeenEvaluated = @"MessageColorHasBeenEvaluated";
MAILCORE_EXPORT NSString * const MCFlagKeyMessageHasBeenViewed = @"MessageHasBeenViewed";
MAILCORE_EXPORT NSString * const MCFlagKeyMessageViewedDate = @"MessageViewedDate";
MAILCORE_EXPORT NSString * const MCFlagKeyNumberOfAttachments = @"MessageNumberOfAttachments";
MAILCORE_EXPORT NSString * const MCFlagKeyParentalControlState = @"MessageParentalControlState";
MAILCORE_EXPORT NSString * const MCFlagKeyPartsHaveBeenCached = @"MessagePartsHaveBeenCached";
MAILCORE_EXPORT NSString * const MCFlagKeyPriorityLevel = @"MessagePriorityLevel";
MAILCORE_EXPORT NSString * const MCFlagKeyRead = @"MessageIsRead";
MAILCORE_EXPORT NSString * const MCFlagKeyRedirected = @"MessageWasRedirected";
MAILCORE_EXPORT NSString * const MCFlagKeyReplied = @"MessageWasRepliedTo";
MAILCORE_EXPORT NSString * const MCFlagKeySigned = @"MessageIsSigned";
MAILCORE_EXPORT NSString * const MCFlagKeySignedByExtension = @"MessageSignedByExtension";
MAILCORE_EXPORT NSString * const MCFlagKeyTouchedByCleanup = @"MessageIsTouchedByCleanup";
MAILCORE_EXPORT NSString * const MCFlagKeyWasActedOnByExtension = @"MessageWasActedOnByExtension";
MAILCORE_EXPORT NSString * const MCFullScreenComposeFinishedIdentifier = @"com.apple.mail.fullScreenComposeFinished";
MAILCORE_EXPORT NSString * const MCHeaderDictionaryKeyLabel = @"label";
MAILCORE_EXPORT NSString * const MCHeaderDictionaryKeyOrderedKeys = @"ordered keys";
MAILCORE_EXPORT NSString * const MCHeaderDictionaryKeyValueList = @"value list";
MAILCORE_EXPORT NSString * const MCHeaderDictionaryKeyValueString = @"value string";
MAILCORE_EXPORT NSString * const MCHeaderKeyComments = @"comments";
MAILCORE_EXPORT NSString * const MCHeaderKeyFlag = @"Flag";
MAILCORE_EXPORT NSString * const MCHeaderKeyKeywords = @"keywords";
MAILCORE_EXPORT NSString * const MCHeaderKeyResentBcc = @"resent-bcc";
MAILCORE_EXPORT NSString * const MCHeaderKeyResentSender = @"resent-sender";
MAILCORE_EXPORT NSString * const MCHeaderKeySender = @"sender";
MAILCORE_EXPORT NSString * const MCHeaderKeyXForefrontAntispamReport = @"X-Forefront-Antispam-Report";
MAILCORE_EXPORT NSString * const MCHeaderKeyXMailCalendarPart = @"x-mail-calendar-part";
MAILCORE_EXPORT NSString * const MCHeaderKeyXPCAddresses = @"x-apple-mail-parental-control-addresses";
MAILCORE_EXPORT NSString * const MCHeaderKeyXPCRequest = @"x-apple-mail-parental-control-request";
MAILCORE_EXPORT NSString * const MCHeaderKeyXPCResponse = @"x-apple-mail-parental-control-response";
MAILCORE_EXPORT NSString * const MCHeaderKeyXRecipientsApproved = @"x-apple-recipients-approved";
MAILCORE_EXPORT NSString * const MCHeaderKeyXRecipientsRejected = @"x-apple-recipients-rejected";
MAILCORE_EXPORT NSString * const MCHeaderKeyXRecipientsWaitingForApproval = @"x-apple-recipients-waiting-for-approval";
MAILCORE_EXPORT NSString * const MCHeaderKeyXSpamFlag = @"x-spam-flag";
MAILCORE_EXPORT NSString * const MCHeaderKeyXSpamStatus = @"x-spam-status";
MAILCORE_EXPORT NSString * const MCHeaderKeyXUniformTypeIdentifier = @"x-uniform-type-identifier";
MAILCORE_EXPORT NSString * const MCHelpAnchorConnectionRefused = @"mlhlp1189";
MAILCORE_EXPORT NSString * const MCHelpAnchorConnectionTimedOut = @"mlhlp1189";
MAILCORE_EXPORT NSString * const MCHelpAnchorFailedLogin = @"mlhlp1128";
MAILCORE_EXPORT NSString * const MCHelpAnchorFailedSASL = @"mlhlp1128";
MAILCORE_EXPORT NSString * const MCHelpAnchorHostUnreachable = @"mlhlp1131";
MAILCORE_EXPORT NSString * const MCHelpAnchorSSLConnectionFailureFormat = @"mlhlp1072";
MAILCORE_EXPORT NSString * const MCHelpAnchorTLSNotSupportedFormat = @"mlhlp1072";
MAILCORE_EXPORT NSString * const MCIMAPMessageTracerIdentifier = @"com.apple.mail.imap";
MAILCORE_EXPORT NSString * const MCMailBundleIdentifier = @"com.apple.mail";
MAILCORE_EXPORT NSString * const MCMailDaemonBundleIdentifier = @"com.apple.email.maild";
MAILCORE_EXPORT NSString * const MCMailDataclassPropertyIMAPAuthenticationScheme = @"imapAuthenticationScheme";
MAILCORE_EXPORT NSString * const MCMailDataclassPropertyLegacyUID = @"legacyUID";
MAILCORE_EXPORT NSString * const MCMailDataclassPropertySMTPAuthenticationScheme = @"smtpAuthenticationScheme";
MAILCORE_EXPORT NSString * const MCMailErrorDomain = @"MCMailErrorDomain";
MAILCORE_EXPORT NSString * const MCMailErrorInvalidSigningIdentityTrustKey = @"MCMailErrorInvalidSigningIdentityTrust";
MAILCORE_EXPORT NSString * const MCMailServiceAgentBundleIdentifier = @"com.apple.MailServiceAgent";
MAILCORE_EXPORT NSString * const MCMailSpotlightIndexExtensionBundleIdentifier = @"com.apple.mail.SpotlightIndexExtension";
MAILCORE_EXPORT NSString * const MCMailboxDidEndSyncNotification = @"MFMailboxDidEndSyncNotification";
MAILCORE_EXPORT NSString * const MCMailboxDidStartSyncNotification = @"MFMailboxDidStartSyncNotification";
MAILCORE_EXPORT NSString * const MCMailboxDoubleSuffixTracerIdentifier = @"com.apple.mail.mailbox.doubleSuffix";
MAILCORE_EXPORT NSString * const MCMessageDataSourceMessagesCompactedNotification = @"MCMessageDataSourceMessagesCompactedNotification";
MAILCORE_EXPORT NSString * const MCMessageDataSourceMessagesDeletedNotification = @"MCMessageDataSourceMessagesDeletedNotification";
MAILCORE_EXPORT NSString * const MCMessageDataSourceMessagesReadNotification = @"MCMessageDataSourceMessagesReadNotification";
MAILCORE_EXPORT NSString * const MCMessageScheme = @"message";
MAILCORE_EXPORT NSString * const MCMessageURLPrefix = @"message:";
MAILCORE_EXPORT NSString * const MCMigrationAttachmentCountIdentifier = @"com.apple.mail.migration.attachmentCount2";
MAILCORE_EXPORT NSString * const MCMigrationEmlxCountIdentifier = @"com.apple.mail.migration.emlxCount2";
MAILCORE_EXPORT NSString * const MCMigrationLostEmlxCountIdentifier = @"com.apple.mail.migration.lostEmlxCount2";
MAILCORE_EXPORT NSString * const MCMigrationMessageCountIdentifier = @"com.apple.mail.migration.messageCount2";
MAILCORE_EXPORT NSString * const MCMimeCompleteTypeAttachment = @"application/x-apple-msg-attachment";
MAILCORE_EXPORT NSString * const MCMimeHtmlClassPlainTextBody = @"ApplePlainTextBody";
MAILCORE_EXPORT NSString * const MCMonitoredActivityDidAddActivityTarget = @"MonitoredActivityDidAddActivityTarget";
MAILCORE_EXPORT NSString * const MCMonitoredActivityDidRemoveActivityTarget = @"MonitoredActivityDidRemoveActivityTarget";
MAILCORE_EXPORT NSString * const MCMonitoredActivityEnded = @"MonitoredActivityEnded";
MAILCORE_EXPORT NSString * const MCMonitoredActivityStarted = @"MonitoredActivityStarted";
MAILCORE_EXPORT NSString * const MCNetworkConfigurationDidChangeNotification = @"NetworkConfigurationDidChangeNotification";
MAILCORE_EXPORT NSString * const MCNewUnreadMailReceivedNotification = @"MCNewUnreadMailReceived";
MAILCORE_EXPORT NSString * const MCNotificationKeyMailbox = @"MFNotificationKeyMailbox";
MAILCORE_EXPORT NSString * const MCNotificationKeyMessages = @"messages";
MAILCORE_EXPORT NSString * const MCNotificationKeyOldMessagesByNewMessage = @"oldMessagesByNewMessage";
MAILCORE_EXPORT NSString * const MCNotificationKeySecondaryMessages = @"secondaryMessages";
MAILCORE_EXPORT NSString * const MCPowerManagerTracerIdentifier = @"com.apple.sleepservices.mailData";
MAILCORE_EXPORT NSString * const MCProgressKeyWorkScheduler = @"UserInfoKeyWorkScheduler";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeyConnectingAccount = @"MCConnectingAccount";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeyFoundMessages = @"MCFoundMessages";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeyFoundNewUnreadMessageInInbox = @"MCFoundNewUnreadMessageInInbox";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeySizeInBytes = @"MCSizeInBytes";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeyUserInitiated = @"MCUserInitiated";
MAILCORE_EXPORT NSString * const MCProgressUserInfoKeyUserSearching = @"MCUserSearching";
MAILCORE_EXPORT NSString * const MCQuoteLevelAttributeName = @"MessageQuoteLevelAttributeName";
MAILCORE_EXPORT NSString * const MCSharedPreferencesDidChangeNotification = @"MCSharedPreferencesDidChange";
MAILCORE_EXPORT NSString * const MCSignatureAttributeName = @"SignatureAttributeName";
MAILCORE_EXPORT NSString * const MCSocketRunLoopMode = @"com.apple.MailCore.MCSocket";
MAILCORE_EXPORT NSString * const MCSpotlightAttributeIsRemoteAttachment = @"com_apple_mail_isRemoteAttachment";
MAILCORE_EXPORT NSString * const MCStringKeyActivityCanceledStatus = @"ActivityCanceledStatus";
MAILCORE_EXPORT NSString * const MCStringKeyAuthNotSupportedFormat = @"AuthNotSupportedFormat%1$@%2$@%3$@";
MAILCORE_EXPORT NSString * const MCStringKeyConnectingToServerFormat = @"ConnectingToServerFormat%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyConnectionRefused = @"ConnectionRefused%1$@%2$ld";
MAILCORE_EXPORT NSString * const MCStringKeyConnectionRefusedDefaultPorts = @"ConnectionRefusedDefaultPorts%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyConnectionTimedOut = @"ConnectionTimedOut%1$@%2$ld";
MAILCORE_EXPORT NSString * const MCStringKeyConnectionTimedOutDefaultPorts = @"ConnectionTimedOutDefaultPorts%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyDeliveryMessage = @"DeliveryMessage";
MAILCORE_EXPORT NSString * const MCStringKeyFailedLogin = @"FailedLogin";
MAILCORE_EXPORT NSString * const MCStringKeyFailedSASL = @"FailedSASL%1$@%2$@%3$@";
MAILCORE_EXPORT NSString * const MCStringKeyGenericConnectFailed = @"GenericConnectFailed%1$@%2$ld";
MAILCORE_EXPORT NSString * const MCStringKeyGenericConnectFailedDefaultPorts = @"GenericConnectFailedDefaultPorts%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyHostUnreachable = @"HostUnreachable%1$@%2$ld";
MAILCORE_EXPORT NSString * const MCStringKeyHostUnreachableDefaultPorts = @"HostUnreachableDefaultPorts%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyInsecurePasswordDescription = @"InsecurePasswordDescription";
MAILCORE_EXPORT NSString * const MCStringKeyInsecurePasswordDialogTitle = @"InsecurePasswordDialogTitle%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyNoSubject = @"NoSubject";
MAILCORE_EXPORT NSString * const MCStringKeyOpeningMailbox = @"OpeningMailbox";
MAILCORE_EXPORT NSString * const MCStringKeyPOPLoggingInFormat = @"POPLoggingInFormat%1$@";
MAILCORE_EXPORT NSString * const MCStringKeyPluralInActivity = @"PluralInActivity";
MAILCORE_EXPORT NSString * const MCStringKeyProgressNameDownloadingMessages = @"ProgressNameDownloadingMessages";
MAILCORE_EXPORT NSString * const MCStringKeyRebuildingMailboxFormat = @"RebuildingMailboxFormat";
MAILCORE_EXPORT NSString * const MCStringKeySMIMECantEncryptTitle = @"SMIMECantEncryptTitle";
MAILCORE_EXPORT NSString * const MCStringKeySMIMEMissingEncryptionCertMessage = @"SMIMEMissingEncryptionCertMessage%1$@";
MAILCORE_EXPORT NSString * const MCStringKeySMIMEMissingEncryptionCertMessages = @"SMIMEMissingEncryptionCertMessages%1$@";
MAILCORE_EXPORT NSString * const MCStringKeySMIMENoRecipientsMessage = @"SMIMENoRecipientsMessage";
MAILCORE_EXPORT NSString * const MCStringKeySSLAlertFormat = @"SSLAlertFormat%1$@";
MAILCORE_EXPORT NSString * const MCStringKeySSLCertExpired = @"SSLCertExpired";
MAILCORE_EXPORT NSString * const MCStringKeySSLCertNotYetValid = @"SSLCertNotYetValid";
MAILCORE_EXPORT NSString * const MCStringKeySSLCertUntrusted = @"SSLCertUntrusted";
MAILCORE_EXPORT NSString * const MCStringKeySSLConnectionFailureFormat = @"SSLConnectionFailureFormat%1$@%2$ld";
MAILCORE_EXPORT NSString * const MCStringKeySSLConnectionFailureFormatDefaultPorts = @"SSLConnectionFailureFormatDefaultPorts%1$@";
MAILCORE_EXPORT NSString * const MCStringKeySSLGenericConnectError = @"SSLGenericConnectError";
MAILCORE_EXPORT NSString * const MCStringKeySSLUnknownRootCert = @"SSLUnknownRootCert";
MAILCORE_EXPORT NSString * const MCStringKeySingleInActivity = @"SingleInActivity";
MAILCORE_EXPORT NSString * const MCStringKeyTLSNotSupportedFormat = @"TLSNotSupportedFormat%1$@%2$@%3$ld";
MAILCORE_EXPORT NSString * const MCStringKeyTransferringMessages = @"TransferringMessages";
MAILCORE_EXPORT NSString * const MCSubjectAttributeName = @"MessageSubjectAttributeName";
MAILCORE_EXPORT NSString * const MCTNEFAttachmentTracerIdentifier = @"com.apple.mail.tnef";
MAILCORE_EXPORT NSString * const MCUTTypeMailMessage = @"com.apple.mail.emlx";
MAILCORE_EXPORT NSString * const MCV2ComplexMigrationTracerExternalIdentifier = @"com.apple.mail.migration.external.v2.complex";
MAILCORE_EXPORT NSString * const MCV2ComplexMigrationTracerIdentifier = @"com.apple.mail.migration.v2.complex";
MAILCORE_EXPORT NSString * const MCV2SimpleMigrationTracerExternalIdentifier = @"com.apple.mail.migration.external.v2.simple";
MAILCORE_EXPORT NSString * const MCV2SimpleMigrationTracerIdentifier = @"com.apple.mail.migration.v2.simple";
MAILCORE_EXPORT NSString * const MCVerifyCredentialsKeyDiscoverBestSettings = @"DiscoverBestSettings";
MAILCORE_EXPORT NSString * const MimePartOptionParseTextOnly = @"MimePartOptionParseTextOnly";
MAILCORE_EXPORT NSString * const sCommandSpecTable = @"bold";
MAILCORE_EXPORT NSString * const sStringKeyMimeAttachmentFilename = @"MimeAttachmentFilename";

MAILCORE_EXPORT const char *MCLogSubsystem(void) { return "com.apple.mail"; }

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MAILCORE_STUB_FN(fn) MAILCORE_EXPORT void *fn(void) { return NULL; }
MAILCORE_STUB_FN(MCAllowInternalDiagnostics)
MAILCORE_STUB_FN(MCByteBufferAbandonBuffer)
MAILCORE_STUB_FN(MCByteBufferAppendCString)
MAILCORE_STUB_FN(MCByteBufferData)
MAILCORE_STUB_FN(MCByteBufferWithCapacity)
MAILCORE_STUB_FN(MCCreateFlagChangeDictionary)
MAILCORE_STUB_FN(MCCreateStringFromHeaderData)
MAILCORE_STUB_FN(MCDescriptionForMessageFlags)
MAILCORE_STUB_FN(MCDescriptionForMessagePriority)
MAILCORE_STUB_FN(MCFlagChangeDictionaryForFlagChange)
MAILCORE_STUB_FN(MCFlagChangeDictionaryStrippingServerFlags)
MAILCORE_STUB_FN(MCFlagChangeObjectForFlagChangeDictionary)
MAILCORE_STUB_FN(MCFlagsObjectForFlags)
MAILCORE_STUB_FN(MCGetFlagsAndMaskForFlagChange)
MAILCORE_STUB_FN(MCGetFlagsAndMaskForFlagChangeDictionary)
MAILCORE_STUB_FN(MCMessageFlagColorFromECMessageFlagColor)
MAILCORE_STUB_FN(MCMessageFlagsForECMessageFlags)
MAILCORE_EXPORT const int64_t MCNoUsageInfo = INT64_MAX;
MAILCORE_EXPORT const double MCQuoteIndent = 10.0;
MAILCORE_STUB_FN(MCRegisterDiagnostics)
MAILCORE_EXPORT const double MCSnippetCalculationThreshold = 604800.0;
MAILCORE_STUB_FN(MFOldRangeOfBytes)
MAILCORE_STUB_FN(MFRangeOfBytes)
MAILCORE_STUB_FN(StringWriterNewString)
MAILCORE_STUB_FN(_ef_log_MCProgressGroup)
MAILCORE_STUB_FN(createInternetMessageDateFormatter)
MAILCORE_EXPORT const int64_t kQuotingColorListExpectedCount = 3;
MAILCORE_STUB_FN(mf_stat)
#undef MAILCORE_STUB_FN

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
MAILCORE_EXPORT const double MCUnifiedFractionDoneIndeterminateValue = -1.0;
MAILCORE_EXPORT const double MCUnifiedFractionDoneInvisibleValue = 2.0;

static inline void MailCoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MAILCORE_FWD_CLASS(Cls) \
	MAILCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailCoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailCoreForwardInvocation(self, inv); } \
	@end

MAILCORE_FWD_CLASS(MCActivity)
MAILCORE_FWD_CLASS(MCActivityAggregate)
MAILCORE_FWD_CLASS(MCActivityAggregator)
MAILCORE_FWD_CLASS(MCActivityMonitor)
MAILCORE_FWD_CLASS(MCActivityUpdater)
MAILCORE_FWD_CLASS(MCAddressManager)
MAILCORE_FWD_CLASS(MCAppleScriptAttachment)
MAILCORE_FWD_CLASS(MCAttachment)
MAILCORE_FWD_CLASS(MCConnection)
MAILCORE_FWD_CLASS(MCContactsManager)
MAILCORE_FWD_CLASS(MCDataAttachmentDataSource)
MAILCORE_FWD_CLASS(MCDataScanner)
MAILCORE_FWD_CLASS(MCDateClassifier)
MAILCORE_FWD_CLASS(MCDateFormatterFactory)
MAILCORE_FWD_CLASS(MCDateParser)
MAILCORE_FWD_CLASS(MCDiscretionaryWorkScheduler)
MAILCORE_FWD_CLASS(MCDisplayNameInfo)
MAILCORE_FWD_CLASS(MCDisplayNameManager)
MAILCORE_FWD_CLASS(MCFileTypeInfo)
MAILCORE_FWD_CLASS(MCFileURLAttachmentDataSource)
MAILCORE_FWD_CLASS(MCFileWrapperAttachmentDataSource)
MAILCORE_FWD_CLASS(MCImageJunkMetadata)
MAILCORE_FWD_CLASS(MCJunkRecorder)
MAILCORE_FWD_CLASS(MCKeychainManager)
MAILCORE_FWD_CLASS(MCMemoryDataSource)
MAILCORE_FWD_CLASS(MCMessage)
MAILCORE_FWD_CLASS(MCMessageAttachmentMetadatum)
MAILCORE_FWD_CLASS(MCMessageBody)
MAILCORE_FWD_CLASS(MCMessageDecoder)
MAILCORE_FWD_CLASS(MCMessageGenerator)
MAILCORE_FWD_CLASS(MCMessageHeaders)
MAILCORE_FWD_CLASS(MCMessageTracer)
MAILCORE_FWD_CLASS(MCMimeCharset)
MAILCORE_FWD_CLASS(MCMimeDataEncoding)
MAILCORE_FWD_CLASS(MCMimePart)
MAILCORE_FWD_CLASS(MCMimePartAttachmentDataSource)
MAILCORE_FWD_CLASS(MCMutableMessageHeadersFactory)
MAILCORE_FWD_CLASS(MCNetworkController)
MAILCORE_FWD_CLASS(MCPowerLog)
MAILCORE_FWD_CLASS(MCPowerSourceManager)
MAILCORE_FWD_CLASS(MCProgressEntry)
MAILCORE_FWD_CLASS(MCProgressGroup)
MAILCORE_FWD_CLASS(MCProgressManager)
MAILCORE_FWD_CLASS(MCQuotaUsage)
MAILCORE_FWD_CLASS(MCRemoteURLAttachmentDataSource)
MAILCORE_FWD_CLASS(MCSharedPreferencesController)
MAILCORE_FWD_CLASS(MCSocket)
MAILCORE_FWD_CLASS(MCTaskHandler)
MAILCORE_FWD_CLASS(MCTaskList)
MAILCORE_FWD_CLASS(MCTaskManager)
MAILCORE_FWD_CLASS(MCURLMatch)
MAILCORE_FWD_CLASS(MCURLifier)
MAILCORE_FWD_CLASS(MCWorkerThread)
MAILCORE_FWD_CLASS(MailCoreFramework)
MAILCORE_FWD_CLASS(_FormatFlowedWriter)
MAILCORE_FWD_CLASS(_MCActivityMonitorMultiTarget)
MAILCORE_FWD_CLASS(_MCBatchingTimer)
MAILCORE_FWD_CLASS(_MCConnectionAttempt)
MAILCORE_FWD_CLASS(_MCCredentialRenewalResult)
MAILCORE_FWD_CLASS(_MCDisplayNameInfoCacheItem)
MAILCORE_FWD_CLASS(_MCMimeEnrichedReader)
MAILCORE_FWD_CLASS(_MCMimeEnrichedReaderCommandStackEntry)
MAILCORE_FWD_CLASS(_MCMimeEnrichedState)
MAILCORE_FWD_CLASS(_MCMimeEnrichedWriter)
MAILCORE_FWD_CLASS(_MCMimeEnrichedWriterCommandStackEntry)
MAILCORE_FWD_CLASS(_MCMimeHeaderScanContext)
MAILCORE_FWD_CLASS(MCAggregablePowerLog)
MAILCORE_FWD_CLASS(MCAggregateActivity)
MAILCORE_FWD_CLASS(MCAttachmentWrappingTextAttachment)
MAILCORE_FWD_CLASS(MCByteStatusProgressEntry)
MAILCORE_FWD_CLASS(MCCIDURLProtocol)
MAILCORE_FWD_CLASS(MCCheckingForMailProgressEntry)
MAILCORE_FWD_CLASS(MCConnectingProgressEntry)
MAILCORE_FWD_CLASS(MCDeterminateUnitProgressEntry)
MAILCORE_FWD_CLASS(MCFileWrapper)
MAILCORE_FWD_CLASS(MCIndexingMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCInvocationQueue)
MAILCORE_FWD_CLASS(MCMessageURLProtocol)
MAILCORE_FWD_CLASS(MCMonitoredOperation)
MAILCORE_FWD_CLASS(MCMutableMessageHeaders)
MAILCORE_FWD_CLASS(MCOutgoingMessage)
MAILCORE_FWD_CLASS(MCQOSInvocation)
MAILCORE_FWD_CLASS(MCRemoteMessage)
MAILCORE_FWD_CLASS(MCSubdata)
MAILCORE_FWD_CLASS(MCTask)
MAILCORE_FWD_CLASS(MCTaskHandlerOperation)
MAILCORE_FWD_CLASS(MCTaskOperation)
MAILCORE_FWD_CLASS(MCThrowingInvocationOperation)
MAILCORE_FWD_CLASS(_MCActivityAggregateArrayController)
MAILCORE_FWD_CLASS(_MCCompositeImageRep)
MAILCORE_FWD_CLASS(_MCMemoryMessage)
MAILCORE_FWD_CLASS(MCArchiveFileWrapper)
MAILCORE_FWD_CLASS(MCCopyingMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCDownloadingMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCMonitoredInvocation)
MAILCORE_FWD_CLASS(MCMovingMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCPlaceholderFileWrapper)
MAILCORE_FWD_CLASS(MCPreparingToSendMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCPriorityInvocation)
MAILCORE_FWD_CLASS(MCResultTaskOperation)
MAILCORE_FWD_CLASS(MCSavingDraftProgressEntry)
MAILCORE_FWD_CLASS(MCSendingMessagesProgressEntry)
MAILCORE_FWD_CLASS(MCTransferringMessagesProgressEntry)
MAILCORE_FWD_CLASS(_MCInvocationOperation)
MAILCORE_FWD_CLASS(MCPlaceholderArchiveFileWrapper)
MAILCORE_FWD_CLASS(MCPreparingToCopyProgressEntry)
MAILCORE_FWD_CLASS(MCPreparingToMoveProgressEntry)
MAILCORE_FWD_CLASS(MCRemotePlaceholderFileWrapper)

#undef MAILCORE_FWD_CLASS

// GUESS: PROVENANCE.md says why.
@implementation MCDisplayNameManager (Shared)
+ (MCDisplayNameManager *)sharedInstance { return DarlingStubSharedObject(self); }
@end

@implementation MCProgressManager (Shared)
+ (MCProgressManager *)sharedInstance { return DarlingStubSharedObject(self); }
@end

@implementation MCSharedPreferencesController (Shared)
+ (MCSharedPreferencesController *)sharedInstance { return DarlingStubSharedObject(self); }
- (NSString *)defaultFromAddress
{
	NSString *address = nil;
	@autoreleasepool {
		@synchronized (self) {
			address = [objc_getAssociatedObject(self, @selector(defaultFromAddress)) retain];
		}
	}
	return [address autorelease];
}
- (void)setDefaultFromAddress:(NSString *)address
{
	@autoreleasepool {
		@synchronized (self) {
			objc_setAssociatedObject(self, @selector(defaultFromAddress), address, OBJC_ASSOCIATION_COPY);
		}
	}
}
- (BOOL)disableRemoteContent
{
	BOOL disabled = NO;
	@autoreleasepool {
		@synchronized (self) {
			disabled = [objc_getAssociatedObject(self, @selector(disableRemoteContent)) boolValue];
		}
	}
	return disabled;
}
- (void)setDisableRemoteContent:(BOOL)disable
{
	@autoreleasepool {
		@synchronized (self) {
			objc_setAssociatedObject(self, @selector(disableRemoteContent), [NSNumber numberWithBool:disable], OBJC_ASSOCIATION_RETAIN);
		}
	}
}
@end

@implementation MailCoreFramework (Framework)
// Mail passes its application object, not a string: kept, never copied.
+ (void)setUserAgent:(id)userAgent
{
	Class cls = [MailCoreFramework class];
	@autoreleasepool {
		@synchronized (cls) {
			objc_setAssociatedObject(cls, @selector(userAgent), userAgent, OBJC_ASSOCIATION_RETAIN);
		}
	}
}
+ (id)userAgent
{
	Class cls = [MailCoreFramework class];
	id agent = nil;
	@autoreleasepool {
		@synchronized (cls) {
			agent = [objc_getAssociatedObject(cls, @selector(userAgent)) retain];
		}
	}
	return [agent autorelease];
}
+ (NSBundle *)bundle
{
	return [NSBundle bundleForClass:[MailCoreFramework class]];
}
@end

// GUESS: PROVENANCE.md says why.
@implementation MCActivityMonitor (Compose)
+ (MCActivityMonitor *)currentMonitor
{
	NSMutableDictionary *dict = [[NSThread currentThread] threadDictionary];
	if (dict == nil) {
		return nil;
	}
	NSString *key = @"DarlingMCActivityMonitorCurrent";
	MCActivityMonitor *monitor = [dict objectForKey:key];
	if (monitor == nil) {
		monitor = [[self alloc] init];
		if (monitor != nil) {
			[dict setObject:monitor forKey:key];
			[monitor release];
		}
	}
	return monitor;
}
- (NSString *)taskName { return objc_getAssociatedObject(self, @selector(taskName)); }
- (void)setTaskName:(NSString *)taskName { objc_setAssociatedObject(self, @selector(taskName), taskName, OBJC_ASSOCIATION_COPY); }
- (NSUInteger)priority { return [objc_getAssociatedObject(self, @selector(priority)) unsignedIntegerValue]; }
- (void)setPriority:(NSUInteger)priority { objc_setAssociatedObject(self, @selector(priority), [NSNumber numberWithUnsignedInteger:priority], OBJC_ASSOCIATION_RETAIN); }
- (BOOL)canBeCancelled { return [objc_getAssociatedObject(self, @selector(canBeCancelled)) boolValue]; }
- (void)setCanBeCancelled:(BOOL)canBeCancelled { objc_setAssociatedObject(self, @selector(canBeCancelled), [NSNumber numberWithBool:canBeCancelled], OBJC_ASSOCIATION_RETAIN); }
- (double)percentDone
{
	double value = 0.0;
	@autoreleasepool {
		@synchronized (self) {
			value = [objc_getAssociatedObject(self, @selector(percentDone)) doubleValue];
		}
	}
	return value;
}
- (void)setPercentDone:(double)percentDone
{
	[self setPercentDone:percentDone withKey:0];
}
- (NSUInteger)acquireExclusiveAccessKey
{
	NSUInteger granted = 0;
	@autoreleasepool {
		@synchronized (self) {
			NSUInteger active = [objc_getAssociatedObject(self, @selector(acquireExclusiveAccessKey)) unsignedIntegerValue];
			if (active == 0) {
				NSUInteger next = [objc_getAssociatedObject(self, @selector(relinquishExclusiveAccessKey:)) unsignedIntegerValue] + 1;
				if (next == 0) next = 1;
				objc_setAssociatedObject(self, @selector(relinquishExclusiveAccessKey:), [NSNumber numberWithUnsignedInteger:next], OBJC_ASSOCIATION_RETAIN);
				objc_setAssociatedObject(self, @selector(acquireExclusiveAccessKey), [NSNumber numberWithUnsignedInteger:next], OBJC_ASSOCIATION_RETAIN);
				granted = next;
			}
		}
	}
	return granted;
}
- (void)setPercentDone:(double)percentDone withKey:(NSUInteger)key
{
	@autoreleasepool {
		@synchronized (self) {
			NSUInteger active = [objc_getAssociatedObject(self, @selector(acquireExclusiveAccessKey)) unsignedIntegerValue];
			if (key == active) {
				objc_setAssociatedObject(self, @selector(percentDone), [NSNumber numberWithDouble:percentDone], OBJC_ASSOCIATION_RETAIN);
			}
		}
	}
}
- (void)relinquishExclusiveAccessKey:(NSUInteger)key
{
	if (key == 0) return;
	@autoreleasepool {
		@synchronized (self) {
			NSUInteger active = [objc_getAssociatedObject(self, @selector(acquireExclusiveAccessKey)) unsignedIntegerValue];
			if (active == key) {
				objc_setAssociatedObject(self, @selector(acquireExclusiveAccessKey), nil, OBJC_ASSOCIATION_RETAIN);
			}
		}
	}
}
- (void)postActivityStarting {}
- (void)postActivityFinished {}
@end

@implementation MCInvocationQueue (Compose)
- (instancetype)initWithMaxConcurrentOperationCount:(NSInteger)count
{
	if ((self = [super init])) {
		[self setMaxConcurrentOperationCount:count];
	}
	return self;
}
@end

// GUESS: PROVENANCE.md says why.
@implementation NSDictionary (MailCoreAdditions)
static id numberForKey(NSDictionary *dictionary, id key, SEL value)
{
	id object = [dictionary objectForKey:key];
	return [object respondsToSelector:value] ? object : nil;
}
- (NSInteger)integerForKey:(id)key { return [numberForKey(self, key, @selector(integerValue)) integerValue]; }
- (BOOL)boolForKey:(id)key { return [numberForKey(self, key, @selector(boolValue)) boolValue]; }
@end

// GUESS: PROVENANCE.md says why.
@implementation NSString (MailCoreAdditions)
- (BOOL)containsOnlyWhitespace
{
	return [self rangeOfCharacterFromSet:[[NSCharacterSet whitespaceAndNewlineCharacterSet] invertedSet]].location == NSNotFound;
}
@end
