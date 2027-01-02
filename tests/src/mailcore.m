// CFLAGS: -Isrc/private-frameworks/MailCore/include -Isrc/private-frameworks/EmailFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework MailCore -framework AppKit -framework EmailFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MailCore.framework (MRC). */

#if !defined(__LP64__)
#error "mailcore.m is LP64-only"
#endif

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <MailCore/MailCore.h>
#include <dispatch/dispatch.h>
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
#error "mailcore.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/MailCore.framework/Versions/A/MailCore";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_DefaultsKeyUserOptedIntoAttachmentSending", "_ECMessageHeaderKeyReceivedSpf", "_MCAccountBecameReachableNotification", "_MCAccountTypeEWS",
	"_MCAccountTypeIMAP", "_MCAccountTypePOP", "_MCAccountTypeSMTP", "_MCAllowInternalDiagnostics", "_MCArchiveNameMailDropImages",
	"_MCAttachmentDidFinishReadingNotification", "_MCByteBufferAbandonBuffer", "_MCByteBufferAppendCString", "_MCByteBufferData",
	"_MCByteBufferWithCapacity", "_MCCIDURLProtocolScheme", "_MCCompositeImageNSCompositeOperationKey", "_MCCompositeImageNSImageKey",
	"_MCCompositeImageNSRectKey", "_MCContactsManagerDidChangeContactsNotification", "_MCConversationAlgorithmTracerIdentifier",
	"_MCCreateFlagChangeDictionary", "_MCCreateStringFromHeaderData", "_MCDefaultsKeyAutoSelectFont", "_MCDefaultsKeyColorQuotedText",
	"_MCDefaultsKeyCustomHeaders", "_MCDefaultsKeyHeaderDetail", "_MCDefaultsKeyLogBodyHash", "_MCDefaultsKeyQuotingColorList",
	"_MCDescriptionForMessageFlags", "_MCDescriptionForMessagePriority", "_MCDirectoryNameSavedAttachments", "_MCDisplayNameDidChangeNotification",
	"_MCErrorKeyExpirationDate", "_MCErrorKeySMIMESignerStatus", "_MCErrorKeySMIMETrustEvaluation", "_MCErrorKeyServerResponse",
	"_MCExchangeMessageTracerIdentifier", "_MCFileWrapperKeyArchiveData", "_MCFileWrapperKeyArchiveType", "_MCFileWrapperKeyChildren",
	"_MCFileWrapperKeyData", "_MCFileWrapperKeyDestination", "_MCFileWrapperKeyFileAttributes", "_MCFileWrapperKeyIcon", "_MCFileWrapperKeyName",
	"_MCFileWrapperKeyPartNumber", "_MCFileWrapperKeyPlaceholder", "_MCFileWrapperKeyPrivateData", "_MCFileWrapperKeyRemoteURL",
	"_MCFileWrapperKeyRemotelyAccessed", "_MCFileWrapperKeyType", "_MCFlagChangeDictionaryForFlagChange", "_MCFlagChangeDictionaryStrippingServerFlags",
	"_MCFlagChangeObjectForFlagChangeDictionary", "_MCFlagKeyColorWasSetManually", "_MCFlagKeyDeleted", "_MCFlagKeyDraft", "_MCFlagKeyEncrypted",
	"_MCFlagKeyEncryptedByExtension", "_MCFlagKeyFlagChangeReason", "_MCFlagKeyFlagColor", "_MCFlagKeyFlagged", "_MCFlagKeyFontSizeDelta",
	"_MCFlagKeyForwarded", "_MCFlagKeyHighlightTextInTOC", "_MCFlagKeyIsJunk", "_MCFlagKeyIsNotJunk", "_MCFlagKeyIsPartial", "_MCFlagKeyJunkMailLevel",
	"_MCFlagKeyJunkMailLevelRecorded", "_MCFlagKeyMailDropPlaceholderMessage", "_MCFlagKeyMessageColor", "_MCFlagKeyMessageColorHasBeenEvaluated",
	"_MCFlagKeyMessageHasBeenViewed", "_MCFlagKeyMessageViewedDate", "_MCFlagKeyNumberOfAttachments", "_MCFlagKeyParentalControlState",
	"_MCFlagKeyPartsHaveBeenCached", "_MCFlagKeyPriorityLevel", "_MCFlagKeyRead", "_MCFlagKeyRedirected", "_MCFlagKeyReplied", "_MCFlagKeySigned",
	"_MCFlagKeySignedByExtension", "_MCFlagKeyTouchedByCleanup", "_MCFlagKeyWasActedOnByExtension", "_MCFlagsObjectForFlags",
	"_MCFullScreenComposeFinishedIdentifier", "_MCGetFlagsAndMaskForFlagChange", "_MCGetFlagsAndMaskForFlagChangeDictionary",
	"_MCHeaderDictionaryKeyLabel", "_MCHeaderDictionaryKeyOrderedKeys", "_MCHeaderDictionaryKeyValueList", "_MCHeaderDictionaryKeyValueString",
	"_MCHeaderKeyComments", "_MCHeaderKeyFlag", "_MCHeaderKeyKeywords", "_MCHeaderKeyResentBcc", "_MCHeaderKeyResentSender", "_MCHeaderKeySender",
	"_MCHeaderKeyXForefrontAntispamReport", "_MCHeaderKeyXMailCalendarPart", "_MCHeaderKeyXPCAddresses", "_MCHeaderKeyXPCRequest",
	"_MCHeaderKeyXPCResponse", "_MCHeaderKeyXRecipientsApproved", "_MCHeaderKeyXRecipientsRejected", "_MCHeaderKeyXRecipientsWaitingForApproval",
	"_MCHeaderKeyXSpamFlag", "_MCHeaderKeyXSpamStatus", "_MCHeaderKeyXUniformTypeIdentifier", "_MCHelpAnchorConnectionRefused",
	"_MCHelpAnchorConnectionTimedOut", "_MCHelpAnchorFailedLogin", "_MCHelpAnchorFailedSASL", "_MCHelpAnchorHostUnreachable",
	"_MCHelpAnchorSSLConnectionFailureFormat", "_MCHelpAnchorTLSNotSupportedFormat", "_MCIMAPMessageTracerIdentifier", "_MCLogSubsystem",
	"_MCMailBundleIdentifier", "_MCMailDaemonBundleIdentifier", "_MCMailDataclassPropertyIMAPAuthenticationScheme", "_MCMailDataclassPropertyLegacyUID",
	"_MCMailDataclassPropertySMTPAuthenticationScheme", "_MCMailErrorDomain", "_MCMailErrorInvalidSigningIdentityTrustKey",
	"_MCMailServiceAgentBundleIdentifier", "_MCMailSpotlightIndexExtensionBundleIdentifier", "_MCMailboxDidEndSyncNotification",
	"_MCMailboxDidStartSyncNotification", "_MCMailboxDoubleSuffixTracerIdentifier", "_MCMessageDataSourceMessagesCompactedNotification",
	"_MCMessageDataSourceMessagesDeletedNotification", "_MCMessageDataSourceMessagesReadNotification", "_MCMessageFlagColorFromECMessageFlagColor",
	"_MCMessageFlagsForECMessageFlags", "_MCMessageScheme", "_MCMessageURLPrefix", "_MCMigrationAttachmentCountIdentifier",
	"_MCMigrationEmlxCountIdentifier", "_MCMigrationLostEmlxCountIdentifier", "_MCMigrationMessageCountIdentifier", "_MCMimeCompleteTypeAttachment",
	"_MCMimeHtmlClassPlainTextBody", "_MCMonitoredActivityDidAddActivityTarget", "_MCMonitoredActivityDidRemoveActivityTarget",
	"_MCMonitoredActivityEnded", "_MCMonitoredActivityStarted", "_MCNetworkConfigurationDidChangeNotification", "_MCNewUnreadMailReceivedNotification",
	"_MCNoUsageInfo", "_MCNotificationKeyMailbox", "_MCNotificationKeyMessages", "_MCNotificationKeyOldMessagesByNewMessage",
	"_MCNotificationKeySecondaryMessages", "_MCPowerManagerTracerIdentifier", "_MCProgressKeyWorkScheduler", "_MCProgressUserInfoKeyConnectingAccount",
	"_MCProgressUserInfoKeyFoundMessages", "_MCProgressUserInfoKeyFoundNewUnreadMessageInInbox", "_MCProgressUserInfoKeySizeInBytes",
	"_MCProgressUserInfoKeyUserInitiated", "_MCProgressUserInfoKeyUserSearching", "_MCQuoteIndent", "_MCQuoteLevelAttributeName", "_MCRegisterDiagnostics",
	"_MCSharedPreferencesDidChangeNotification", "_MCSignatureAttributeName", "_MCSnippetCalculationThreshold", "_MCSocketRunLoopMode",
	"_MCSpotlightAttributeIsRemoteAttachment", "_MCStringKeyActivityCanceledStatus", "_MCStringKeyAuthNotSupportedFormat",
	"_MCStringKeyConnectingToServerFormat", "_MCStringKeyConnectionRefused", "_MCStringKeyConnectionRefusedDefaultPorts", "_MCStringKeyConnectionTimedOut",
	"_MCStringKeyConnectionTimedOutDefaultPorts", "_MCStringKeyDeliveryMessage", "_MCStringKeyFailedLogin", "_MCStringKeyFailedSASL",
	"_MCStringKeyGenericConnectFailed", "_MCStringKeyGenericConnectFailedDefaultPorts", "_MCStringKeyHostUnreachable",
	"_MCStringKeyHostUnreachableDefaultPorts", "_MCStringKeyInsecurePasswordDescription", "_MCStringKeyInsecurePasswordDialogTitle",
	"_MCStringKeyNoSubject", "_MCStringKeyOpeningMailbox", "_MCStringKeyPOPLoggingInFormat", "_MCStringKeyPluralInActivity",
	"_MCStringKeyProgressNameDownloadingMessages", "_MCStringKeyRebuildingMailboxFormat", "_MCStringKeySMIMECantEncryptTitle",
	"_MCStringKeySMIMEMissingEncryptionCertMessage", "_MCStringKeySMIMEMissingEncryptionCertMessages", "_MCStringKeySMIMENoRecipientsMessage",
	"_MCStringKeySSLAlertFormat", "_MCStringKeySSLCertExpired", "_MCStringKeySSLCertNotYetValid", "_MCStringKeySSLCertUntrusted",
	"_MCStringKeySSLConnectionFailureFormat", "_MCStringKeySSLConnectionFailureFormatDefaultPorts", "_MCStringKeySSLGenericConnectError",
	"_MCStringKeySSLUnknownRootCert", "_MCStringKeySingleInActivity", "_MCStringKeyTLSNotSupportedFormat", "_MCStringKeyTransferringMessages",
	"_MCSubjectAttributeName", "_MCTNEFAttachmentTracerIdentifier", "_MCUTTypeMailMessage", "_MCUnifiedFractionDoneIndeterminateValue",
	"_MCUnifiedFractionDoneInvisibleValue", "_MCV2ComplexMigrationTracerExternalIdentifier", "_MCV2ComplexMigrationTracerIdentifier",
	"_MCV2SimpleMigrationTracerExternalIdentifier", "_MCV2SimpleMigrationTracerIdentifier", "_MCVerifyCredentialsKeyDiscoverBestSettings",
	"_MFOldRangeOfBytes", "_MFRangeOfBytes", "_MimePartOptionParseTextOnly", "_OBJC_CLASS_$_MCActivity", "_OBJC_CLASS_$_MCActivityAggregate",
	"_OBJC_CLASS_$_MCActivityAggregator", "_OBJC_CLASS_$_MCActivityMonitor", "_OBJC_CLASS_$_MCActivityUpdater", "_OBJC_CLASS_$_MCAddressManager",
	"_OBJC_CLASS_$_MCAggregablePowerLog", "_OBJC_CLASS_$_MCAggregateActivity", "_OBJC_CLASS_$_MCAppleScriptAttachment",
	"_OBJC_CLASS_$_MCArchiveFileWrapper", "_OBJC_CLASS_$_MCAttachment", "_OBJC_CLASS_$_MCAttachmentWrappingTextAttachment",
	"_OBJC_CLASS_$_MCByteStatusProgressEntry", "_OBJC_CLASS_$_MCCIDURLProtocol", "_OBJC_CLASS_$_MCCheckingForMailProgressEntry",
	"_OBJC_CLASS_$_MCConnectingProgressEntry", "_OBJC_CLASS_$_MCConnection", "_OBJC_CLASS_$_MCContactsManager",
	"_OBJC_CLASS_$_MCCopyingMessagesProgressEntry", "_OBJC_CLASS_$_MCDataAttachmentDataSource", "_OBJC_CLASS_$_MCDataScanner",
	"_OBJC_CLASS_$_MCDateClassifier", "_OBJC_CLASS_$_MCDateFormatterFactory", "_OBJC_CLASS_$_MCDateParser", "_OBJC_CLASS_$_MCDeterminateUnitProgressEntry",
	"_OBJC_CLASS_$_MCDiscretionaryWorkScheduler", "_OBJC_CLASS_$_MCDisplayNameInfo", "_OBJC_CLASS_$_MCDisplayNameManager",
	"_OBJC_CLASS_$_MCDownloadingMessagesProgressEntry", "_OBJC_CLASS_$_MCFileTypeInfo", "_OBJC_CLASS_$_MCFileURLAttachmentDataSource",
	"_OBJC_CLASS_$_MCFileWrapper", "_OBJC_CLASS_$_MCFileWrapperAttachmentDataSource", "_OBJC_CLASS_$_MCImageJunkMetadata",
	"_OBJC_CLASS_$_MCIndexingMessagesProgressEntry", "_OBJC_CLASS_$_MCInvocationQueue", "_OBJC_CLASS_$_MCJunkRecorder", "_OBJC_CLASS_$_MCKeychainManager",
	"_OBJC_CLASS_$_MCMemoryDataSource", "_OBJC_CLASS_$_MCMessage", "_OBJC_CLASS_$_MCMessageAttachmentMetadatum", "_OBJC_CLASS_$_MCMessageBody",
	"_OBJC_CLASS_$_MCMessageDecoder", "_OBJC_CLASS_$_MCMessageGenerator", "_OBJC_CLASS_$_MCMessageHeaders", "_OBJC_CLASS_$_MCMessageTracer",
	"_OBJC_CLASS_$_MCMessageURLProtocol", "_OBJC_CLASS_$_MCMimeCharset", "_OBJC_CLASS_$_MCMimeDataEncoding", "_OBJC_CLASS_$_MCMimePart",
	"_OBJC_CLASS_$_MCMimePartAttachmentDataSource", "_OBJC_CLASS_$_MCMonitoredInvocation", "_OBJC_CLASS_$_MCMonitoredOperation",
	"_OBJC_CLASS_$_MCMovingMessagesProgressEntry", "_OBJC_CLASS_$_MCMutableMessageHeaders", "_OBJC_CLASS_$_MCMutableMessageHeadersFactory",
	"_OBJC_CLASS_$_MCNetworkController", "_OBJC_CLASS_$_MCOutgoingMessage", "_OBJC_CLASS_$_MCPlaceholderArchiveFileWrapper",
	"_OBJC_CLASS_$_MCPlaceholderFileWrapper", "_OBJC_CLASS_$_MCPowerLog", "_OBJC_CLASS_$_MCPowerSourceManager",
	"_OBJC_CLASS_$_MCPreparingToCopyProgressEntry", "_OBJC_CLASS_$_MCPreparingToMoveProgressEntry", "_OBJC_CLASS_$_MCPreparingToSendMessagesProgressEntry",
	"_OBJC_CLASS_$_MCPriorityInvocation", "_OBJC_CLASS_$_MCProgressEntry", "_OBJC_CLASS_$_MCProgressGroup", "_OBJC_CLASS_$_MCProgressManager",
	"_OBJC_CLASS_$_MCQOSInvocation", "_OBJC_CLASS_$_MCQuotaUsage", "_OBJC_CLASS_$_MCRemoteMessage", "_OBJC_CLASS_$_MCRemotePlaceholderFileWrapper",
	"_OBJC_CLASS_$_MCRemoteURLAttachmentDataSource", "_OBJC_CLASS_$_MCResultTaskOperation", "_OBJC_CLASS_$_MCSavingDraftProgressEntry",
	"_OBJC_CLASS_$_MCSendingMessagesProgressEntry", "_OBJC_CLASS_$_MCSharedPreferencesController", "_OBJC_CLASS_$_MCSocket", "_OBJC_CLASS_$_MCSubdata",
	"_OBJC_CLASS_$_MCTask", "_OBJC_CLASS_$_MCTaskHandler", "_OBJC_CLASS_$_MCTaskHandlerOperation", "_OBJC_CLASS_$_MCTaskList",
	"_OBJC_CLASS_$_MCTaskManager", "_OBJC_CLASS_$_MCTaskOperation", "_OBJC_CLASS_$_MCThrowingInvocationOperation",
	"_OBJC_CLASS_$_MCTransferringMessagesProgressEntry", "_OBJC_CLASS_$_MCURLMatch", "_OBJC_CLASS_$_MCURLifier", "_OBJC_CLASS_$_MCWorkerThread",
	"_OBJC_CLASS_$_MailCoreFramework", "_OBJC_CLASS_$__FormatFlowedWriter", "_OBJC_CLASS_$__MCActivityAggregateArrayController",
	"_OBJC_CLASS_$__MCActivityMonitorMultiTarget", "_OBJC_CLASS_$__MCBatchingTimer", "_OBJC_CLASS_$__MCCompositeImageRep",
	"_OBJC_CLASS_$__MCConnectionAttempt", "_OBJC_CLASS_$__MCCredentialRenewalResult", "_OBJC_CLASS_$__MCDisplayNameInfoCacheItem",
	"_OBJC_CLASS_$__MCInvocationOperation", "_OBJC_CLASS_$__MCMemoryMessage", "_OBJC_CLASS_$__MCMimeEnrichedReader",
	"_OBJC_CLASS_$__MCMimeEnrichedReaderCommandStackEntry", "_OBJC_CLASS_$__MCMimeEnrichedState", "_OBJC_CLASS_$__MCMimeEnrichedWriter",
	"_OBJC_CLASS_$__MCMimeEnrichedWriterCommandStackEntry", "_OBJC_CLASS_$__MCMimeHeaderScanContext", "_OBJC_METACLASS_$_MCActivity",
	"_OBJC_METACLASS_$_MCActivityAggregate", "_OBJC_METACLASS_$_MCActivityAggregator", "_OBJC_METACLASS_$_MCActivityMonitor",
	"_OBJC_METACLASS_$_MCActivityUpdater", "_OBJC_METACLASS_$_MCAddressManager", "_OBJC_METACLASS_$_MCAggregablePowerLog",
	"_OBJC_METACLASS_$_MCAggregateActivity", "_OBJC_METACLASS_$_MCAppleScriptAttachment", "_OBJC_METACLASS_$_MCArchiveFileWrapper",
	"_OBJC_METACLASS_$_MCAttachment", "_OBJC_METACLASS_$_MCAttachmentWrappingTextAttachment", "_OBJC_METACLASS_$_MCByteStatusProgressEntry",
	"_OBJC_METACLASS_$_MCCIDURLProtocol", "_OBJC_METACLASS_$_MCCheckingForMailProgressEntry", "_OBJC_METACLASS_$_MCConnectingProgressEntry",
	"_OBJC_METACLASS_$_MCConnection", "_OBJC_METACLASS_$_MCContactsManager", "_OBJC_METACLASS_$_MCCopyingMessagesProgressEntry",
	"_OBJC_METACLASS_$_MCDataAttachmentDataSource", "_OBJC_METACLASS_$_MCDataScanner", "_OBJC_METACLASS_$_MCDateClassifier",
	"_OBJC_METACLASS_$_MCDateFormatterFactory", "_OBJC_METACLASS_$_MCDateParser", "_OBJC_METACLASS_$_MCDeterminateUnitProgressEntry",
	"_OBJC_METACLASS_$_MCDiscretionaryWorkScheduler", "_OBJC_METACLASS_$_MCDisplayNameInfo", "_OBJC_METACLASS_$_MCDisplayNameManager",
	"_OBJC_METACLASS_$_MCDownloadingMessagesProgressEntry", "_OBJC_METACLASS_$_MCFileTypeInfo", "_OBJC_METACLASS_$_MCFileURLAttachmentDataSource",
	"_OBJC_METACLASS_$_MCFileWrapper", "_OBJC_METACLASS_$_MCFileWrapperAttachmentDataSource", "_OBJC_METACLASS_$_MCImageJunkMetadata",
	"_OBJC_METACLASS_$_MCIndexingMessagesProgressEntry", "_OBJC_METACLASS_$_MCInvocationQueue", "_OBJC_METACLASS_$_MCJunkRecorder",
	"_OBJC_METACLASS_$_MCKeychainManager", "_OBJC_METACLASS_$_MCMemoryDataSource", "_OBJC_METACLASS_$_MCMessage",
	"_OBJC_METACLASS_$_MCMessageAttachmentMetadatum", "_OBJC_METACLASS_$_MCMessageBody", "_OBJC_METACLASS_$_MCMessageDecoder",
	"_OBJC_METACLASS_$_MCMessageGenerator", "_OBJC_METACLASS_$_MCMessageHeaders", "_OBJC_METACLASS_$_MCMessageTracer",
	"_OBJC_METACLASS_$_MCMessageURLProtocol", "_OBJC_METACLASS_$_MCMimeCharset", "_OBJC_METACLASS_$_MCMimeDataEncoding", "_OBJC_METACLASS_$_MCMimePart",
	"_OBJC_METACLASS_$_MCMimePartAttachmentDataSource", "_OBJC_METACLASS_$_MCMonitoredInvocation", "_OBJC_METACLASS_$_MCMonitoredOperation",
	"_OBJC_METACLASS_$_MCMovingMessagesProgressEntry", "_OBJC_METACLASS_$_MCMutableMessageHeaders", "_OBJC_METACLASS_$_MCMutableMessageHeadersFactory",
	"_OBJC_METACLASS_$_MCNetworkController", "_OBJC_METACLASS_$_MCOutgoingMessage", "_OBJC_METACLASS_$_MCPlaceholderArchiveFileWrapper",
	"_OBJC_METACLASS_$_MCPlaceholderFileWrapper", "_OBJC_METACLASS_$_MCPowerLog", "_OBJC_METACLASS_$_MCPowerSourceManager",
	"_OBJC_METACLASS_$_MCPreparingToCopyProgressEntry", "_OBJC_METACLASS_$_MCPreparingToMoveProgressEntry",
	"_OBJC_METACLASS_$_MCPreparingToSendMessagesProgressEntry", "_OBJC_METACLASS_$_MCPriorityInvocation", "_OBJC_METACLASS_$_MCProgressEntry",
	"_OBJC_METACLASS_$_MCProgressGroup", "_OBJC_METACLASS_$_MCProgressManager", "_OBJC_METACLASS_$_MCQOSInvocation", "_OBJC_METACLASS_$_MCQuotaUsage",
	"_OBJC_METACLASS_$_MCRemoteMessage", "_OBJC_METACLASS_$_MCRemotePlaceholderFileWrapper", "_OBJC_METACLASS_$_MCRemoteURLAttachmentDataSource",
	"_OBJC_METACLASS_$_MCResultTaskOperation", "_OBJC_METACLASS_$_MCSavingDraftProgressEntry", "_OBJC_METACLASS_$_MCSendingMessagesProgressEntry",
	"_OBJC_METACLASS_$_MCSharedPreferencesController", "_OBJC_METACLASS_$_MCSocket", "_OBJC_METACLASS_$_MCSubdata", "_OBJC_METACLASS_$_MCTask",
	"_OBJC_METACLASS_$_MCTaskHandler", "_OBJC_METACLASS_$_MCTaskHandlerOperation", "_OBJC_METACLASS_$_MCTaskList", "_OBJC_METACLASS_$_MCTaskManager",
	"_OBJC_METACLASS_$_MCTaskOperation", "_OBJC_METACLASS_$_MCThrowingInvocationOperation", "_OBJC_METACLASS_$_MCTransferringMessagesProgressEntry",
	"_OBJC_METACLASS_$_MCURLMatch", "_OBJC_METACLASS_$_MCURLifier", "_OBJC_METACLASS_$_MCWorkerThread", "_OBJC_METACLASS_$_MailCoreFramework",
	"_OBJC_METACLASS_$__FormatFlowedWriter", "_OBJC_METACLASS_$__MCActivityAggregateArrayController", "_OBJC_METACLASS_$__MCActivityMonitorMultiTarget",
	"_OBJC_METACLASS_$__MCBatchingTimer", "_OBJC_METACLASS_$__MCCompositeImageRep", "_OBJC_METACLASS_$__MCConnectionAttempt",
	"_OBJC_METACLASS_$__MCCredentialRenewalResult", "_OBJC_METACLASS_$__MCDisplayNameInfoCacheItem", "_OBJC_METACLASS_$__MCInvocationOperation",
	"_OBJC_METACLASS_$__MCMemoryMessage", "_OBJC_METACLASS_$__MCMimeEnrichedReader", "_OBJC_METACLASS_$__MCMimeEnrichedReaderCommandStackEntry",
	"_OBJC_METACLASS_$__MCMimeEnrichedState", "_OBJC_METACLASS_$__MCMimeEnrichedWriter", "_OBJC_METACLASS_$__MCMimeEnrichedWriterCommandStackEntry",
	"_OBJC_METACLASS_$__MCMimeHeaderScanContext", "_StringWriterNewString", "__ef_log_MCProgressGroup", "_createInternetMessageDateFormatter",
	"_kQuotingColorListExpectedCount", "_mf_stat", "_sCommandSpecTable", "_sStringKeyMimeAttachmentFilename",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"DefaultsKeyUserOptedIntoAttachmentSending", "UserOptedIntoAttachmentSending"}, {"ECMessageHeaderKeyReceivedSpf", "received-spf"},
	{"MCAccountBecameReachableNotification", "AccountBecameReachableNotification"}, {"MCAccountTypeEWS", "Exchange"}, {"MCAccountTypeIMAP", "IMAP"},
	{"MCAccountTypePOP", "POP"}, {"MCAccountTypeSMTP", "SMTP"}, {"MCArchiveNameMailDropImages", "Images.zip"},
	{"MCAttachmentDidFinishReadingNotification", "MessageAttachmentDidFinishReading"}, {"MCCIDURLProtocolScheme", "cid"},
	{"MCCompositeImageNSCompositeOperationKey", "CompositeImageNSCompositeOperation"}, {"MCCompositeImageNSImageKey", "CompositeImageNSImage"},
	{"MCCompositeImageNSRectKey", "CompositeImageNSRect"},
	{"MCContactsManagerDidChangeContactsNotification", "MCContactsManagerDidChangeContactsNotification"},
	{"MCConversationAlgorithmTracerIdentifier", "com.apple.mail.threads"}, {"MCDefaultsKeyAutoSelectFont", "AutoSelectFont"},
	{"MCDefaultsKeyColorQuotedText", "ColorQuoterColorIncoming"}, {"MCDefaultsKeyCustomHeaders", "CustomHeaders"},
	{"MCDefaultsKeyHeaderDetail", "HeaderDetail"}, {"MCDefaultsKeyLogBodyHash", "LogBodyHash"}, {"MCDefaultsKeyQuotingColorList", "ColorQuoterColorList"},
	{"MCDirectoryNameSavedAttachments", "com.apple.mail.SavedAttachment"}, {"MCDisplayNameDidChangeNotification", "MCDisplayNameDidChangeNotification"},
	{"MCErrorKeyExpirationDate", "ExpirationDate"}, {"MCErrorKeySMIMESignerStatus", "SMIMESignerStatus"},
	{"MCErrorKeySMIMETrustEvaluation", "SMIMETrustEvaluation"}, {"MCErrorKeyServerResponse", "ServerResponse"},
	{"MCExchangeMessageTracerIdentifier", "com.apple.exchange.mail"}, {"MCFileWrapperKeyArchiveData", "archiveData"},
	{"MCFileWrapperKeyArchiveType", "archiveType"}, {"MCFileWrapperKeyChildren", "children"}, {"MCFileWrapperKeyData", "data"},
	{"MCFileWrapperKeyDestination", "dest"}, {"MCFileWrapperKeyFileAttributes", "attrs"}, {"MCFileWrapperKeyIcon", "icon"},
	{"MCFileWrapperKeyName", "name"}, {"MCFileWrapperKeyPartNumber", "partNumber"}, {"MCFileWrapperKeyPlaceholder", "placeholder"},
	{"MCFileWrapperKeyPrivateData", "fileWrapper"}, {"MCFileWrapperKeyRemoteURL", "remote url"}, {"MCFileWrapperKeyRemotelyAccessed", "remotely accessed"},
	{"MCFileWrapperKeyType", "type"}, {"MCFlagKeyColorWasSetManually", "MessageColorWasSetManually"}, {"MCFlagKeyDeleted", "MessageIsDeleted"},
	{"MCFlagKeyDraft", "MessageIsDraft"}, {"MCFlagKeyEncrypted", "MessageIsEncrypted"}, {"MCFlagKeyEncryptedByExtension", "MessageEncryptedByExtension"},
	{"MCFlagKeyFlagChangeReason", "MessageFlagChangeReason"}, {"MCFlagKeyFlagColor", "MessageFlagColor"}, {"MCFlagKeyFlagged", "MessageIsFlagged"},
	{"MCFlagKeyFontSizeDelta", "MessageFontSizeDelta"}, {"MCFlagKeyForwarded", "MessageWasForwarded"},
	{"MCFlagKeyHighlightTextInTOC", "MessageHighlightTextInTOC"}, {"MCFlagKeyIsJunk", "MessageIsJunk"}, {"MCFlagKeyIsNotJunk", "MessageIsNotJunk"},
	{"MCFlagKeyIsPartial", "MessageIsPartial"}, {"MCFlagKeyJunkMailLevel", "MessageJunkMailLevel"},
	{"MCFlagKeyJunkMailLevelRecorded", "MessageJunkMailLevelRecorded"}, {"MCFlagKeyMailDropPlaceholderMessage", "MessageMailDropPlaceholderMessage"},
	{"MCFlagKeyMessageColor", "MessageColor"}, {"MCFlagKeyMessageColorHasBeenEvaluated", "MessageColorHasBeenEvaluated"},
	{"MCFlagKeyMessageHasBeenViewed", "MessageHasBeenViewed"}, {"MCFlagKeyMessageViewedDate", "MessageViewedDate"},
	{"MCFlagKeyNumberOfAttachments", "MessageNumberOfAttachments"}, {"MCFlagKeyParentalControlState", "MessageParentalControlState"},
	{"MCFlagKeyPartsHaveBeenCached", "MessagePartsHaveBeenCached"}, {"MCFlagKeyPriorityLevel", "MessagePriorityLevel"}, {"MCFlagKeyRead", "MessageIsRead"},
	{"MCFlagKeyRedirected", "MessageWasRedirected"}, {"MCFlagKeyReplied", "MessageWasRepliedTo"}, {"MCFlagKeySigned", "MessageIsSigned"},
	{"MCFlagKeySignedByExtension", "MessageSignedByExtension"}, {"MCFlagKeyTouchedByCleanup", "MessageIsTouchedByCleanup"},
	{"MCFlagKeyWasActedOnByExtension", "MessageWasActedOnByExtension"},
	{"MCFullScreenComposeFinishedIdentifier", "com.apple.mail.fullScreenComposeFinished"}, {"MCHeaderDictionaryKeyLabel", "label"},
	{"MCHeaderDictionaryKeyOrderedKeys", "ordered keys"}, {"MCHeaderDictionaryKeyValueList", "value list"},
	{"MCHeaderDictionaryKeyValueString", "value string"}, {"MCHeaderKeyComments", "comments"}, {"MCHeaderKeyFlag", "Flag"},
	{"MCHeaderKeyKeywords", "keywords"}, {"MCHeaderKeyResentBcc", "resent-bcc"}, {"MCHeaderKeyResentSender", "resent-sender"},
	{"MCHeaderKeySender", "sender"}, {"MCHeaderKeyXForefrontAntispamReport", "X-Forefront-Antispam-Report"},
	{"MCHeaderKeyXMailCalendarPart", "x-mail-calendar-part"}, {"MCHeaderKeyXPCAddresses", "x-apple-mail-parental-control-addresses"},
	{"MCHeaderKeyXPCRequest", "x-apple-mail-parental-control-request"}, {"MCHeaderKeyXPCResponse", "x-apple-mail-parental-control-response"},
	{"MCHeaderKeyXRecipientsApproved", "x-apple-recipients-approved"}, {"MCHeaderKeyXRecipientsRejected", "x-apple-recipients-rejected"},
	{"MCHeaderKeyXRecipientsWaitingForApproval", "x-apple-recipients-waiting-for-approval"}, {"MCHeaderKeyXSpamFlag", "x-spam-flag"},
	{"MCHeaderKeyXSpamStatus", "x-spam-status"}, {"MCHeaderKeyXUniformTypeIdentifier", "x-uniform-type-identifier"},
	{"MCHelpAnchorConnectionRefused", "mlhlp1189"}, {"MCHelpAnchorConnectionTimedOut", "mlhlp1189"}, {"MCHelpAnchorFailedLogin", "mlhlp1128"},
	{"MCHelpAnchorFailedSASL", "mlhlp1128"}, {"MCHelpAnchorHostUnreachable", "mlhlp1131"}, {"MCHelpAnchorSSLConnectionFailureFormat", "mlhlp1072"},
	{"MCHelpAnchorTLSNotSupportedFormat", "mlhlp1072"}, {"MCIMAPMessageTracerIdentifier", "com.apple.mail.imap"},
	{"MCMailBundleIdentifier", "com.apple.mail"}, {"MCMailDaemonBundleIdentifier", "com.apple.email.maild"},
	{"MCMailDataclassPropertyIMAPAuthenticationScheme", "imapAuthenticationScheme"}, {"MCMailDataclassPropertyLegacyUID", "legacyUID"},
	{"MCMailDataclassPropertySMTPAuthenticationScheme", "smtpAuthenticationScheme"}, {"MCMailErrorDomain", "MCMailErrorDomain"},
	{"MCMailErrorInvalidSigningIdentityTrustKey", "MCMailErrorInvalidSigningIdentityTrust"},
	{"MCMailServiceAgentBundleIdentifier", "com.apple.MailServiceAgent"},
	{"MCMailSpotlightIndexExtensionBundleIdentifier", "com.apple.mail.SpotlightIndexExtension"},
	{"MCMailboxDidEndSyncNotification", "MFMailboxDidEndSyncNotification"}, {"MCMailboxDidStartSyncNotification", "MFMailboxDidStartSyncNotification"},
	{"MCMailboxDoubleSuffixTracerIdentifier", "com.apple.mail.mailbox.doubleSuffix"},
	{"MCMessageDataSourceMessagesCompactedNotification", "MCMessageDataSourceMessagesCompactedNotification"},
	{"MCMessageDataSourceMessagesDeletedNotification", "MCMessageDataSourceMessagesDeletedNotification"},
	{"MCMessageDataSourceMessagesReadNotification", "MCMessageDataSourceMessagesReadNotification"}, {"MCMessageScheme", "message"},
	{"MCMessageURLPrefix", "message:"}, {"MCMigrationAttachmentCountIdentifier", "com.apple.mail.migration.attachmentCount2"},
	{"MCMigrationEmlxCountIdentifier", "com.apple.mail.migration.emlxCount2"},
	{"MCMigrationLostEmlxCountIdentifier", "com.apple.mail.migration.lostEmlxCount2"},
	{"MCMigrationMessageCountIdentifier", "com.apple.mail.migration.messageCount2"},
	{"MCMimeCompleteTypeAttachment", "application/x-apple-msg-attachment"}, {"MCMimeHtmlClassPlainTextBody", "ApplePlainTextBody"},
	{"MCMonitoredActivityDidAddActivityTarget", "MonitoredActivityDidAddActivityTarget"},
	{"MCMonitoredActivityDidRemoveActivityTarget", "MonitoredActivityDidRemoveActivityTarget"}, {"MCMonitoredActivityEnded", "MonitoredActivityEnded"},
	{"MCMonitoredActivityStarted", "MonitoredActivityStarted"},
	{"MCNetworkConfigurationDidChangeNotification", "NetworkConfigurationDidChangeNotification"},
	{"MCNewUnreadMailReceivedNotification", "MCNewUnreadMailReceived"}, {"MCNotificationKeyMailbox", "MFNotificationKeyMailbox"},
	{"MCNotificationKeyMessages", "messages"}, {"MCNotificationKeyOldMessagesByNewMessage", "oldMessagesByNewMessage"},
	{"MCNotificationKeySecondaryMessages", "secondaryMessages"}, {"MCPowerManagerTracerIdentifier", "com.apple.sleepservices.mailData"},
	{"MCProgressKeyWorkScheduler", "UserInfoKeyWorkScheduler"}, {"MCProgressUserInfoKeyConnectingAccount", "MCConnectingAccount"},
	{"MCProgressUserInfoKeyFoundMessages", "MCFoundMessages"}, {"MCProgressUserInfoKeyFoundNewUnreadMessageInInbox", "MCFoundNewUnreadMessageInInbox"},
	{"MCProgressUserInfoKeySizeInBytes", "MCSizeInBytes"}, {"MCProgressUserInfoKeyUserInitiated", "MCUserInitiated"},
	{"MCProgressUserInfoKeyUserSearching", "MCUserSearching"}, {"MCQuoteLevelAttributeName", "MessageQuoteLevelAttributeName"},
	{"MCSharedPreferencesDidChangeNotification", "MCSharedPreferencesDidChange"}, {"MCSignatureAttributeName", "SignatureAttributeName"},
	{"MCSocketRunLoopMode", "com.apple.MailCore.MCSocket"}, {"MCSpotlightAttributeIsRemoteAttachment", "com_apple_mail_isRemoteAttachment"},
	{"MCStringKeyActivityCanceledStatus", "ActivityCanceledStatus"}, {"MCStringKeyAuthNotSupportedFormat", "AuthNotSupportedFormat%1$@%2$@%3$@"},
	{"MCStringKeyConnectingToServerFormat", "ConnectingToServerFormat%1$@"}, {"MCStringKeyConnectionRefused", "ConnectionRefused%1$@%2$ld"},
	{"MCStringKeyConnectionRefusedDefaultPorts", "ConnectionRefusedDefaultPorts%1$@"}, {"MCStringKeyConnectionTimedOut", "ConnectionTimedOut%1$@%2$ld"},
	{"MCStringKeyConnectionTimedOutDefaultPorts", "ConnectionTimedOutDefaultPorts%1$@"}, {"MCStringKeyDeliveryMessage", "DeliveryMessage"},
	{"MCStringKeyFailedLogin", "FailedLogin"}, {"MCStringKeyFailedSASL", "FailedSASL%1$@%2$@%3$@"},
	{"MCStringKeyGenericConnectFailed", "GenericConnectFailed%1$@%2$ld"},
	{"MCStringKeyGenericConnectFailedDefaultPorts", "GenericConnectFailedDefaultPorts%1$@"}, {"MCStringKeyHostUnreachable", "HostUnreachable%1$@%2$ld"},
	{"MCStringKeyHostUnreachableDefaultPorts", "HostUnreachableDefaultPorts%1$@"},
	{"MCStringKeyInsecurePasswordDescription", "InsecurePasswordDescription"},
	{"MCStringKeyInsecurePasswordDialogTitle", "InsecurePasswordDialogTitle%1$@"}, {"MCStringKeyNoSubject", "NoSubject"},
	{"MCStringKeyOpeningMailbox", "OpeningMailbox"}, {"MCStringKeyPOPLoggingInFormat", "POPLoggingInFormat%1$@"},
	{"MCStringKeyPluralInActivity", "PluralInActivity"}, {"MCStringKeyProgressNameDownloadingMessages", "ProgressNameDownloadingMessages"},
	{"MCStringKeyRebuildingMailboxFormat", "RebuildingMailboxFormat"}, {"MCStringKeySMIMECantEncryptTitle", "SMIMECantEncryptTitle"},
	{"MCStringKeySMIMEMissingEncryptionCertMessage", "SMIMEMissingEncryptionCertMessage%1$@"},
	{"MCStringKeySMIMEMissingEncryptionCertMessages", "SMIMEMissingEncryptionCertMessages%1$@"},
	{"MCStringKeySMIMENoRecipientsMessage", "SMIMENoRecipientsMessage"}, {"MCStringKeySSLAlertFormat", "SSLAlertFormat%1$@"},
	{"MCStringKeySSLCertExpired", "SSLCertExpired"}, {"MCStringKeySSLCertNotYetValid", "SSLCertNotYetValid"},
	{"MCStringKeySSLCertUntrusted", "SSLCertUntrusted"}, {"MCStringKeySSLConnectionFailureFormat", "SSLConnectionFailureFormat%1$@%2$ld"},
	{"MCStringKeySSLConnectionFailureFormatDefaultPorts", "SSLConnectionFailureFormatDefaultPorts%1$@"},
	{"MCStringKeySSLGenericConnectError", "SSLGenericConnectError"}, {"MCStringKeySSLUnknownRootCert", "SSLUnknownRootCert"},
	{"MCStringKeySingleInActivity", "SingleInActivity"}, {"MCStringKeyTLSNotSupportedFormat", "TLSNotSupportedFormat%1$@%2$@%3$ld"},
	{"MCStringKeyTransferringMessages", "TransferringMessages"}, {"MCSubjectAttributeName", "MessageSubjectAttributeName"},
	{"MCTNEFAttachmentTracerIdentifier", "com.apple.mail.tnef"}, {"MCUTTypeMailMessage", "com.apple.mail.emlx"},
	{"MCV2ComplexMigrationTracerExternalIdentifier", "com.apple.mail.migration.external.v2.complex"},
	{"MCV2ComplexMigrationTracerIdentifier", "com.apple.mail.migration.v2.complex"},
	{"MCV2SimpleMigrationTracerExternalIdentifier", "com.apple.mail.migration.external.v2.simple"},
	{"MCV2SimpleMigrationTracerIdentifier", "com.apple.mail.migration.v2.simple"}, {"MCVerifyCredentialsKeyDiscoverBestSettings", "DiscoverBestSettings"},
	{"MimePartOptionParseTextOnly", "MimePartOptionParseTextOnly"}, {"sCommandSpecTable", "bold"},
	{"sStringKeyMimeAttachmentFilename", "MimeAttachmentFilename"},
};

static const char *const kFunctions[] = {
	"MCAllowInternalDiagnostics", "MCByteBufferAbandonBuffer", "MCByteBufferAppendCString", "MCByteBufferData", "MCByteBufferWithCapacity",
	"MCCreateFlagChangeDictionary", "MCCreateStringFromHeaderData", "MCDescriptionForMessageFlags", "MCDescriptionForMessagePriority",
	"MCFlagChangeDictionaryForFlagChange", "MCFlagChangeDictionaryStrippingServerFlags", "MCFlagChangeObjectForFlagChangeDictionary",
	"MCFlagsObjectForFlags", "MCGetFlagsAndMaskForFlagChange", "MCGetFlagsAndMaskForFlagChangeDictionary",
	"MCMessageFlagColorFromECMessageFlagColor", "MCMessageFlagsForECMessageFlags", "MCRegisterDiagnostics",
 "MFOldRangeOfBytes", "MFRangeOfBytes", "StringWriterNewString", "_ef_log_MCProgressGroup",
	"createInternetMessageDateFormatter", "mf_stat",
};

// Constants: data in __TEXT,__const with the bytes that macOS 26.7.3 has.
static const struct { const char *name; size_t size; unsigned long long bytes; } kConstants[] = {
	{"MCNoUsageInfo", 8, 0x7fffffffffffffffULL},
	{"MCQuoteIndent", 8, 0x4024000000000000ULL},
	{"MCSnippetCalculationThreshold", 8, 0x4122750000000000ULL},
	{"kQuotingColorListExpectedCount", 8, 0x0000000000000003ULL},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 108,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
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
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++has_ext;
				else if (strstr(nm, "/EmailFoundation.framework/") && ends_with(nm, "/EmailFoundation")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
	{"MCAggregablePowerLog", "MCPowerLog"},
	{"MCAggregateActivity", "MCActivity"},
	{"MCArchiveFileWrapper", "MCFileWrapper"},
	{"MCAttachmentWrappingTextAttachment", "NSTextAttachment"},
	{"MCByteStatusProgressEntry", "MCProgressEntry"},
	{"MCCIDURLProtocol", "NSURLProtocol"},
	{"MCCheckingForMailProgressEntry", "MCProgressEntry"},
	{"MCConnectingProgressEntry", "MCProgressEntry"},
	{"MCCopyingMessagesProgressEntry", "MCDeterminateUnitProgressEntry"},
	{"MCDeterminateUnitProgressEntry", "MCProgressEntry"},
	{"MCDownloadingMessagesProgressEntry", "MCDeterminateUnitProgressEntry"},
	{"MCFileWrapper", "EFFileWrapper"},
	{"MCIndexingMessagesProgressEntry", "MCProgressEntry"},
	{"MCInvocationQueue", "NSOperationQueue"},
	{"MCMessageURLProtocol", "NSURLProtocol"},
	{"MCMonitoredInvocation", "MCQOSInvocation"},
	{"MCMonitoredOperation", "NSOperation"},
	{"MCMovingMessagesProgressEntry", "MCDeterminateUnitProgressEntry"},
	{"MCMutableMessageHeaders", "MCMessageHeaders"},
	{"MCOutgoingMessage", "MCMessage"},
	{"MCPlaceholderArchiveFileWrapper", "MCArchiveFileWrapper"},
	{"MCPlaceholderFileWrapper", "MCFileWrapper"},
	{"MCPreparingToCopyProgressEntry", "MCTransferringMessagesProgressEntry"},
	{"MCPreparingToMoveProgressEntry", "MCTransferringMessagesProgressEntry"},
	{"MCPreparingToSendMessagesProgressEntry", "MCByteStatusProgressEntry"},
	{"MCPriorityInvocation", "MCQOSInvocation"},
	{"MCQOSInvocation", "NSInvocation"},
	{"MCRemoteMessage", "MCMessage"},
	{"MCRemotePlaceholderFileWrapper", "MCPlaceholderFileWrapper"},
	{"MCResultTaskOperation", "MCTaskOperation"},
	{"MCSavingDraftProgressEntry", "MCByteStatusProgressEntry"},
	{"MCSendingMessagesProgressEntry", "MCByteStatusProgressEntry"},
	{"MCSubdata", "NSData"},
	{"MCTask", "MCActivity"},
	{"MCTaskHandlerOperation", "NSOperation"},
	{"MCTaskOperation", "NSBlockOperation"},
	{"MCThrowingInvocationOperation", "NSInvocationOperation"},
	{"MCTransferringMessagesProgressEntry", "MCDeterminateUnitProgressEntry"},
	{"_MCActivityAggregateArrayController", "NSArrayController"},
	{"_MCCompositeImageRep", "NSImageRep"},
	{"_MCInvocationOperation", "MCThrowingInvocationOperation"},
	{"_MCMemoryMessage", "MCMessage"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"mcPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"mcPipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"mcClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"mcClosedClsIndSel"), 0, name);
	// A plain init of an NSInvocation gives nil, and Darling's NSFileWrapper gives subclasses one shared object.
	if ([cls isSubclassOfClass:[NSInvocation class]] || [cls isSubclassOfClass:[NSFileWrapper class]]) return f;
	BOOL gui = [cls isSubclassOfClass:[NSResponder class]];
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) { fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]); }
	if (!inst && gui) { printf("SKIP instance of %s: init failed (no window server?)\n", name); return f; }
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"mcPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"mcPipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"mcClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"mcClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

/* Neither can be copied: NSCopying is not implemented. */
static int plainAgentDeallocs;

@interface PlainAgent : NSObject @end
@implementation PlainAgent
- (void)dealloc { ++plainAgentDeallocs; [super dealloc]; }
@end
@interface AgentApplication : NSApplication @end
@implementation AgentApplication @end

/* Mail passes its application object as the user agent. The application case needs a display. */
static int check_user_agent(id framework)
{
	int f = 0;
	plainAgentDeallocs = 0;
	PlainAgent *plain = [PlainAgent new];
	[framework setUserAgent:plain];
	[plain release];
	@autoreleasepool {
		if ([framework userAgent] != plain) { fprintf(stderr, "FAIL userAgent plain object\n"); ++f; }
	}
	if (plainAgentDeallocs != 0) { fprintf(stderr, "FAIL userAgent is not retained\n"); ++f; }
	[framework setUserAgent:nil];
	if (plainAgentDeallocs != 1) { fprintf(stderr, "FAIL userAgent is not released: %d\n", plainAgentDeallocs); ++f; }
	if (getenv("DISPLAY") || getenv("WAYLAND_DISPLAY")) {
		id application = [AgentApplication sharedApplication];
		[framework setUserAgent:application];
		if (![application isKindOfClass:[AgentApplication class]] || [framework userAgent] != application) { fprintf(stderr, "FAIL userAgent application object\n"); ++f; }
		printf("userAgent cases run: plain object, application object\n");
	} else {
		printf("userAgent cases run: plain object (application object skipped: no display)\n");
	}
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
		const char *subsystem = MCLogSubsystem();
		if (!subsystem || strcmp(subsystem, "com.apple.mail")) { fprintf(stderr, "FAIL MCLogSubsystem\n"); ++f; }
		if (MCUnifiedFractionDoneIndeterminateValue != -1.0 || MCUnifiedFractionDoneInvisibleValue != 2.0) { fprintf(stderr, "FAIL C constants\n"); ++f; }
		for (NSArray *shared in @[@[@"MCDisplayNameManager", @"sharedInstance"], @[@"MCProgressManager", @"sharedInstance"], @[@"MCSharedPreferencesController", @"sharedInstance"]]) {
			Class cls = NSClassFromString(shared[0]); id object = [cls performSelector:NSSelectorFromString(shared[1])];
			if (![object isKindOfClass:cls] || object != [cls performSelector:NSSelectorFromString(shared[1])]) { fprintf(stderr, "FAIL shared %s\n", [shared[0] UTF8String]); ++f; }
		}
		if (![MailCoreFramework respondsToSelector:@selector(setUserAgent:)] ||
		    ![MailCoreFramework respondsToSelector:@selector(userAgent)] ||
		    ![MailCoreFramework respondsToSelector:@selector(bundle)]) {
			fprintf(stderr, "FAIL MailCoreFramework selectors missing\n"); ++f;
		} else {
			if ([MailCoreFramework userAgent] != nil) { fprintf(stderr, "FAIL MailCoreFramework initial userAgent\n"); ++f; }
			f += check_user_agent([MailCoreFramework class]);
			[MailCoreFramework setUserAgent:nil];
			if ([MailCoreFramework userAgent] != nil) { fprintf(stderr, "FAIL MailCoreFramework userAgent clear\n"); ++f; }
			NSBundle *b = [MailCoreFramework bundle];
			if (![b isKindOfClass:[NSBundle class]] || b != [NSBundle bundleForClass:[MailCoreFramework class]]) {
				fprintf(stderr, "FAIL MailCoreFramework bundle\n"); ++f;
			}
		}
		MCSharedPreferencesController *prefs = [MCSharedPreferencesController sharedInstance];
		if (![prefs respondsToSelector:@selector(defaultFromAddress)] ||
		    ![prefs respondsToSelector:@selector(disableRemoteContent)]) {
			fprintf(stderr, "FAIL MCSharedPreferencesController selectors missing\n"); ++f;
		} else {
			if ([prefs defaultFromAddress] != nil || [prefs disableRemoteContent]) { fprintf(stderr, "FAIL prefs defaults\n"); ++f; }
			NSMutableString *from = [NSMutableString stringWithString:@"user@example.com"];
			[prefs setDefaultFromAddress:from];
			[from appendString:@".mut"];
			[prefs setDisableRemoteContent:YES];
			if (![[prefs defaultFromAddress] isEqualToString:@"user@example.com"] || ![prefs disableRemoteContent]) {
				fprintf(stderr, "FAIL prefs setters\n"); ++f;
			}
			[prefs setDefaultFromAddress:nil];
			[prefs setDisableRemoteContent:NO];
			if ([prefs defaultFromAddress] != nil || [prefs disableRemoteContent]) { fprintf(stderr, "FAIL prefs reset\n"); ++f; }
		}
		MCActivityMonitor *mon = [MCActivityMonitor currentMonitor];
		if (![mon isKindOfClass:[MCActivityMonitor class]] || mon != [MCActivityMonitor currentMonitor] ||
		    ![mon respondsToSelector:@selector(postActivityStarting)] ||
		    ![mon respondsToSelector:@selector(postActivityFinished)] ||
		    ![mon respondsToSelector:@selector(acquireExclusiveAccessKey)] ||
		    ![mon respondsToSelector:@selector(setPercentDone:withKey:)] ||
		    ![mon respondsToSelector:@selector(relinquishExclusiveAccessKey:)]) { fprintf(stderr, "FAIL currentMonitor\n"); ++f; }
		if ([mon percentDone] != 0.0) { fprintf(stderr, "FAIL initial percentDone\n"); ++f; }
		[mon setPercentDone:0.25];
		if ([mon percentDone] != 0.25) { fprintf(stderr, "FAIL unkeyed setPercentDone:\n"); ++f; }
		NSUInteger key1 = [mon acquireExclusiveAccessKey];
		NSUInteger keyBlocked = [mon acquireExclusiveAccessKey];
		[mon setPercentDone:0.99];
		if ([mon percentDone] != 0.25) { fprintf(stderr, "FAIL unkeyed write while locked\n"); ++f; }
		[mon setPercentDone:0.88 withKey:key1 + 1];
		if ([mon percentDone] != 0.25) { fprintf(stderr, "FAIL wrong-key write while locked\n"); ++f; }
		[mon setPercentDone:0.5 withKey:key1];
		[mon relinquishExclusiveAccessKey:0];
		[mon relinquishExclusiveAccessKey:key1 + 1];
		if (key1 == 0 || keyBlocked != 0 || [mon percentDone] != 0.5 || [mon acquireExclusiveAccessKey] != 0) {
			fprintf(stderr, "FAIL exclusiveAccessKey gating\n"); ++f;
		}
		[mon relinquishExclusiveAccessKey:key1];
		[mon relinquishExclusiveAccessKey:key1]; // double relinquish is safe
		[mon setPercentDone:0.77 withKey:key1]; // stale key rejected when unlocked
		if ([mon percentDone] != 0.5) { fprintf(stderr, "FAIL stale-key write after relinquish\n"); ++f; }
		NSUInteger key2 = [mon acquireExclusiveAccessKey];
		[mon setPercentDone:1.0 withKey:key2];
		[mon relinquishExclusiveAccessKey:key2];
		if (key2 == 0 || key2 == key1 || [mon percentDone] != 1.0) {
			fprintf(stderr, "FAIL exclusiveAccessKey reacquire\n"); ++f;
		}
		NSMutableString *taskName = [NSMutableString stringWithString:@"Compose"];
		[mon setTaskName:taskName];
		[taskName appendString:@"-mutated"];
		[mon setPriority:7];
		[mon setCanBeCancelled:YES];
		[mon postActivityStarting];
		[mon postActivityFinished];
		if (![[mon taskName] isEqualToString:@"Compose"] || [mon priority] != 7 || ![mon canBeCancelled]) { fprintf(stderr, "FAIL monitor properties\n"); ++f; }
		__block MCActivityMonitor *otherMon = nil;
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			@autoreleasepool {
				otherMon = [[MCActivityMonitor currentMonitor] retain];
				dispatch_semaphore_signal(sem);
			}
		});
		dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
		dispatch_release(sem);
		if (![otherMon isKindOfClass:[MCActivityMonitor class]] || otherMon == mon) { fprintf(stderr, "FAIL per-thread monitor\n"); ++f; }
		[otherMon release];
		MCInvocationQueue *iq = [[MCInvocationQueue alloc] initWithMaxConcurrentOperationCount:3];
		if (![iq isKindOfClass:[MCInvocationQueue class]] || [iq maxConcurrentOperationCount] != 3) { fprintf(stderr, "FAIL MCInvocationQueue init\n"); ++f; }
		[iq release];
		if (![@"" containsOnlyWhitespace] || ![@" \t\r\n " containsOnlyWhitespace] || ![@"\u00a0\u2003" containsOnlyWhitespace] || [@"a" containsOnlyWhitespace] || [@" a " containsOnlyWhitespace]) { fprintf(stderr, "FAIL containsOnlyWhitespace\n"); ++f; }
		NSDictionary *numbers = @{@"n": @3, @"s": @"4", @"no": @NO, @"a": @[]};
		if ([numbers integerForKey:@"n"] != 3 || [numbers integerForKey:@"s"] != 4 || [numbers integerForKey:@"a"] || [numbers integerForKey:@"none"]
			|| ![numbers boolForKey:@"n"] || [numbers boolForKey:@"no"] || [numbers boolForKey:@"a"] || [numbers boolForKey:@"none"]) { fprintf(stderr, "FAIL numbers of a dictionary\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mailcore_test: %d\n", f); return 1; }
		printf("PASS: mailcore_test\n");
		return 0;
	}
}
