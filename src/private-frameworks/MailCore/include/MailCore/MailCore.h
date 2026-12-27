/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAILCORE_H
#define MAILCORE_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef MAILCORE_EXPORT
#define MAILCORE_EXPORT __attribute__((visibility("default")))
#endif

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

#endif
