/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailCore/MailCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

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
