/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILDAEMON_H
#define EMAILDAEMON_H

#import <Foundation/Foundation.h>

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
EMAILDAEMON_EXPORT @interface EDAccountECAccountTransformer : NSValueTransformer @end

#endif
