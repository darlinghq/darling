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

EMAILDAEMON_EXPORT extern NSString * const EDClientExtensionRequestedReloadNotification;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateForegroundStateDidChangeKeyIsForeground;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateForegroundStateDidChangeKeyIsScheduled;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateForegroundStateDidChangeNotification;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateForegroundStateVisibleMailboxesDidChangeNotification;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateIsRunningTestsKey;
EMAILDAEMON_EXPORT extern NSString * const EDClientStateVisibleMailboxObjectIDsKey;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsChanged;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsChangedConversationIDKey;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsChangesKey;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsKey;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsOldFlags;
EMAILDAEMON_EXPORT extern NSString * const EDConversationFlagsReason;
EMAILDAEMON_EXPORT extern NSString * const EDConversationRemoteCloudKitStoragePushNotificationName;
EMAILDAEMON_EXPORT extern NSString * const EDCoreAnalyticAccountMapperFile;
EMAILDAEMON_EXPORT extern NSString * const EDDDResultCategoryAddress;
EMAILDAEMON_EXPORT extern NSString * const EDDDResultCategoryCalendarEvent;
EMAILDAEMON_EXPORT extern NSString * const EDDDResultCategoryLink;
EMAILDAEMON_EXPORT extern NSString * const EDDDResultCategoryMisc;
EMAILDAEMON_EXPORT extern NSString * const EDDDResultCategoryPhoneNumber;
EMAILDAEMON_EXPORT extern NSString * const EDIconApplicationBundleIdentifierKey;
EMAILDAEMON_EXPORT extern NSString * const EDIconConfigurationKey;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyDuration;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyFeatures;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyModelIdentifier;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyModelVersion;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyScore;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyScrolledToEnd;
EMAILDAEMON_EXPORT extern NSString * const EDInteractionEventLogDataKeyValue;
EMAILDAEMON_EXPORT extern NSString * const EDMOneTimeCodeDeleteVerificationCodesDomain;
EMAILDAEMON_EXPORT extern NSString * const EDMailSpotlightIndexErrorDomain;
EMAILDAEMON_EXPORT extern NSString * const EDMessageActionHandlerProvidersChangedNotification;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathBody;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathCategorizationState;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathConversationMute;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathConversationNotify;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathLabels;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathListIDHash;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathMailboxObjectIDs;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathMessageID;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathMessageIDHeader;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathModelCategory;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathModelHighImpact;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathModelVersion;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRecipientCcAddress;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRecipientCcDisplayName;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRecipientToAddress;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRecipientToDisplayName;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRecipients;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathRowID;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSenderAddress;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSenderCategory;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSenderDisplayName;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSpotlight;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSpotlightAnyRecipient;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSpotlightSender;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSpotlightSubject;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathSubject;
EMAILDAEMON_EXPORT extern NSString * const EDMessageListItemPredicatesKeyPathValidationState;
EMAILDAEMON_EXPORT extern NSString * const EDNotificationDidSyncMailbox;
EMAILDAEMON_EXPORT extern NSString * const EDNotificationKeyMailbox;
EMAILDAEMON_EXPORT extern NSString * const EDNotificationWillSyncMailbox;
EMAILDAEMON_EXPORT extern NSString * const EDOneTimeCodeDeleteVerificationCodesKey;
EMAILDAEMON_EXPORT extern NSString * const EDOneTimeCodeDeleteVerificationCodesOnboardingVersionKey;
EMAILDAEMON_EXPORT extern NSString * const EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification;
EMAILDAEMON_EXPORT extern NSString * const EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification;
EMAILDAEMON_EXPORT extern NSString * const EDPasswordSettingDomain;
EMAILDAEMON_EXPORT extern NSString * const EDPersistedMessagePropertyAuthenticationState;
EMAILDAEMON_EXPORT extern NSString * const EDPersistedMessagePropertyBrandIndicatorLocation;
EMAILDAEMON_EXPORT extern NSString * const EDPersistedMessagePropertyGeneratedSummary;
EMAILDAEMON_EXPORT extern NSString * const EDPropertyMapperLookupKeySelectIndex;
EMAILDAEMON_EXPORT extern NSString * const EDReadLaterCloudStorageDictionaryKeyDate;
EMAILDAEMON_EXPORT extern NSString * const EDReadLaterCloudStorageDictionaryKeyDisplayDate;
EMAILDAEMON_EXPORT extern NSString * const EDReadLaterCloudStorageDictionaryKeyMessageID;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexAttachmentIsOrderFile;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDefaultsKeyLastKnownReindexReasons;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDefaultsKeyLocalIndexSnapshots;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDefaultsKeyRemoteIndexSnapsnots;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDiagnosticsSnapshotKeyDate;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDiagnosticsSnapshotKeyIndexableMessages;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDiagnosticsSnapshotKeyMessagesIndexed;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDiagnosticsSnapshotKeyMessagesToRedonate;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexDiagnosticsSnapshotKeyTurboMode;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexItemEncryptedAttributeName;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexQueryTransformerThreadDictionaryKeySnippetHints;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexSchedulerActivityTypeBudgeted;
EMAILDAEMON_EXPORT extern NSString * const EDSearchableIndexSchedulerActivityTypeMaintenance;
EMAILDAEMON_EXPORT extern NSString * const EDSyncableSettingsKeyTrackingProtection;
EMAILDAEMON_EXPORT extern NSString * const EDSyncableSettingsMapKeyCloudKey;
EMAILDAEMON_EXPORT extern NSString * const EDSyncableSettingsMapKeyCustomMergeBlock;
EMAILDAEMON_EXPORT extern NSString * const EDSyncableSettingsMapKeyMergeType;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyDateAscending;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyDateDescending;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyDisplayDateAscending;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyDisplayDateDescending;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyInvalid;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyIsUrgentAscending;
EMAILDAEMON_EXPORT extern NSString * const EDThreadSortKeyIsUrgentDescending;
EMAILDAEMON_EXPORT extern NSString * const EDUserDefaultUserNotificationMailboxCutoffs;
EMAILDAEMON_EXPORT extern NSString * const EMPersistenceConversationFlagChangeKeyIsMuted;
EMAILDAEMON_EXPORT extern NSString * const EMPersistenceConversationFlagChangeKeyIsVIP;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlDeploymentID;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlExperimentID;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlFinalRuleVersion;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlModelVersion;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlRolloutDeploymentID;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlRolloutFactorPackID;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlRolloutID;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlSenderModelVersion;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlTSModelVersion;
EMAILDAEMON_EXPORT extern NSString * const EMUserDefaultBlackPearlTreatmentID;
EMAILDAEMON_EXPORT extern NSString * const LibraryMessageRichLinkDataBecameAvailableNotification;
EMAILDAEMON_EXPORT extern NSString * const experimentDeploymentIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const experimentIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const experimentTreatmentIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const finalRuleVersionKeyName;
EMAILDAEMON_EXPORT extern NSString * const kAccountId;
EMAILDAEMON_EXPORT extern NSString * const kAppLastForegroundedTimestamp;
EMAILDAEMON_EXPORT extern NSString * const kAppTimestampScheduledHour;
EMAILDAEMON_EXPORT extern NSString * const kBiomeETLToCABackgroundTaskIdentifier;
EMAILDAEMON_EXPORT extern NSString * const kBlackPearlBreakthroughVersion;
EMAILDAEMON_EXPORT extern NSString * const kBlackPearlCategorizationVersion;
EMAILDAEMON_EXPORT extern NSString * const kBlackPearlFinalRuleVersion;
EMAILDAEMON_EXPORT extern NSString * const kBlackPearlModelVersion;
EMAILDAEMON_EXPORT extern NSString * const kBlackPearlSenderModelVersion;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameAddress;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameBrandID;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameBusiness;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameBusinessAddressCategory;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameCategory;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameDisplayName;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameDomain;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameLastBCSSync;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameLastModified;
EMAILDAEMON_EXPORT extern NSString * const kColumnNameLocalizedBrandName;
EMAILDAEMON_EXPORT extern NSString * const kCoreAnalyticsBackgroundTaskIdentifier;
EMAILDAEMON_EXPORT extern NSString * const kCurrCategoryView;
EMAILDAEMON_EXPORT extern NSString * const kEDSearchableIndexOutboxIdentifier;
EMAILDAEMON_EXPORT extern NSString * const kEDSearchableIndexTransportIdentifier;
EMAILDAEMON_EXPORT extern NSString * const kElapsedTimeSinceEmailReceived;
EMAILDAEMON_EXPORT extern NSString * const kEventNameAppOpen;
EMAILDAEMON_EXPORT extern NSString * const kEventNameCategorization;
EMAILDAEMON_EXPORT extern NSString * const kEventNameMessageGrain;
EMAILDAEMON_EXPORT extern NSString * const kEventNameRead;
EMAILDAEMON_EXPORT extern NSString * const kEventNameRecategorization;
EMAILDAEMON_EXPORT extern NSString * const kHasIcloudAccountEnabled;
EMAILDAEMON_EXPORT extern NSString * const kIsAllInboxesBlackPearlEnabled;
EMAILDAEMON_EXPORT extern NSString * const kIsBreakthrough;
EMAILDAEMON_EXPORT extern NSString * const kIsHistorical;
EMAILDAEMON_EXPORT extern NSString * const kIsMailAccountBlackPearlEnabled;
EMAILDAEMON_EXPORT extern NSString * const kIsMailAccountPersonalAccount;
EMAILDAEMON_EXPORT extern NSString * const kIsRead;
EMAILDAEMON_EXPORT extern NSString * const kIsThread;
EMAILDAEMON_EXPORT extern NSString * const kLanguage;
EMAILDAEMON_EXPORT extern NSString * const kMCCCategoryIsNonPersonalAccountKey;
EMAILDAEMON_EXPORT extern NSString * const kMessageId;
EMAILDAEMON_EXPORT extern NSString * const kMetadataPrimaryKey;
EMAILDAEMON_EXPORT extern NSString * const kPredictedCategory;
EMAILDAEMON_EXPORT extern NSString * const kPredictedSubcategory;
EMAILDAEMON_EXPORT extern NSString * const kPrevCategoryView;
EMAILDAEMON_EXPORT extern NSString * const kReasonCode;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationBy;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationByMessage;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationBySender;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationMailboxBlackPearl;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationMailboxInbox;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationMailboxJunk;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationMailboxOther;
EMAILDAEMON_EXPORT extern NSString * const kRecategorizationMailboxTrash;
EMAILDAEMON_EXPORT extern NSString * const kReceiveTimestamp;
EMAILDAEMON_EXPORT extern NSString * const kReceivingAccountDomain;
EMAILDAEMON_EXPORT extern NSString * const kSearchableIndexItemAddressesAttributeKey;
EMAILDAEMON_EXPORT extern NSString * const kSearchableIndexItemLinksAttributeKey;
EMAILDAEMON_EXPORT extern NSString * const kSenderDomain;
EMAILDAEMON_EXPORT extern NSString * const kSenderId;
EMAILDAEMON_EXPORT extern NSString * const kTableNameBusinessAddresses;
EMAILDAEMON_EXPORT extern NSString * const kTableNameBusinessCategories;
EMAILDAEMON_EXPORT extern NSString * const kTableNameBusinesses;
EMAILDAEMON_EXPORT extern NSString * const kTrialExperimentDeploymentID;
EMAILDAEMON_EXPORT extern NSString * const kTrialExperimentID;
EMAILDAEMON_EXPORT extern NSString * const kTrialExperimentTreatmentID;
EMAILDAEMON_EXPORT extern NSString * const kTrialRolloutDeploymentID;
EMAILDAEMON_EXPORT extern NSString * const kTrialRolloutFactorPackId;
EMAILDAEMON_EXPORT extern NSString * const kTrialRolloutID;
EMAILDAEMON_EXPORT extern NSString * const kUnhashedGlobalMessageID;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainAol;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainApple;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainExchange;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainGoogle;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainOther;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainOutlook;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainYahoo;
EMAILDAEMON_EXPORT extern NSString * const kUserEmailDomainiCloud;
EMAILDAEMON_EXPORT extern NSString * const modelScoreKeyName;
EMAILDAEMON_EXPORT extern NSString * const modelVersionKeyName;
EMAILDAEMON_EXPORT extern NSString * const reasonCodesKeyName;
EMAILDAEMON_EXPORT extern NSString * const rolloutDeploymentIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const rolloutFactorPackIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const rolloutIDKeyName;
EMAILDAEMON_EXPORT extern NSString * const senderModelScoreKeyName;
EMAILDAEMON_EXPORT extern NSString * const senderModelVersionKeyName;
EMAILDAEMON_EXPORT extern NSString * const tsModelScoreKeyName;
EMAILDAEMON_EXPORT extern NSString * const tsModelVersionKeyName;

/* GUESS: signatures unknown. */
EMAILDAEMON_EXPORT void *EDAttachmentsLog(void);
EMAILDAEMON_EXPORT void *EDCategoryPowerLogDidCreateInstance(void);
EMAILDAEMON_EXPORT void *EDDescriptionForConversationFlags(void);
EMAILDAEMON_EXPORT void *EDIndexableItemCompare(void);
EMAILDAEMON_EXPORT void *EDLibraryLog(void);
EMAILDAEMON_EXPORT void *EDRemindMeLog(void);
EMAILDAEMON_EXPORT void *EDSenderLog(void);
EMAILDAEMON_EXPORT void *EDUserNotificationCenterLog(void);
EMAILDAEMON_EXPORT void *_ef_log_EDAddBrandIndicatorEvidenceTableUpgradeStep(void);
EMAILDAEMON_EXPORT void *_ef_log_EDBIMIManager(void);
EMAILDAEMON_EXPORT void *_ef_log_EDBusinessCloudStorage(void);
EMAILDAEMON_EXPORT void *_ef_log_EDDataDetectionPersistence(void);
EMAILDAEMON_EXPORT void *_ef_log_EDGroupedSenderQueryHandler(void);
EMAILDAEMON_EXPORT void *_ef_log_EDMailDropMetadataGenerator(void);
EMAILDAEMON_EXPORT void *_ef_log_EDMailboxProvider(void);
EMAILDAEMON_EXPORT void *_ef_log_EDMarkCertificateVerifier(void);
EMAILDAEMON_EXPORT void *_ef_log_EDMessageAuthenticator(void);
EMAILDAEMON_EXPORT void *_ef_log_EDPersistenceDatabaseConnectionPool(void);
EMAILDAEMON_EXPORT void *_ef_log_EDPopulateSendersTableMigrationStep(void);
EMAILDAEMON_EXPORT void *_ef_log_EDRemoteContentCacheConfiguration(void);
EMAILDAEMON_EXPORT void *_ef_log_EDRemoteContentManager(void);
EMAILDAEMON_EXPORT void *_ef_log_EDRemoteContentPersistence(void);
EMAILDAEMON_EXPORT void *_ef_log_EDRichLinkPersistence(void);
EMAILDAEMON_EXPORT void *_ef_log_EDSpotlightDaemonClient(void);
EMAILDAEMON_EXPORT void *_ef_log_EDSyncableSettings(void);
EMAILDAEMON_EXPORT void *_ef_log_EDWebContentParser(void);
EMAILDAEMON_EXPORT void *_expandForComparisonPredicate(void);
EMAILDAEMON_EXPORT void *_expandForCompoundPredicate(void);
EMAILDAEMON_EXPORT void *_expandPredicate(void);
EMAILDAEMON_EXPORT void *_groupMessagesBySender(void);
EMAILDAEMON_EXPORT void *fuzzedCountForCount(void);
EMAILDAEMON_EXPORT void *fuzzedIntervalForInterval(void);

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
EMAILDAEMON_EXPORT @interface EDMigrateBlockedSenderEnabledToBlockedSenderActionEnumUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDMigrateCategoryTypeUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDMigrateServerMetadataFromPListUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDMigrateUserDefaultsUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDNonAcceptingServer : NSObject @end
EMAILDAEMON_EXPORT @interface EDOTCKeywords : NSObject @end
EMAILDAEMON_EXPORT @interface EDOutgoingMessageRepository : NSObject @end
EMAILDAEMON_EXPORT @interface EDOverrideRuleRecord : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistedAttachmentID : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistedBIMIInfo : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistedMessageID : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistedRichLinkID : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceAssociationPlaceholder : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabase : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseConnection : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseConnectionPool : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseGenerationWindow : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseJournal : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseJournalManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceDatabaseSchema : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceForeignKeyPlaceholder : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersistenceHookRegistry : NSObject @end
EMAILDAEMON_EXPORT @interface EDPersonaPersistenceLayoutManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDPopulateSendersTableMigrationStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDPreviouslyDownloadedMessageData : NSObject @end
EMAILDAEMON_EXPORT @interface EDProtectedDatabasePersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDQueryCreator : NSObject @end
EMAILDAEMON_EXPORT @interface EDReadLaterCloudStorage : NSObject @end
EMAILDAEMON_EXPORT @interface EDReadLaterCloudStorageChangeElement : NSObject @end
EMAILDAEMON_EXPORT @interface EDReadLaterPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemindMeNotificationController : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoteClient : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoteClientResumer : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoteContentCacheConfiguration : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoteContentManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoteContentPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoveReadAndSendLaterTables : NSObject @end
EMAILDAEMON_EXPORT @interface EDRemoveUnusedSchemaTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDRenameThreadsTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDRichLinkData : NSObject @end
EMAILDAEMON_EXPORT @interface EDRichLinkPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDSMIMEAnalyticsCollector : NSObject @end
EMAILDAEMON_EXPORT @interface EDSQLQueryLogger : NSObject @end
EMAILDAEMON_EXPORT @interface EDSQLQueryStatistics : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchProvider : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableAttachment : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndex : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexAnalyticsPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexAttachmentItem : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexAttachmentItemMetadatum : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexDiagnosticsController : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexDiagnosticsSnapshot : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexExpressionGenerator : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexItem : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexPendingItem : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexPersistenceAttachmentDatum : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexPersistenceRichLinkDatum : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexQueryTransformer : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexRichLinkItem : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexRichLinkItemMetadatum : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexScheduler : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexSchedulerState : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexState : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableIndexUpdates : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessage : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessageAttachments : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessageAuthenticationState : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessageCategoryUpdate : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessageFlags : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessageUpdate : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableMessagesIndexReindexTypeUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDSearchableRichLink : NSObject @end
EMAILDAEMON_EXPORT @interface EDSectionQueryItemHelper : NSObject @end
EMAILDAEMON_EXPORT @interface EDSelectedDecoder : NSObject @end
EMAILDAEMON_EXPORT @interface EDSendLaterUpdateController : NSObject @end
EMAILDAEMON_EXPORT @interface EDSenderPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDSenderRepository : NSObject @end
EMAILDAEMON_EXPORT @interface EDServer : NSObject @end
EMAILDAEMON_EXPORT @interface EDServerMessagePersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDServerMessagePersistenceFactory : NSObject @end
EMAILDAEMON_EXPORT @interface EDSkyAddMessageAttachmentsAndMigrateAttachmentsTableUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDSortableThreadProxy : NSObject @end
EMAILDAEMON_EXPORT @interface EDSortableThreadProxyAdditionalProperties : NSObject @end
EMAILDAEMON_EXPORT @interface EDSpotlightDaemonClient : NSObject @end
EMAILDAEMON_EXPORT @interface EDSubjectTokenizer : NSObject @end
EMAILDAEMON_EXPORT @interface EDSynapseAttributes : NSObject @end
EMAILDAEMON_EXPORT @interface EDSyncableSettings : NSObject @end
EMAILDAEMON_EXPORT @interface EDTableMetadataPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDTaskScheduler : NSObject @end
EMAILDAEMON_EXPORT @interface EDThreadMigrator : NSObject @end
EMAILDAEMON_EXPORT @interface EDThreadMigratorManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDThreadPersistence : NSObject @end
EMAILDAEMON_EXPORT @interface EDThreadQueryHandler : NSObject @end
EMAILDAEMON_EXPORT @interface EDThreadScopeManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDTransactionService : NSObject @end
EMAILDAEMON_EXPORT @interface EDTruncateMailboxUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDUbiquitousConversationManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDUpdateOthersCategoryTypeUpgradeStep : NSObject @end
EMAILDAEMON_EXPORT @interface EDUpdateThrottler : NSObject @end
EMAILDAEMON_EXPORT @interface EDUserNotificationFilter : NSObject @end
EMAILDAEMON_EXPORT @interface EDUserNotificationMailboxCutoffController : NSObject @end
EMAILDAEMON_EXPORT @interface EDVIPManager : NSObject @end
EMAILDAEMON_EXPORT @interface EDVIPManagerProxy : NSObject @end
EMAILDAEMON_EXPORT @interface EDVisibleMessagesReloadRegistry : NSObject @end
EMAILDAEMON_EXPORT @interface EDWebContentParser : NSObject @end
EMAILDAEMON_EXPORT @interface EDWebContentParserResults : NSObject @end
EMAILDAEMON_EXPORT @interface EDWebContentParserState : NSObject @end
EMAILDAEMON_EXPORT @interface EDWidgetUpdateController : NSObject @end
EMAILDAEMON_EXPORT @interface EDiCloudAliasSupport : NSObject @end
EMAILDAEMON_EXPORT @interface _EDCombinedMessageInfo : NSObject @end
EMAILDAEMON_EXPORT @interface _EDDeleteReconciliationMergeHandler : NSObject @end
EMAILDAEMON_EXPORT @interface _EDDisplayNameGroupingTrie : NSObject @end
EMAILDAEMON_EXPORT @interface _EDDisplayNameGroupingTrieNode : NSObject @end
EMAILDAEMON_EXPORT @interface _EDGroupedSenderList : NSObject @end
EMAILDAEMON_EXPORT @interface _EDInMemoryThreadCollectionOldestThreadsState : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMailboxServerCount : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMessageChangeManagerFlagChange : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMessageDuplicateInfo : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMessageItemIDCollector : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMessageQueryHandlerList : NSObject @end
EMAILDAEMON_EXPORT @interface _EDMessageQueryHelperEntry : NSObject @end
EMAILDAEMON_EXPORT @interface _EDPartitionedObjectIDs : NSObject @end
EMAILDAEMON_EXPORT @interface _EDPersistenceDatabaseConnectionWrapper : NSObject @end
EMAILDAEMON_EXPORT @interface _EDReplaceReconciliationMergeHandler : NSObject @end
EMAILDAEMON_EXPORT @interface _EDSenderAttributes : NSObject @end
EMAILDAEMON_EXPORT @interface _EDSentToFilter : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadMigrationState : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPersistence_PersistedThread : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPersistence_SQLHelper : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPersistence_StatementCache : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPersistence_ThreadMessages : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPersistence_ThreadScope : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadPositionChangeSet : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadQueryUnderlyingHandlers : NSObject @end
EMAILDAEMON_EXPORT @interface _EDThreadScopeInfo : NSObject @end
EMAILDAEMON_EXPORT @interface _EDUserActionState : NSObject @end
EMAILDAEMON_EXPORT @interface _EDWrappedMessage : NSObject @end
EMAILDAEMON_EXPORT @interface EDAccountECAccountTransformer : NSValueTransformer @end
EMAILDAEMON_EXPORT @interface EDCloudKitControl : NSManagedObject @end
EMAILDAEMON_EXPORT @interface EDConversationInfo : NSManagedObject @end
EMAILDAEMON_EXPORT @interface EDGroupedSender : EMRepositoryObject @end
EMAILDAEMON_EXPORT @interface EDGroupedSenderQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface EDInMemoryThreadQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface EDMessageQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface EDPrecomputedThreadQueryHandler : EDMessageRepositoryQueryHandler @end
EMAILDAEMON_EXPORT @interface _EDLazyWrappedMessage : _EDWrappedMessage @end

@interface EDServer (Compose)
- (instancetype)initWithDaemonInterfaceFactory:(id)daemonInterfaceFactory
                                      listener:(NSXPCListener *)listener;
- (id)daemonInterfaceFactory;
- (NSXPCListener *)listener;
- (NSXPCListenerEndpoint *)serverXPCEndpoint;
- (void)start;
@end

@interface EDSyncableSettings (Compose)
- (void)setProxyChangeHandler:(void (^)(NSDictionary *))proxyChangeHandler;
- (void (^)(NSDictionary *))proxyChangeHandler;
- (void)beginSyncing;
@end

#endif
