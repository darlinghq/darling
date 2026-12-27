/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILDAEMON_H
#define EMAILDAEMON_H

#import <Foundation/Foundation.h>
#import <CoreData/CoreData.h>
#import <Email/Email.h>

#ifndef EMAILDAEMON_EXPORT
#define EMAILDAEMON_EXPORT __attribute__((visibility("default")))
#endif

EMAILDAEMON_EXPORT @interface DefaultEDRemindMeNotificationControllerAlarmDateProvider : NSObject @end
EMAILDAEMON_EXPORT @interface ECWebContentObserver : NSObject @end
EMAILDAEMON_EXPORT @interface EDAccountRepository : NSObject @end
EMAILDAEMON_EXPORT @interface EDActivityPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDActivityRegistry : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddBrandIndicatorEvidenceTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddBrandIndicatorsTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddBusinessAddressesTableCategoryColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddBusinessColumnsUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddBusinessesSchemaUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddCategorizationStateUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddDisplayDateColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddDownloadStateToMessageGlobalDataUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddFollowUpJsonStringForModelEvaluationForSuggestionsColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddFrecencyAndServerMetadataUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddGeneratedSummaryUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddIndexingAnalyticsTablesUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddIsUrgentColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMailboxDatabaseIDColumnToMailboxActionsDataUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMailboxSyncInfoUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessageIDHeaderUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessagesBrandIndicatorColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessagesDeletedDateReceivedIndexUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessagesFollowUpColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessagesSearchableMessageColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddMessagesValidationStateUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddReadLaterTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddRebuildTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddRemoteContentLinksTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddRichLinkTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddSearchableDataDetectionResultsTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddSendLaterTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddSenderCategoryColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddSendersTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddThreadTablesUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddUnsubscribeFlagsStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAddiCloudCleanupColumnUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDAttachment : NSObject @end
EMAILDAEMON_EXPORT @interface EDAttachmentFileWriter : NSObject @end
EMAILDAEMON_EXPORT @interface EDAttachmentMetadata : NSObject @end
EMAILDAEMON_EXPORT @interface EDAttachmentPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDAttachmentPersistenceManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDBIMIManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDBatchingMessageQueryIterator : NSObject @end
EMAILDAEMON_EXPORT @interface EDBiomeBlackPearlLogger : NSObject @end
EMAILDAEMON_EXPORT @interface EDBiomeInteractionEventLog : NSObject @end
EMAILDAEMON_EXPORT @interface EDBusinessChatServicesBusinessesGrouping : NSObject @end
EMAILDAEMON_EXPORT @interface EDBusinessCloudStorage : NSObject @end
EMAILDAEMON_EXPORT @interface EDBusinessCommonPrefixGroupingUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDBusinessConnectMetadataProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDBusinessPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDCachingMailboxPredictor : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategorizationProgress : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategorizationSyncManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategoryCoreAnalyticsLogger : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategoryMigrator : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategoryPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategoryPowerLog : NSObject @end
EMAILDAEMON_EXPORT @interface EDCategorySubsystem : NSObject @end
EMAILDAEMON_EXPORT @interface EDCleanModelResultColumnsUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDClientResumer : NSObject @end
EMAILDAEMON_EXPORT @interface EDClientState : NSObject @end
EMAILDAEMON_EXPORT @interface EDCloudMirroringPersistentStore : NSObject @end
EMAILDAEMON_EXPORT @interface EDConcreteLocalSearchProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationDailyCloudExportActivityManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationDailyiCloudExporter : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationMultipleRemoteStorage : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationPruningActivityManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationRemoteCloudKitStorage : NSObject @end
EMAILDAEMON_EXPORT @interface EDConversationRemoteKVSStorage : NSObject @end
EMAILDAEMON_EXPORT @interface EDCoreAnalyticAccountMapper : NSObject @end
EMAILDAEMON_EXPORT @interface EDCoreAnalyticAccountMapperService : NSObject @end
EMAILDAEMON_EXPORT @interface EDCoreAnalyticsBiomeInteractionEventLog : NSObject @end
EMAILDAEMON_EXPORT @interface EDDaemonInterfaceFactory : NSObject @end
EMAILDAEMON_EXPORT @interface EDDataDetectionPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDDataDetectionUtilities : NSObject @end
EMAILDAEMON_EXPORT @interface EDDefaultSendLaterUpdateControllerAlarmDateProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDDiagnosticInfoGatherer : NSObject @end
EMAILDAEMON_EXPORT @interface EDDisplayNameGroupingTrie : NSObject @end
EMAILDAEMON_EXPORT @interface EDDropMessagesReadIndexUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDEnqueuedDonation : NSObject @end
EMAILDAEMON_EXPORT @interface EDExistingMessageWithMessageIDHeader : NSObject @end
EMAILDAEMON_EXPORT @interface EDFetchController : NSObject @end
EMAILDAEMON_EXPORT @interface EDForceRecategorizationUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDFoundationModelContextGenerator : NSObject @end
EMAILDAEMON_EXPORT @interface EDGmailLabelPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDHeuristicsMailboxPredictor : NSObject @end
EMAILDAEMON_EXPORT @interface EDIMAPTimeToDownloadAnalytics : NSObject @end
EMAILDAEMON_EXPORT @interface EDInMemoryThread : NSObject @end
EMAILDAEMON_EXPORT @interface EDInMemoryThreadCollection : NSObject @end
EMAILDAEMON_EXPORT @interface EDIndexedAttachment : NSObject @end
EMAILDAEMON_EXPORT @interface EDIndexedItems : NSObject @end
EMAILDAEMON_EXPORT @interface EDIndexedMessage : NSObject @end
EMAILDAEMON_EXPORT @interface EDIndexedRichLink : NSObject @end
EMAILDAEMON_EXPORT @interface EDIndexingDiagnosticsGatherer : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionEvent : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionEventLogLegacyPersistentBitsProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionEventLogMultiplexer : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionEventLogPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionEventLogSaltProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDInteractionLogger : NSObject @end
EMAILDAEMON_EXPORT @interface EDLexicon : NSObject @end
EMAILDAEMON_EXPORT @interface EDListUnsubscribeHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDLocalActionPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDLocalSearchInfoCollector : NSObject @end
EMAILDAEMON_EXPORT @interface EDLocalizableStrings : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailAnalyticsCollector : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailDropMetadataGenerator : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailDropWebViewScriptHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxAction : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxActionPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxPersistenceStatistics : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxPredictionController : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDMailboxRepository : NSObject @end
EMAILDAEMON_EXPORT @interface EDMarkCertificateVerifier : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageActionHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageActionProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageAttachmentMetadata : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageAuthenticationAndCategoryMigrator : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageAuthenticationStateMigrator : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageAuthenticator : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageCategorizationResult : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageCategorizationResultMetadata : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageCategorizer : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageChangeManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageCountQueryHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageDataLayoutManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageDecoder : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageGlobalDataBlackPearlUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageListItemPredicates : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessagePersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessagePersistenceStatistics : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageQueryEvaluator : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageQueryHelper : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageQueryParser : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageQueryTransformer : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageRepository : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageRepositoryQueryHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageSearchInfo : NSObject @end
EMAILDAEMON_EXPORT @interface EDMessageTransformer : NSObject @end
EMAILDAEMON_EXPORT @interface EDAccountECAccountTransformer : NSValueTransformer @end
EMAILDAEMON_EXPORT @interface EDCloudKitControl : NSManagedObject @end
EMAILDAEMON_EXPORT @interface EDConversationInfo : NSManagedObject @end
EMAILDAEMON_EXPORT @interface EDGroupedSender : EMRepositoryObject @end
EMAILDAEMON_EXPORT @interface EDGroupedSenderQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface EDInMemoryThreadQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface EDMessageQueryHandler : EDMessageRepositoryQueryHandler @end

#endif
