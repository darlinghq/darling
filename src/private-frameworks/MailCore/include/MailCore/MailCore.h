/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAILCORE_H
#define MAILCORE_H

#include <stdint.h>
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef MAILCORE_EXPORT
#define MAILCORE_EXPORT __attribute__((visibility("default")))
#endif

MAILCORE_EXPORT extern NSString * const DefaultsKeyUserOptedIntoAttachmentSending;
MAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyReceivedSpf;
MAILCORE_EXPORT extern NSString * const MCAccountBecameReachableNotification;
MAILCORE_EXPORT extern NSString * const MCAccountTypeEWS;
MAILCORE_EXPORT extern NSString * const MCAccountTypeIMAP;
MAILCORE_EXPORT extern NSString * const MCAccountTypePOP;
MAILCORE_EXPORT extern NSString * const MCAccountTypeSMTP;
MAILCORE_EXPORT extern NSString * const MCArchiveNameMailDropImages;
MAILCORE_EXPORT extern NSString * const MCAttachmentDidFinishReadingNotification;
MAILCORE_EXPORT extern NSString * const MCCIDURLProtocolScheme;
MAILCORE_EXPORT extern NSString * const MCCompositeImageNSCompositeOperationKey;
MAILCORE_EXPORT extern NSString * const MCCompositeImageNSImageKey;
MAILCORE_EXPORT extern NSString * const MCCompositeImageNSRectKey;
MAILCORE_EXPORT extern NSString * const MCContactsManagerDidChangeContactsNotification;
MAILCORE_EXPORT extern NSString * const MCConversationAlgorithmTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyAutoSelectFont;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyColorQuotedText;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyCustomHeaders;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyHeaderDetail;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyLogBodyHash;
MAILCORE_EXPORT extern NSString * const MCDefaultsKeyQuotingColorList;
MAILCORE_EXPORT extern NSString * const MCDirectoryNameSavedAttachments;
MAILCORE_EXPORT extern NSString * const MCDisplayNameDidChangeNotification;
MAILCORE_EXPORT extern NSString * const MCErrorKeyExpirationDate;
MAILCORE_EXPORT extern NSString * const MCErrorKeySMIMESignerStatus;
MAILCORE_EXPORT extern NSString * const MCErrorKeySMIMETrustEvaluation;
MAILCORE_EXPORT extern NSString * const MCErrorKeyServerResponse;
MAILCORE_EXPORT extern NSString * const MCExchangeMessageTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyArchiveData;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyArchiveType;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyChildren;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyData;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyDestination;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyFileAttributes;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyIcon;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyName;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyPartNumber;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyPlaceholder;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyPrivateData;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyRemoteURL;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyRemotelyAccessed;
MAILCORE_EXPORT extern NSString * const MCFileWrapperKeyType;
MAILCORE_EXPORT extern NSString * const MCFlagKeyColorWasSetManually;
MAILCORE_EXPORT extern NSString * const MCFlagKeyDeleted;
MAILCORE_EXPORT extern NSString * const MCFlagKeyDraft;
MAILCORE_EXPORT extern NSString * const MCFlagKeyEncrypted;
MAILCORE_EXPORT extern NSString * const MCFlagKeyEncryptedByExtension;
MAILCORE_EXPORT extern NSString * const MCFlagKeyFlagChangeReason;
MAILCORE_EXPORT extern NSString * const MCFlagKeyFlagColor;
MAILCORE_EXPORT extern NSString * const MCFlagKeyFlagged;
MAILCORE_EXPORT extern NSString * const MCFlagKeyFontSizeDelta;
MAILCORE_EXPORT extern NSString * const MCFlagKeyForwarded;
MAILCORE_EXPORT extern NSString * const MCFlagKeyHighlightTextInTOC;
MAILCORE_EXPORT extern NSString * const MCFlagKeyIsJunk;
MAILCORE_EXPORT extern NSString * const MCFlagKeyIsNotJunk;
MAILCORE_EXPORT extern NSString * const MCFlagKeyIsPartial;
MAILCORE_EXPORT extern NSString * const MCFlagKeyJunkMailLevel;
MAILCORE_EXPORT extern NSString * const MCFlagKeyJunkMailLevelRecorded;
MAILCORE_EXPORT extern NSString * const MCFlagKeyMailDropPlaceholderMessage;
MAILCORE_EXPORT extern NSString * const MCFlagKeyMessageColor;
MAILCORE_EXPORT extern NSString * const MCFlagKeyMessageColorHasBeenEvaluated;
MAILCORE_EXPORT extern NSString * const MCFlagKeyMessageHasBeenViewed;
MAILCORE_EXPORT extern NSString * const MCFlagKeyMessageViewedDate;
MAILCORE_EXPORT extern NSString * const MCFlagKeyNumberOfAttachments;
MAILCORE_EXPORT extern NSString * const MCFlagKeyParentalControlState;
MAILCORE_EXPORT extern NSString * const MCFlagKeyPartsHaveBeenCached;
MAILCORE_EXPORT extern NSString * const MCFlagKeyPriorityLevel;
MAILCORE_EXPORT extern NSString * const MCFlagKeyRead;
MAILCORE_EXPORT extern NSString * const MCFlagKeyRedirected;
MAILCORE_EXPORT extern NSString * const MCFlagKeyReplied;
MAILCORE_EXPORT extern NSString * const MCFlagKeySigned;
MAILCORE_EXPORT extern NSString * const MCFlagKeySignedByExtension;
MAILCORE_EXPORT extern NSString * const MCFlagKeyTouchedByCleanup;
MAILCORE_EXPORT extern NSString * const MCFlagKeyWasActedOnByExtension;
MAILCORE_EXPORT extern NSString * const MCFullScreenComposeFinishedIdentifier;
MAILCORE_EXPORT extern NSString * const MCHeaderDictionaryKeyLabel;
MAILCORE_EXPORT extern NSString * const MCHeaderDictionaryKeyOrderedKeys;
MAILCORE_EXPORT extern NSString * const MCHeaderDictionaryKeyValueList;
MAILCORE_EXPORT extern NSString * const MCHeaderDictionaryKeyValueString;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyComments;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyFlag;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyKeywords;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyResentBcc;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyResentSender;
MAILCORE_EXPORT extern NSString * const MCHeaderKeySender;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXForefrontAntispamReport;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXMailCalendarPart;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXPCAddresses;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXPCRequest;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXPCResponse;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXRecipientsApproved;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXRecipientsRejected;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXRecipientsWaitingForApproval;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXSpamFlag;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXSpamStatus;
MAILCORE_EXPORT extern NSString * const MCHeaderKeyXUniformTypeIdentifier;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorConnectionRefused;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorConnectionTimedOut;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorFailedLogin;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorFailedSASL;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorHostUnreachable;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorSSLConnectionFailureFormat;
MAILCORE_EXPORT extern NSString * const MCHelpAnchorTLSNotSupportedFormat;
MAILCORE_EXPORT extern NSString * const MCIMAPMessageTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCMailBundleIdentifier;
MAILCORE_EXPORT extern NSString * const MCMailDaemonBundleIdentifier;
MAILCORE_EXPORT extern NSString * const MCMailDataclassPropertyIMAPAuthenticationScheme;
MAILCORE_EXPORT extern NSString * const MCMailDataclassPropertyLegacyUID;
MAILCORE_EXPORT extern NSString * const MCMailDataclassPropertySMTPAuthenticationScheme;
MAILCORE_EXPORT extern NSString * const MCMailErrorDomain;
MAILCORE_EXPORT extern NSString * const MCMailErrorInvalidSigningIdentityTrustKey;
MAILCORE_EXPORT extern NSString * const MCMailServiceAgentBundleIdentifier;
MAILCORE_EXPORT extern NSString * const MCMailSpotlightIndexExtensionBundleIdentifier;
MAILCORE_EXPORT extern NSString * const MCMailboxDidEndSyncNotification;
MAILCORE_EXPORT extern NSString * const MCMailboxDidStartSyncNotification;
MAILCORE_EXPORT extern NSString * const MCMailboxDoubleSuffixTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCMessageDataSourceMessagesCompactedNotification;
MAILCORE_EXPORT extern NSString * const MCMessageDataSourceMessagesDeletedNotification;
MAILCORE_EXPORT extern NSString * const MCMessageDataSourceMessagesReadNotification;
MAILCORE_EXPORT extern NSString * const MCMessageScheme;
MAILCORE_EXPORT extern NSString * const MCMessageURLPrefix;
MAILCORE_EXPORT extern NSString * const MCMigrationAttachmentCountIdentifier;
MAILCORE_EXPORT extern NSString * const MCMigrationEmlxCountIdentifier;
MAILCORE_EXPORT extern NSString * const MCMigrationLostEmlxCountIdentifier;
MAILCORE_EXPORT extern NSString * const MCMigrationMessageCountIdentifier;
MAILCORE_EXPORT extern NSString * const MCMimeCompleteTypeAttachment;
MAILCORE_EXPORT extern NSString * const MCMimeHtmlClassPlainTextBody;
MAILCORE_EXPORT extern NSString * const MCMonitoredActivityDidAddActivityTarget;
MAILCORE_EXPORT extern NSString * const MCMonitoredActivityDidRemoveActivityTarget;
MAILCORE_EXPORT extern NSString * const MCMonitoredActivityEnded;
MAILCORE_EXPORT extern NSString * const MCMonitoredActivityStarted;
MAILCORE_EXPORT extern NSString * const MCNetworkConfigurationDidChangeNotification;
MAILCORE_EXPORT extern NSString * const MCNewUnreadMailReceivedNotification;
MAILCORE_EXPORT extern NSString * const MCNotificationKeyMailbox;
MAILCORE_EXPORT extern NSString * const MCNotificationKeyMessages;
MAILCORE_EXPORT extern NSString * const MCNotificationKeyOldMessagesByNewMessage;
MAILCORE_EXPORT extern NSString * const MCNotificationKeySecondaryMessages;
MAILCORE_EXPORT extern NSString * const MCPowerManagerTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCProgressKeyWorkScheduler;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeyConnectingAccount;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeyFoundMessages;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeyFoundNewUnreadMessageInInbox;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeySizeInBytes;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeyUserInitiated;
MAILCORE_EXPORT extern NSString * const MCProgressUserInfoKeyUserSearching;
MAILCORE_EXPORT extern NSString * const MCQuoteLevelAttributeName;
MAILCORE_EXPORT extern NSString * const MCSharedPreferencesDidChangeNotification;
MAILCORE_EXPORT extern NSString * const MCSignatureAttributeName;
MAILCORE_EXPORT extern NSString * const MCSocketRunLoopMode;
MAILCORE_EXPORT extern NSString * const MCSpotlightAttributeIsRemoteAttachment;
MAILCORE_EXPORT extern NSString * const MCStringKeyActivityCanceledStatus;
MAILCORE_EXPORT extern NSString * const MCStringKeyAuthNotSupportedFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeyConnectingToServerFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeyConnectionRefused;
MAILCORE_EXPORT extern NSString * const MCStringKeyConnectionRefusedDefaultPorts;
MAILCORE_EXPORT extern NSString * const MCStringKeyConnectionTimedOut;
MAILCORE_EXPORT extern NSString * const MCStringKeyConnectionTimedOutDefaultPorts;
MAILCORE_EXPORT extern NSString * const MCStringKeyDeliveryMessage;
MAILCORE_EXPORT extern NSString * const MCStringKeyFailedLogin;
MAILCORE_EXPORT extern NSString * const MCStringKeyFailedSASL;
MAILCORE_EXPORT extern NSString * const MCStringKeyGenericConnectFailed;
MAILCORE_EXPORT extern NSString * const MCStringKeyGenericConnectFailedDefaultPorts;
MAILCORE_EXPORT extern NSString * const MCStringKeyHostUnreachable;
MAILCORE_EXPORT extern NSString * const MCStringKeyHostUnreachableDefaultPorts;
MAILCORE_EXPORT extern NSString * const MCStringKeyInsecurePasswordDescription;
MAILCORE_EXPORT extern NSString * const MCStringKeyInsecurePasswordDialogTitle;
MAILCORE_EXPORT extern NSString * const MCStringKeyNoSubject;
MAILCORE_EXPORT extern NSString * const MCStringKeyOpeningMailbox;
MAILCORE_EXPORT extern NSString * const MCStringKeyPOPLoggingInFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeyPluralInActivity;
MAILCORE_EXPORT extern NSString * const MCStringKeyProgressNameDownloadingMessages;
MAILCORE_EXPORT extern NSString * const MCStringKeyRebuildingMailboxFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeySMIMECantEncryptTitle;
MAILCORE_EXPORT extern NSString * const MCStringKeySMIMEMissingEncryptionCertMessage;
MAILCORE_EXPORT extern NSString * const MCStringKeySMIMEMissingEncryptionCertMessages;
MAILCORE_EXPORT extern NSString * const MCStringKeySMIMENoRecipientsMessage;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLAlertFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLCertExpired;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLCertNotYetValid;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLCertUntrusted;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLConnectionFailureFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLConnectionFailureFormatDefaultPorts;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLGenericConnectError;
MAILCORE_EXPORT extern NSString * const MCStringKeySSLUnknownRootCert;
MAILCORE_EXPORT extern NSString * const MCStringKeySingleInActivity;
MAILCORE_EXPORT extern NSString * const MCStringKeyTLSNotSupportedFormat;
MAILCORE_EXPORT extern NSString * const MCStringKeyTransferringMessages;
MAILCORE_EXPORT extern NSString * const MCSubjectAttributeName;
MAILCORE_EXPORT extern NSString * const MCTNEFAttachmentTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCUTTypeMailMessage;
MAILCORE_EXPORT extern NSString * const MCV2ComplexMigrationTracerExternalIdentifier;
MAILCORE_EXPORT extern NSString * const MCV2ComplexMigrationTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCV2SimpleMigrationTracerExternalIdentifier;
MAILCORE_EXPORT extern NSString * const MCV2SimpleMigrationTracerIdentifier;
MAILCORE_EXPORT extern NSString * const MCVerifyCredentialsKeyDiscoverBestSettings;
MAILCORE_EXPORT extern NSString * const MimePartOptionParseTextOnly;
MAILCORE_EXPORT extern NSString * const sCommandSpecTable;
MAILCORE_EXPORT extern NSString * const sStringKeyMimeAttachmentFilename;

MAILCORE_EXPORT const char *MCLogSubsystem(void);

/* GUESS: signatures unknown. */
MAILCORE_EXPORT void *MCAllowInternalDiagnostics(void);
MAILCORE_EXPORT void *MCByteBufferAbandonBuffer(void);
MAILCORE_EXPORT void *MCByteBufferAppendCString(void);
MAILCORE_EXPORT void *MCByteBufferData(void);
MAILCORE_EXPORT void *MCByteBufferWithCapacity(void);
MAILCORE_EXPORT void *MCCreateFlagChangeDictionary(void);
MAILCORE_EXPORT void *MCCreateStringFromHeaderData(void);
MAILCORE_EXPORT void *MCDescriptionForMessageFlags(void);
MAILCORE_EXPORT void *MCDescriptionForMessagePriority(void);
MAILCORE_EXPORT void *MCFlagChangeDictionaryForFlagChange(void);
MAILCORE_EXPORT void *MCFlagChangeDictionaryStrippingServerFlags(void);
MAILCORE_EXPORT void *MCFlagChangeObjectForFlagChangeDictionary(void);
MAILCORE_EXPORT void *MCFlagsObjectForFlags(void);
MAILCORE_EXPORT void *MCGetFlagsAndMaskForFlagChange(void);
MAILCORE_EXPORT void *MCGetFlagsAndMaskForFlagChangeDictionary(void);
MAILCORE_EXPORT void *MCMessageFlagColorFromECMessageFlagColor(void);
MAILCORE_EXPORT void *MCMessageFlagsForECMessageFlags(void);
MAILCORE_EXPORT extern const int64_t MCNoUsageInfo;
MAILCORE_EXPORT extern const double MCQuoteIndent;
MAILCORE_EXPORT void *MCRegisterDiagnostics(void);
MAILCORE_EXPORT extern const double MCSnippetCalculationThreshold;
MAILCORE_EXPORT void *MFOldRangeOfBytes(void);
MAILCORE_EXPORT void *MFRangeOfBytes(void);
MAILCORE_EXPORT void *StringWriterNewString(void);
MAILCORE_EXPORT void *_ef_log_MCProgressGroup(void);
MAILCORE_EXPORT void *createInternetMessageDateFormatter(void);
MAILCORE_EXPORT extern const int64_t kQuotingColorListExpectedCount;
MAILCORE_EXPORT void *mf_stat(void);

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
MAILCORE_EXPORT extern const double MCUnifiedFractionDoneIndeterminateValue;
MAILCORE_EXPORT extern const double MCUnifiedFractionDoneInvisibleValue;

MAILCORE_EXPORT @interface MCActivity : NSObject @end
MAILCORE_EXPORT @interface MCActivityAggregate : NSObject @end
MAILCORE_EXPORT @interface MCActivityAggregator : NSObject @end
MAILCORE_EXPORT @interface MCActivityMonitor : NSObject @end
MAILCORE_EXPORT @interface MCActivityUpdater : NSObject @end
MAILCORE_EXPORT @interface MCAddressManager : NSObject @end
MAILCORE_EXPORT @interface MCAppleScriptAttachment : NSObject @end
MAILCORE_EXPORT @interface MCAttachment : NSObject @end
MAILCORE_EXPORT @interface MCConnection : NSObject @end
MAILCORE_EXPORT @interface MCContactsManager : NSObject @end
MAILCORE_EXPORT @interface MCDataAttachmentDataSource : NSObject @end
MAILCORE_EXPORT @interface MCDataScanner : NSObject @end
MAILCORE_EXPORT @interface MCDateClassifier : NSObject @end
MAILCORE_EXPORT @interface MCDateFormatterFactory : NSObject @end
MAILCORE_EXPORT @interface MCDateParser : NSObject @end
MAILCORE_EXPORT @interface MCDiscretionaryWorkScheduler : NSObject @end
MAILCORE_EXPORT @interface MCDisplayNameInfo : NSObject @end
MAILCORE_EXPORT @interface MCDisplayNameManager : NSObject @end
MAILCORE_EXPORT @interface MCFileTypeInfo : NSObject @end
MAILCORE_EXPORT @interface MCFileURLAttachmentDataSource : NSObject @end
MAILCORE_EXPORT @interface MCFileWrapperAttachmentDataSource : NSObject @end
MAILCORE_EXPORT @interface MCImageJunkMetadata : NSObject @end
MAILCORE_EXPORT @interface MCJunkRecorder : NSObject @end
MAILCORE_EXPORT @interface MCKeychainManager : NSObject @end
MAILCORE_EXPORT @interface MCMemoryDataSource : NSObject @end
MAILCORE_EXPORT @interface MCMessage : NSObject @end
MAILCORE_EXPORT @interface MCMessageAttachmentMetadatum : NSObject @end
MAILCORE_EXPORT @interface MCMessageBody : NSObject @end
MAILCORE_EXPORT @interface MCMessageDecoder : NSObject @end
MAILCORE_EXPORT @interface MCMessageGenerator : NSObject @end
MAILCORE_EXPORT @interface MCMessageHeaders : NSObject @end
MAILCORE_EXPORT @interface MCMessageTracer : NSObject @end
MAILCORE_EXPORT @interface MCMimeCharset : NSObject @end
MAILCORE_EXPORT @interface MCMimeDataEncoding : NSObject @end
MAILCORE_EXPORT @interface MCMimePart : NSObject @end
MAILCORE_EXPORT @interface MCMimePartAttachmentDataSource : NSObject @end
MAILCORE_EXPORT @interface MCMutableMessageHeadersFactory : NSObject @end
MAILCORE_EXPORT @interface MCNetworkController : NSObject @end
MAILCORE_EXPORT @interface MCPowerLog : NSObject @end
MAILCORE_EXPORT @interface MCPowerSourceManager : NSObject @end
MAILCORE_EXPORT @interface MCProgressEntry : NSObject @end
MAILCORE_EXPORT @interface MCProgressGroup : NSObject @end
MAILCORE_EXPORT @interface MCProgressManager : NSObject @end
MAILCORE_EXPORT @interface MCQuotaUsage : NSObject @end
MAILCORE_EXPORT @interface MCRemoteURLAttachmentDataSource : NSObject @end
MAILCORE_EXPORT @interface MCSharedPreferencesController : NSObject @end
MAILCORE_EXPORT @interface MCSocket : NSObject @end
MAILCORE_EXPORT @interface MCTaskHandler : NSObject @end
MAILCORE_EXPORT @interface MCTaskList : NSObject @end
MAILCORE_EXPORT @interface MCTaskManager : NSObject @end
MAILCORE_EXPORT @interface MCURLMatch : NSObject @end
MAILCORE_EXPORT @interface MCURLifier : NSObject @end
MAILCORE_EXPORT @interface MCWorkerThread : NSObject @end
MAILCORE_EXPORT @interface MailCoreFramework : NSObject @end
MAILCORE_EXPORT @interface _FormatFlowedWriter : NSObject @end
MAILCORE_EXPORT @interface _MCActivityMonitorMultiTarget : NSObject @end
MAILCORE_EXPORT @interface _MCBatchingTimer : NSObject @end
MAILCORE_EXPORT @interface _MCConnectionAttempt : NSObject @end
MAILCORE_EXPORT @interface _MCCredentialRenewalResult : NSObject @end
MAILCORE_EXPORT @interface _MCDisplayNameInfoCacheItem : NSObject @end
MAILCORE_EXPORT @interface _MCMimeEnrichedReader : NSObject @end
MAILCORE_EXPORT @interface _MCMimeEnrichedReaderCommandStackEntry : NSObject @end
MAILCORE_EXPORT @interface _MCMimeEnrichedState : NSObject @end
MAILCORE_EXPORT @interface _MCMimeEnrichedWriter : NSObject @end
MAILCORE_EXPORT @interface _MCMimeEnrichedWriterCommandStackEntry : NSObject @end
MAILCORE_EXPORT @interface _MCMimeHeaderScanContext : NSObject @end
MAILCORE_EXPORT @interface MCAggregablePowerLog : MCPowerLog @end
MAILCORE_EXPORT @interface MCAggregateActivity : MCActivity @end
MAILCORE_EXPORT @interface MCAttachmentWrappingTextAttachment : NSTextAttachment @end
MAILCORE_EXPORT @interface MCByteStatusProgressEntry : MCProgressEntry @end
MAILCORE_EXPORT @interface MCCIDURLProtocol : NSURLProtocol @end
MAILCORE_EXPORT @interface MCCheckingForMailProgressEntry : MCProgressEntry @end
MAILCORE_EXPORT @interface MCConnectingProgressEntry : MCProgressEntry @end
MAILCORE_EXPORT @interface MCDeterminateUnitProgressEntry : MCProgressEntry @end
MAILCORE_EXPORT @interface MCFileWrapper : EFFileWrapper @end
MAILCORE_EXPORT @interface MCIndexingMessagesProgressEntry : MCProgressEntry @end
MAILCORE_EXPORT @interface MCInvocationQueue : NSOperationQueue @end
MAILCORE_EXPORT @interface MCMessageURLProtocol : NSURLProtocol @end
MAILCORE_EXPORT @interface MCMonitoredOperation : NSOperation @end
MAILCORE_EXPORT @interface MCMutableMessageHeaders : MCMessageHeaders @end
MAILCORE_EXPORT @interface MCOutgoingMessage : MCMessage @end
MAILCORE_EXPORT @interface MCQOSInvocation : NSInvocation @end
MAILCORE_EXPORT @interface MCRemoteMessage : MCMessage @end
MAILCORE_EXPORT @interface MCSubdata : NSData @end
MAILCORE_EXPORT @interface MCTask : MCActivity @end
MAILCORE_EXPORT @interface MCTaskHandlerOperation : NSOperation @end
MAILCORE_EXPORT @interface MCTaskOperation : NSBlockOperation @end
MAILCORE_EXPORT @interface MCThrowingInvocationOperation : NSInvocationOperation @end
MAILCORE_EXPORT @interface _MCActivityAggregateArrayController : NSArrayController @end
MAILCORE_EXPORT @interface _MCCompositeImageRep : NSImageRep @end
MAILCORE_EXPORT @interface _MCMemoryMessage : MCMessage @end
MAILCORE_EXPORT @interface MCArchiveFileWrapper : MCFileWrapper @end
MAILCORE_EXPORT @interface MCCopyingMessagesProgressEntry : MCDeterminateUnitProgressEntry @end
MAILCORE_EXPORT @interface MCDownloadingMessagesProgressEntry : MCDeterminateUnitProgressEntry @end
MAILCORE_EXPORT @interface MCMonitoredInvocation : MCQOSInvocation @end
MAILCORE_EXPORT @interface MCMovingMessagesProgressEntry : MCDeterminateUnitProgressEntry @end
MAILCORE_EXPORT @interface MCPlaceholderFileWrapper : MCFileWrapper @end
MAILCORE_EXPORT @interface MCPreparingToSendMessagesProgressEntry : MCByteStatusProgressEntry @end
MAILCORE_EXPORT @interface MCPriorityInvocation : MCQOSInvocation @end
MAILCORE_EXPORT @interface MCResultTaskOperation : MCTaskOperation @end
MAILCORE_EXPORT @interface MCSavingDraftProgressEntry : MCByteStatusProgressEntry @end
MAILCORE_EXPORT @interface MCSendingMessagesProgressEntry : MCByteStatusProgressEntry @end
MAILCORE_EXPORT @interface MCTransferringMessagesProgressEntry : MCDeterminateUnitProgressEntry @end
MAILCORE_EXPORT @interface _MCInvocationOperation : MCThrowingInvocationOperation @end
MAILCORE_EXPORT @interface MCPlaceholderArchiveFileWrapper : MCArchiveFileWrapper @end
MAILCORE_EXPORT @interface MCPreparingToCopyProgressEntry : MCTransferringMessagesProgressEntry @end
MAILCORE_EXPORT @interface MCPreparingToMoveProgressEntry : MCTransferringMessagesProgressEntry @end
MAILCORE_EXPORT @interface MCRemotePlaceholderFileWrapper : MCPlaceholderFileWrapper @end

@interface MCDisplayNameManager (Shared)
+ (MCDisplayNameManager *)sharedInstance;
@end

@interface NSDictionary (MailCoreAdditions)
- (NSInteger)integerForKey:(id)key;
- (BOOL)boolForKey:(id)key;
@end

@interface MCProgressManager (Shared)
+ (MCProgressManager *)sharedInstance;
@end

@interface MCSharedPreferencesController (Shared)
+ (MCSharedPreferencesController *)sharedInstance;
- (NSString *)defaultFromAddress;
- (void)setDefaultFromAddress:(NSString *)address;
- (BOOL)disableRemoteContent;
- (void)setDisableRemoteContent:(BOOL)disable;
@end

@interface MailCoreFramework (Framework)
+ (void)setUserAgent:(NSString *)userAgent;
+ (NSString *)userAgent;
+ (NSBundle *)bundle;
@end

@interface MCActivityMonitor (Compose)
+ (MCActivityMonitor *)currentMonitor;
- (NSString *)taskName;
- (void)setTaskName:(NSString *)taskName;
- (NSUInteger)priority;
- (void)setPriority:(NSUInteger)priority;
- (BOOL)canBeCancelled;
- (void)setCanBeCancelled:(BOOL)canBeCancelled;
- (double)percentDone;
- (void)setPercentDone:(double)percentDone;
- (NSUInteger)acquireExclusiveAccessKey;
- (void)setPercentDone:(double)percentDone withKey:(NSUInteger)key;
- (void)relinquishExclusiveAccessKey:(NSUInteger)key;
- (void)postActivityStarting;
- (void)postActivityFinished;
@end

@interface MCInvocationQueue (Compose)
- (instancetype)initWithMaxConcurrentOperationCount:(NSInteger)count;
@end

@interface NSString (MailCoreAdditions)
- (BOOL)containsOnlyWhitespace;
@end

#endif
