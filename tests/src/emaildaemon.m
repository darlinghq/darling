// CFLAGS: -Isrc/private-frameworks/EmailDaemon/include -Isrc/private-frameworks/Email/include -Isrc/private-frameworks/EmailFoundation/include -Isrc/private-frameworks/AppleAccount/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework EmailDaemon -framework CoreData -framework Email -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for EmailDaemon.framework (MRC). */

#if !defined(__LP64__)
#error "emaildaemon.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <EmailDaemon/EmailDaemon.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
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
#error "emaildaemon.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/EmailDaemon.framework/Versions/A/EmailDaemon";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_EDAttachmentsLog", "_EDCategoryPowerLogDidCreateInstance", "_EDClientExtensionRequestedReloadNotification",
	"_EDClientStateForegroundStateDidChangeKeyIsForeground", "_EDClientStateForegroundStateDidChangeKeyIsScheduled",
	"_EDClientStateForegroundStateDidChangeNotification", "_EDClientStateForegroundStateVisibleMailboxesDidChangeNotification",
	"_EDClientStateIsRunningTestsKey", "_EDClientStateVisibleMailboxObjectIDsKey", "_EDConversationFlagsChanged",
	"_EDConversationFlagsChangedConversationIDKey", "_EDConversationFlagsChangesKey", "_EDConversationFlagsKey", "_EDConversationFlagsOldFlags",
	"_EDConversationFlagsReason", "_EDConversationRemoteCloudKitStoragePushNotificationName", "_EDCoreAnalyticAccountMapperFile",
	"_EDDDResultCategoryAddress", "_EDDDResultCategoryCalendarEvent", "_EDDDResultCategoryLink", "_EDDDResultCategoryMisc",
	"_EDDDResultCategoryPhoneNumber", "_EDDescriptionForConversationFlags", "_EDIconApplicationBundleIdentifierKey", "_EDIconConfigurationKey",
	"_EDIndexableItemCompare", "_EDInteractionEventLogDataKeyDuration", "_EDInteractionEventLogDataKeyFeatures",
	"_EDInteractionEventLogDataKeyModelIdentifier", "_EDInteractionEventLogDataKeyModelVersion", "_EDInteractionEventLogDataKeyScore",
	"_EDInteractionEventLogDataKeyScrolledToEnd", "_EDInteractionEventLogDataKeyValue", "_EDLibraryLog", "_EDMOneTimeCodeDeleteVerificationCodesDomain",
	"_EDMailSpotlightIndexErrorDomain", "_EDMessageActionHandlerProvidersChangedNotification", "_EDMessageListItemPredicatesKeyPathBody",
	"_EDMessageListItemPredicatesKeyPathCategorizationState", "_EDMessageListItemPredicatesKeyPathConversationMute",
	"_EDMessageListItemPredicatesKeyPathConversationNotify", "_EDMessageListItemPredicatesKeyPathLabels", "_EDMessageListItemPredicatesKeyPathListIDHash",
	"_EDMessageListItemPredicatesKeyPathMailboxObjectIDs", "_EDMessageListItemPredicatesKeyPathMessageID",
	"_EDMessageListItemPredicatesKeyPathMessageIDHeader", "_EDMessageListItemPredicatesKeyPathModelCategory",
	"_EDMessageListItemPredicatesKeyPathModelHighImpact", "_EDMessageListItemPredicatesKeyPathModelVersion",
	"_EDMessageListItemPredicatesKeyPathRecipientCcAddress", "_EDMessageListItemPredicatesKeyPathRecipientCcDisplayName",
	"_EDMessageListItemPredicatesKeyPathRecipientToAddress", "_EDMessageListItemPredicatesKeyPathRecipientToDisplayName",
	"_EDMessageListItemPredicatesKeyPathRecipients", "_EDMessageListItemPredicatesKeyPathRowID", "_EDMessageListItemPredicatesKeyPathSenderAddress",
	"_EDMessageListItemPredicatesKeyPathSenderCategory", "_EDMessageListItemPredicatesKeyPathSenderDisplayName",
	"_EDMessageListItemPredicatesKeyPathSpotlight", "_EDMessageListItemPredicatesKeyPathSpotlightAnyRecipient",
	"_EDMessageListItemPredicatesKeyPathSpotlightSender", "_EDMessageListItemPredicatesKeyPathSpotlightSubject",
	"_EDMessageListItemPredicatesKeyPathSubject", "_EDMessageListItemPredicatesKeyPathValidationState", "_EDNotificationDidSyncMailbox",
	"_EDNotificationKeyMailbox", "_EDNotificationWillSyncMailbox", "_EDOneTimeCodeDeleteVerificationCodesKey",
	"_EDOneTimeCodeDeleteVerificationCodesOnboardingVersionKey", "_EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification",
	"_EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification", "_EDPasswordSettingDomain", "_EDPersistedMessagePropertyAuthenticationState",
	"_EDPersistedMessagePropertyBrandIndicatorLocation", "_EDPersistedMessagePropertyGeneratedSummary", "_EDPropertyMapperLookupKeySelectIndex",
	"_EDReadLaterCloudStorageDictionaryKeyDate", "_EDReadLaterCloudStorageDictionaryKeyDisplayDate", "_EDReadLaterCloudStorageDictionaryKeyMessageID",
	"_EDRemindMeLog", "_EDSearchableIndexAttachmentIsOrderFile", "_EDSearchableIndexDefaultsKeyLastKnownReindexReasons",
	"_EDSearchableIndexDefaultsKeyLocalIndexSnapshots", "_EDSearchableIndexDefaultsKeyRemoteIndexSnapsnots",
	"_EDSearchableIndexDiagnosticsSnapshotKeyDate", "_EDSearchableIndexDiagnosticsSnapshotKeyIndexableMessages",
	"_EDSearchableIndexDiagnosticsSnapshotKeyMessagesIndexed", "_EDSearchableIndexDiagnosticsSnapshotKeyMessagesToRedonate",
	"_EDSearchableIndexDiagnosticsSnapshotKeyTurboMode", "_EDSearchableIndexItemEncryptedAttributeName",
	"_EDSearchableIndexQueryTransformerThreadDictionaryKeySnippetHints", "_EDSearchableIndexSchedulerActivityTypeBudgeted",
	"_EDSearchableIndexSchedulerActivityTypeMaintenance", "_EDSenderLog", "_EDSyncableSettingsKeyTrackingProtection", "_EDSyncableSettingsMapKeyCloudKey",
	"_EDSyncableSettingsMapKeyCustomMergeBlock", "_EDSyncableSettingsMapKeyMergeType", "_EDThreadSortKeyDateAscending", "_EDThreadSortKeyDateDescending",
	"_EDThreadSortKeyDisplayDateAscending", "_EDThreadSortKeyDisplayDateDescending", "_EDThreadSortKeyInvalid", "_EDThreadSortKeyIsUrgentAscending",
	"_EDThreadSortKeyIsUrgentDescending", "_EDUserDefaultUserNotificationMailboxCutoffs", "_EDUserNotificationCenterLog",
	"_EMPersistenceConversationFlagChangeKeyIsMuted", "_EMPersistenceConversationFlagChangeKeyIsVIP", "_EMUserDefaultBlackPearlDeploymentID",
	"_EMUserDefaultBlackPearlExperimentID", "_EMUserDefaultBlackPearlFinalRuleVersion", "_EMUserDefaultBlackPearlModelVersion",
	"_EMUserDefaultBlackPearlRolloutDeploymentID", "_EMUserDefaultBlackPearlRolloutFactorPackID", "_EMUserDefaultBlackPearlRolloutID",
	"_EMUserDefaultBlackPearlSenderModelVersion", "_EMUserDefaultBlackPearlTSModelVersion", "_EMUserDefaultBlackPearlTreatmentID",
	"_LibraryMessageRichLinkDataBecameAvailableNotification", "_OBJC_CLASS_$_DefaultEDRemindMeNotificationControllerAlarmDateProvider",
	"_OBJC_CLASS_$_ECWebContentObserver", "_OBJC_CLASS_$_EDAccountECAccountTransformer", "_OBJC_CLASS_$_EDAccountRepository",
	"_OBJC_CLASS_$_EDActivityPersistence", "_OBJC_CLASS_$_EDActivityRegistry", "_OBJC_CLASS_$_EDAddBrandIndicatorEvidenceTableUpgradeStep",
	"_OBJC_CLASS_$_EDAddBrandIndicatorsTableUpgradeStep", "_OBJC_CLASS_$_EDAddBusinessAddressesTableCategoryColumnUpgradeStep",
	"_OBJC_CLASS_$_EDAddBusinessColumnsUpgradeStep", "_OBJC_CLASS_$_EDAddBusinessesSchemaUpgradeStep", "_OBJC_CLASS_$_EDAddCategorizationStateUpgradeStep",
	"_OBJC_CLASS_$_EDAddDisplayDateColumnUpgradeStep", "_OBJC_CLASS_$_EDAddDownloadStateToMessageGlobalDataUpgradeStep",
	"_OBJC_CLASS_$_EDAddFollowUpJsonStringForModelEvaluationForSuggestionsColumnUpgradeStep", "_OBJC_CLASS_$_EDAddFrecencyAndServerMetadataUpgradeStep",
	"_OBJC_CLASS_$_EDAddGeneratedSummaryUpgradeStep", "_OBJC_CLASS_$_EDAddIndexingAnalyticsTablesUpgradeStep",
	"_OBJC_CLASS_$_EDAddIsUrgentColumnUpgradeStep", "_OBJC_CLASS_$_EDAddMailboxDatabaseIDColumnToMailboxActionsDataUpgradeStep",
	"_OBJC_CLASS_$_EDAddMailboxSyncInfoUpgradeStep", "_OBJC_CLASS_$_EDAddMessageIDHeaderUpgradeStep",
	"_OBJC_CLASS_$_EDAddMessagesBrandIndicatorColumnUpgradeStep", "_OBJC_CLASS_$_EDAddMessagesDeletedDateReceivedIndexUpgradeStep",
	"_OBJC_CLASS_$_EDAddMessagesFollowUpColumnUpgradeStep", "_OBJC_CLASS_$_EDAddMessagesSearchableMessageColumnUpgradeStep",
	"_OBJC_CLASS_$_EDAddMessagesValidationStateUpgradeStep", "_OBJC_CLASS_$_EDAddReadLaterTableUpgradeStep", "_OBJC_CLASS_$_EDAddRebuildTableUpgradeStep",
	"_OBJC_CLASS_$_EDAddRemoteContentLinksTableUpgradeStep", "_OBJC_CLASS_$_EDAddRichLinkTableUpgradeStep",
	"_OBJC_CLASS_$_EDAddSearchableDataDetectionResultsTableUpgradeStep", "_OBJC_CLASS_$_EDAddSendLaterTableUpgradeStep",
	"_OBJC_CLASS_$_EDAddSenderCategoryColumnUpgradeStep", "_OBJC_CLASS_$_EDAddSendersTableUpgradeStep", "_OBJC_CLASS_$_EDAddThreadTablesUpgradeStep",
	"_OBJC_CLASS_$_EDAddUnsubscribeFlagsStep", "_OBJC_CLASS_$_EDAddiCloudCleanupColumnUpgradeStep", "_OBJC_CLASS_$_EDAttachment",
	"_OBJC_CLASS_$_EDAttachmentFileWriter", "_OBJC_CLASS_$_EDAttachmentMetadata", "_OBJC_CLASS_$_EDAttachmentPersistence",
	"_OBJC_CLASS_$_EDAttachmentPersistenceManager", "_OBJC_CLASS_$_EDBIMIManager", "_OBJC_CLASS_$_EDBatchingMessageQueryIterator",
	"_OBJC_CLASS_$_EDBiomeBlackPearlLogger", "_OBJC_CLASS_$_EDBiomeInteractionEventLog", "_OBJC_CLASS_$_EDBusinessChatServicesBusinessesGrouping",
	"_OBJC_CLASS_$_EDBusinessCloudStorage", "_OBJC_CLASS_$_EDBusinessCommonPrefixGroupingUpgradeStep", "_OBJC_CLASS_$_EDBusinessConnectMetadataProvider",
	"_OBJC_CLASS_$_EDBusinessPersistence", "_OBJC_CLASS_$_EDCachingMailboxPredictor", "_OBJC_CLASS_$_EDCategorizationProgress",
	"_OBJC_CLASS_$_EDCategorizationSyncManager", "_OBJC_CLASS_$_EDCategoryCoreAnalyticsLogger", "_OBJC_CLASS_$_EDCategoryMigrator",
	"_OBJC_CLASS_$_EDCategoryPersistence", "_OBJC_CLASS_$_EDCategoryPowerLog", "_OBJC_CLASS_$_EDCategorySubsystem",
	"_OBJC_CLASS_$_EDCleanModelResultColumnsUpgradeStep", "_OBJC_CLASS_$_EDClientResumer", "_OBJC_CLASS_$_EDClientState",
	"_OBJC_CLASS_$_EDCloudKitControl", "_OBJC_CLASS_$_EDCloudMirroringPersistentStore", "_OBJC_CLASS_$_EDConcreteLocalSearchProvider",
	"_OBJC_CLASS_$_EDConversationDailyCloudExportActivityManager", "_OBJC_CLASS_$_EDConversationDailyiCloudExporter", "_OBJC_CLASS_$_EDConversationInfo",
	"_OBJC_CLASS_$_EDConversationMultipleRemoteStorage", "_OBJC_CLASS_$_EDConversationPersistence", "_OBJC_CLASS_$_EDConversationPruningActivityManager",
	"_OBJC_CLASS_$_EDConversationRemoteCloudKitStorage", "_OBJC_CLASS_$_EDConversationRemoteKVSStorage", "_OBJC_CLASS_$_EDCoreAnalyticAccountMapper",
	"_OBJC_CLASS_$_EDCoreAnalyticAccountMapperService", "_OBJC_CLASS_$_EDCoreAnalyticsBiomeInteractionEventLog", "_OBJC_CLASS_$_EDDaemonInterfaceFactory",
	"_OBJC_CLASS_$_EDDataDetectionPersistence", "_OBJC_CLASS_$_EDDataDetectionUtilities",
	"_OBJC_CLASS_$_EDDefaultSendLaterUpdateControllerAlarmDateProvider", "_OBJC_CLASS_$_EDDiagnosticInfoGatherer",
	"_OBJC_CLASS_$_EDDisplayNameGroupingTrie", "_OBJC_CLASS_$_EDDropMessagesReadIndexUpgradeStep", "_OBJC_CLASS_$_EDEnqueuedDonation",
	"_OBJC_CLASS_$_EDExistingMessageWithMessageIDHeader", "_OBJC_CLASS_$_EDFetchController", "_OBJC_CLASS_$_EDForceRecategorizationUpgradeStep",
	"_OBJC_CLASS_$_EDFoundationModelContextGenerator", "_OBJC_CLASS_$_EDGmailLabelPersistence", "_OBJC_CLASS_$_EDGroupedSender",
	"_OBJC_CLASS_$_EDGroupedSenderQueryHandler", "_OBJC_CLASS_$_EDHeuristicsMailboxPredictor", "_OBJC_CLASS_$_EDIMAPTimeToDownloadAnalytics",
	"_OBJC_CLASS_$_EDInMemoryThread", "_OBJC_CLASS_$_EDInMemoryThreadCollection", "_OBJC_CLASS_$_EDInMemoryThreadQueryHandler",
	"_OBJC_CLASS_$_EDIndexedAttachment", "_OBJC_CLASS_$_EDIndexedItems", "_OBJC_CLASS_$_EDIndexedMessage", "_OBJC_CLASS_$_EDIndexedRichLink",
	"_OBJC_CLASS_$_EDIndexingDiagnosticsGatherer", "_OBJC_CLASS_$_EDInteractionEvent", "_OBJC_CLASS_$_EDInteractionEventLogLegacyPersistentBitsProvider",
	"_OBJC_CLASS_$_EDInteractionEventLogMultiplexer", "_OBJC_CLASS_$_EDInteractionEventLogPersistence", "_OBJC_CLASS_$_EDInteractionEventLogSaltProvider",
	"_OBJC_CLASS_$_EDInteractionLogger", "_OBJC_CLASS_$_EDLexicon", "_OBJC_CLASS_$_EDListUnsubscribeHandler", "_OBJC_CLASS_$_EDLocalActionPersistence",
	"_OBJC_CLASS_$_EDLocalSearchInfoCollector", "_OBJC_CLASS_$_EDLocalizableStrings", "_OBJC_CLASS_$_EDMailAnalyticsCollector",
	"_OBJC_CLASS_$_EDMailDropMetadataGenerator", "_OBJC_CLASS_$_EDMailDropWebViewScriptHandler", "_OBJC_CLASS_$_EDMailboxAction",
	"_OBJC_CLASS_$_EDMailboxActionPersistence", "_OBJC_CLASS_$_EDMailboxPersistence", "_OBJC_CLASS_$_EDMailboxPersistenceStatistics",
	"_OBJC_CLASS_$_EDMailboxPredictionController", "_OBJC_CLASS_$_EDMailboxProvider", "_OBJC_CLASS_$_EDMailboxRepository",
	"_OBJC_CLASS_$_EDMarkCertificateVerifier", "_OBJC_CLASS_$_EDMessageActionHandler", "_OBJC_CLASS_$_EDMessageActionProvider",
	"_OBJC_CLASS_$_EDMessageAttachmentMetadata", "_OBJC_CLASS_$_EDMessageAuthenticationAndCategoryMigrator",
	"_OBJC_CLASS_$_EDMessageAuthenticationStateMigrator", "_OBJC_CLASS_$_EDMessageAuthenticator", "_OBJC_CLASS_$_EDMessageCategorizationResult",
	"_OBJC_CLASS_$_EDMessageCategorizationResultMetadata", "_OBJC_CLASS_$_EDMessageCategorizer", "_OBJC_CLASS_$_EDMessageChangeManager",
	"_OBJC_CLASS_$_EDMessageCountQueryHandler", "_OBJC_CLASS_$_EDMessageDataLayoutManager", "_OBJC_CLASS_$_EDMessageDecoder",
	"_OBJC_CLASS_$_EDMessageGlobalDataBlackPearlUpgradeStep", "_OBJC_CLASS_$_EDMessageListItemPredicates", "_OBJC_CLASS_$_EDMessagePersistence",
	"_OBJC_CLASS_$_EDMessagePersistenceStatistics", "_OBJC_CLASS_$_EDMessageQueryEvaluator", "_OBJC_CLASS_$_EDMessageQueryHandler",
	"_OBJC_CLASS_$_EDMessageQueryHelper", "_OBJC_CLASS_$_EDMessageQueryParser", "_OBJC_CLASS_$_EDMessageQueryTransformer",
	"_OBJC_CLASS_$_EDMessageRepository", "_OBJC_CLASS_$_EDMessageRepositoryQueryHandler", "_OBJC_CLASS_$_EDMessageSearchInfo",
	"_OBJC_CLASS_$_EDMessageTransformer", "_OBJC_CLASS_$_EDMigrateBlockedSenderEnabledToBlockedSenderActionEnumUpgradeStep",
	"_OBJC_CLASS_$_EDMigrateCategoryTypeUpgradeStep", "_OBJC_CLASS_$_EDMigrateServerMetadataFromPListUpgradeStep",
	"_OBJC_CLASS_$_EDMigrateUserDefaultsUpgradeStep", "_OBJC_CLASS_$_EDNonAcceptingServer", "_OBJC_CLASS_$_EDOTCKeywords",
	"_OBJC_CLASS_$_EDOutgoingMessageRepository", "_OBJC_CLASS_$_EDOverrideRuleRecord", "_OBJC_CLASS_$_EDPersistedAttachmentID",
	"_OBJC_CLASS_$_EDPersistedBIMIInfo", "_OBJC_CLASS_$_EDPersistedMessageID", "_OBJC_CLASS_$_EDPersistedRichLinkID", "_OBJC_CLASS_$_EDPersistence",
	"_OBJC_CLASS_$_EDPersistenceAssociationPlaceholder", "_OBJC_CLASS_$_EDPersistenceDatabase", "_OBJC_CLASS_$_EDPersistenceDatabaseConnection",
	"_OBJC_CLASS_$_EDPersistenceDatabaseConnectionPool", "_OBJC_CLASS_$_EDPersistenceDatabaseGenerationWindow",
	"_OBJC_CLASS_$_EDPersistenceDatabaseJournal", "_OBJC_CLASS_$_EDPersistenceDatabaseJournalManager", "_OBJC_CLASS_$_EDPersistenceDatabaseSchema",
	"_OBJC_CLASS_$_EDPersistenceForeignKeyPlaceholder", "_OBJC_CLASS_$_EDPersistenceHookRegistry", "_OBJC_CLASS_$_EDPersonaPersistenceLayoutManager",
	"_OBJC_CLASS_$_EDPopulateSendersTableMigrationStep", "_OBJC_CLASS_$_EDPrecomputedThreadQueryHandler",
	"_OBJC_CLASS_$_EDPreviouslyDownloadedMessageData", "_OBJC_CLASS_$_EDProtectedDatabasePersistence", "_OBJC_CLASS_$_EDQueryCreator",
	"_OBJC_CLASS_$_EDReadLaterCloudStorage", "_OBJC_CLASS_$_EDReadLaterCloudStorageChangeElement", "_OBJC_CLASS_$_EDReadLaterPersistence",
	"_OBJC_CLASS_$_EDRemindMeNotificationController", "_OBJC_CLASS_$_EDRemoteClient", "_OBJC_CLASS_$_EDRemoteClientResumer",
	"_OBJC_CLASS_$_EDRemoteContentCacheConfiguration", "_OBJC_CLASS_$_EDRemoteContentManager", "_OBJC_CLASS_$_EDRemoteContentPersistence",
	"_OBJC_CLASS_$_EDRemoveReadAndSendLaterTables", "_OBJC_CLASS_$_EDRemoveUnusedSchemaTableUpgradeStep", "_OBJC_CLASS_$_EDRenameThreadsTableUpgradeStep",
	"_OBJC_CLASS_$_EDRichLinkData", "_OBJC_CLASS_$_EDRichLinkPersistence", "_OBJC_CLASS_$_EDSMIMEAnalyticsCollector", "_OBJC_CLASS_$_EDSQLQueryLogger",
	"_OBJC_CLASS_$_EDSQLQueryStatistics", "_OBJC_CLASS_$_EDSearchProvider", "_OBJC_CLASS_$_EDSearchableAttachment", "_OBJC_CLASS_$_EDSearchableIndex",
	"_OBJC_CLASS_$_EDSearchableIndexAnalyticsPersistence", "_OBJC_CLASS_$_EDSearchableIndexAttachmentItem",
	"_OBJC_CLASS_$_EDSearchableIndexAttachmentItemMetadatum", "_OBJC_CLASS_$_EDSearchableIndexDiagnosticsController",
	"_OBJC_CLASS_$_EDSearchableIndexDiagnosticsSnapshot", "_OBJC_CLASS_$_EDSearchableIndexExpressionGenerator", "_OBJC_CLASS_$_EDSearchableIndexItem",
	"_OBJC_CLASS_$_EDSearchableIndexManager", "_OBJC_CLASS_$_EDSearchableIndexPendingItem", "_OBJC_CLASS_$_EDSearchableIndexPersistence",
	"_OBJC_CLASS_$_EDSearchableIndexPersistenceAttachmentDatum", "_OBJC_CLASS_$_EDSearchableIndexPersistenceRichLinkDatum",
	"_OBJC_CLASS_$_EDSearchableIndexQueryTransformer", "_OBJC_CLASS_$_EDSearchableIndexRichLinkItem",
	"_OBJC_CLASS_$_EDSearchableIndexRichLinkItemMetadatum", "_OBJC_CLASS_$_EDSearchableIndexScheduler", "_OBJC_CLASS_$_EDSearchableIndexSchedulerState",
	"_OBJC_CLASS_$_EDSearchableIndexState", "_OBJC_CLASS_$_EDSearchableIndexUpdates", "_OBJC_CLASS_$_EDSearchableMessage",
	"_OBJC_CLASS_$_EDSearchableMessageAttachments", "_OBJC_CLASS_$_EDSearchableMessageAuthenticationState",
	"_OBJC_CLASS_$_EDSearchableMessageCategoryUpdate", "_OBJC_CLASS_$_EDSearchableMessageFlags", "_OBJC_CLASS_$_EDSearchableMessageUpdate",
	"_OBJC_CLASS_$_EDSearchableMessagesIndexReindexTypeUpgradeStep", "_OBJC_CLASS_$_EDSearchableRichLink", "_OBJC_CLASS_$_EDSectionQueryItemHelper",
	"_OBJC_CLASS_$_EDSelectedDecoder", "_OBJC_CLASS_$_EDSendLaterUpdateController", "_OBJC_CLASS_$_EDSenderPersistence",
	"_OBJC_CLASS_$_EDSenderRepository", "_OBJC_CLASS_$_EDServer", "_OBJC_CLASS_$_EDServerMessagePersistence",
	"_OBJC_CLASS_$_EDServerMessagePersistenceFactory", "_OBJC_CLASS_$_EDSkyAddMessageAttachmentsAndMigrateAttachmentsTableUpgradeStep",
	"_OBJC_CLASS_$_EDSortableThreadProxy", "_OBJC_CLASS_$_EDSortableThreadProxyAdditionalProperties", "_OBJC_CLASS_$_EDSpotlightDaemonClient",
	"_OBJC_CLASS_$_EDSubjectTokenizer", "_OBJC_CLASS_$_EDSynapseAttributes", "_OBJC_CLASS_$_EDSyncableSettings",
	"_OBJC_CLASS_$_EDTableMetadataPersistence", "_OBJC_CLASS_$_EDTaskScheduler", "_OBJC_CLASS_$_EDThreadMigrator", "_OBJC_CLASS_$_EDThreadMigratorManager",
	"_OBJC_CLASS_$_EDThreadPersistence", "_OBJC_CLASS_$_EDThreadQueryHandler", "_OBJC_CLASS_$_EDThreadScopeManager", "_OBJC_CLASS_$_EDTransactionService",
	"_OBJC_CLASS_$_EDTruncateMailboxUpgradeStep", "_OBJC_CLASS_$_EDUbiquitousConversationManager", "_OBJC_CLASS_$_EDUpdateOthersCategoryTypeUpgradeStep",
	"_OBJC_CLASS_$_EDUpdateThrottler", "_OBJC_CLASS_$_EDUserNotificationFilter", "_OBJC_CLASS_$_EDUserNotificationMailboxCutoffController",
	"_OBJC_CLASS_$_EDVIPManager", "_OBJC_CLASS_$_EDVIPManagerProxy", "_OBJC_CLASS_$_EDVisibleMessagesReloadRegistry", "_OBJC_CLASS_$_EDWebContentParser",
	"_OBJC_CLASS_$_EDWebContentParserResults", "_OBJC_CLASS_$_EDWebContentParserState", "_OBJC_CLASS_$_EDWidgetUpdateController",
	"_OBJC_CLASS_$_EDiCloudAliasSupport", "_OBJC_CLASS_$__EDCombinedMessageInfo", "_OBJC_CLASS_$__EDDeleteReconciliationMergeHandler",
	"_OBJC_CLASS_$__EDDisplayNameGroupingTrie", "_OBJC_CLASS_$__EDDisplayNameGroupingTrieNode", "_OBJC_CLASS_$__EDGroupedSenderList",
	"_OBJC_CLASS_$__EDInMemoryThreadCollectionOldestThreadsState", "_OBJC_CLASS_$__EDLazyWrappedMessage", "_OBJC_CLASS_$__EDMailboxServerCount",
	"_OBJC_CLASS_$__EDMessageChangeManagerFlagChange", "_OBJC_CLASS_$__EDMessageDuplicateInfo", "_OBJC_CLASS_$__EDMessageItemIDCollector",
	"_OBJC_CLASS_$__EDMessageQueryHandlerList", "_OBJC_CLASS_$__EDMessageQueryHelperEntry", "_OBJC_CLASS_$__EDPartitionedObjectIDs",
	"_OBJC_CLASS_$__EDPersistenceDatabaseConnectionWrapper", "_OBJC_CLASS_$__EDReplaceReconciliationMergeHandler", "_OBJC_CLASS_$__EDSenderAttributes",
	"_OBJC_CLASS_$__EDSentToFilter", "_OBJC_CLASS_$__EDThreadMigrationState", "_OBJC_CLASS_$__EDThreadPersistence_PersistedThread",
	"_OBJC_CLASS_$__EDThreadPersistence_SQLHelper", "_OBJC_CLASS_$__EDThreadPersistence_StatementCache",
	"_OBJC_CLASS_$__EDThreadPersistence_ThreadMessages", "_OBJC_CLASS_$__EDThreadPersistence_ThreadScope", "_OBJC_CLASS_$__EDThreadPositionChangeSet",
	"_OBJC_CLASS_$__EDThreadQueryUnderlyingHandlers", "_OBJC_CLASS_$__EDThreadScopeInfo", "_OBJC_CLASS_$__EDUserActionState",
	"_OBJC_CLASS_$__EDWrappedMessage", "_OBJC_METACLASS_$_DefaultEDRemindMeNotificationControllerAlarmDateProvider",
	"_OBJC_METACLASS_$_ECWebContentObserver", "_OBJC_METACLASS_$_EDAccountECAccountTransformer", "_OBJC_METACLASS_$_EDAccountRepository",
	"_OBJC_METACLASS_$_EDActivityPersistence", "_OBJC_METACLASS_$_EDActivityRegistry", "_OBJC_METACLASS_$_EDAddBrandIndicatorEvidenceTableUpgradeStep",
	"_OBJC_METACLASS_$_EDAddBrandIndicatorsTableUpgradeStep", "_OBJC_METACLASS_$_EDAddBusinessAddressesTableCategoryColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddBusinessColumnsUpgradeStep", "_OBJC_METACLASS_$_EDAddBusinessesSchemaUpgradeStep",
	"_OBJC_METACLASS_$_EDAddCategorizationStateUpgradeStep", "_OBJC_METACLASS_$_EDAddDisplayDateColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddDownloadStateToMessageGlobalDataUpgradeStep",
	"_OBJC_METACLASS_$_EDAddFollowUpJsonStringForModelEvaluationForSuggestionsColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddFrecencyAndServerMetadataUpgradeStep", "_OBJC_METACLASS_$_EDAddGeneratedSummaryUpgradeStep",
	"_OBJC_METACLASS_$_EDAddIndexingAnalyticsTablesUpgradeStep", "_OBJC_METACLASS_$_EDAddIsUrgentColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddMailboxDatabaseIDColumnToMailboxActionsDataUpgradeStep", "_OBJC_METACLASS_$_EDAddMailboxSyncInfoUpgradeStep",
	"_OBJC_METACLASS_$_EDAddMessageIDHeaderUpgradeStep", "_OBJC_METACLASS_$_EDAddMessagesBrandIndicatorColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddMessagesDeletedDateReceivedIndexUpgradeStep", "_OBJC_METACLASS_$_EDAddMessagesFollowUpColumnUpgradeStep",
	"_OBJC_METACLASS_$_EDAddMessagesSearchableMessageColumnUpgradeStep", "_OBJC_METACLASS_$_EDAddMessagesValidationStateUpgradeStep",
	"_OBJC_METACLASS_$_EDAddReadLaterTableUpgradeStep", "_OBJC_METACLASS_$_EDAddRebuildTableUpgradeStep",
	"_OBJC_METACLASS_$_EDAddRemoteContentLinksTableUpgradeStep", "_OBJC_METACLASS_$_EDAddRichLinkTableUpgradeStep",
	"_OBJC_METACLASS_$_EDAddSearchableDataDetectionResultsTableUpgradeStep", "_OBJC_METACLASS_$_EDAddSendLaterTableUpgradeStep",
	"_OBJC_METACLASS_$_EDAddSenderCategoryColumnUpgradeStep", "_OBJC_METACLASS_$_EDAddSendersTableUpgradeStep",
	"_OBJC_METACLASS_$_EDAddThreadTablesUpgradeStep", "_OBJC_METACLASS_$_EDAddUnsubscribeFlagsStep",
	"_OBJC_METACLASS_$_EDAddiCloudCleanupColumnUpgradeStep", "_OBJC_METACLASS_$_EDAttachment", "_OBJC_METACLASS_$_EDAttachmentFileWriter",
	"_OBJC_METACLASS_$_EDAttachmentMetadata", "_OBJC_METACLASS_$_EDAttachmentPersistence", "_OBJC_METACLASS_$_EDAttachmentPersistenceManager",
	"_OBJC_METACLASS_$_EDBIMIManager", "_OBJC_METACLASS_$_EDBatchingMessageQueryIterator", "_OBJC_METACLASS_$_EDBiomeBlackPearlLogger",
	"_OBJC_METACLASS_$_EDBiomeInteractionEventLog", "_OBJC_METACLASS_$_EDBusinessChatServicesBusinessesGrouping",
	"_OBJC_METACLASS_$_EDBusinessCloudStorage", "_OBJC_METACLASS_$_EDBusinessCommonPrefixGroupingUpgradeStep",
	"_OBJC_METACLASS_$_EDBusinessConnectMetadataProvider", "_OBJC_METACLASS_$_EDBusinessPersistence", "_OBJC_METACLASS_$_EDCachingMailboxPredictor",
	"_OBJC_METACLASS_$_EDCategorizationProgress", "_OBJC_METACLASS_$_EDCategorizationSyncManager", "_OBJC_METACLASS_$_EDCategoryCoreAnalyticsLogger",
	"_OBJC_METACLASS_$_EDCategoryMigrator", "_OBJC_METACLASS_$_EDCategoryPersistence", "_OBJC_METACLASS_$_EDCategoryPowerLog",
	"_OBJC_METACLASS_$_EDCategorySubsystem", "_OBJC_METACLASS_$_EDCleanModelResultColumnsUpgradeStep", "_OBJC_METACLASS_$_EDClientResumer",
	"_OBJC_METACLASS_$_EDClientState", "_OBJC_METACLASS_$_EDCloudKitControl", "_OBJC_METACLASS_$_EDCloudMirroringPersistentStore",
	"_OBJC_METACLASS_$_EDConcreteLocalSearchProvider", "_OBJC_METACLASS_$_EDConversationDailyCloudExportActivityManager",
	"_OBJC_METACLASS_$_EDConversationDailyiCloudExporter", "_OBJC_METACLASS_$_EDConversationInfo", "_OBJC_METACLASS_$_EDConversationMultipleRemoteStorage",
	"_OBJC_METACLASS_$_EDConversationPersistence", "_OBJC_METACLASS_$_EDConversationPruningActivityManager",
	"_OBJC_METACLASS_$_EDConversationRemoteCloudKitStorage", "_OBJC_METACLASS_$_EDConversationRemoteKVSStorage",
	"_OBJC_METACLASS_$_EDCoreAnalyticAccountMapper", "_OBJC_METACLASS_$_EDCoreAnalyticAccountMapperService",
	"_OBJC_METACLASS_$_EDCoreAnalyticsBiomeInteractionEventLog", "_OBJC_METACLASS_$_EDDaemonInterfaceFactory",
	"_OBJC_METACLASS_$_EDDataDetectionPersistence", "_OBJC_METACLASS_$_EDDataDetectionUtilities",
	"_OBJC_METACLASS_$_EDDefaultSendLaterUpdateControllerAlarmDateProvider", "_OBJC_METACLASS_$_EDDiagnosticInfoGatherer",
	"_OBJC_METACLASS_$_EDDisplayNameGroupingTrie", "_OBJC_METACLASS_$_EDDropMessagesReadIndexUpgradeStep", "_OBJC_METACLASS_$_EDEnqueuedDonation",
	"_OBJC_METACLASS_$_EDExistingMessageWithMessageIDHeader", "_OBJC_METACLASS_$_EDFetchController",
	"_OBJC_METACLASS_$_EDForceRecategorizationUpgradeStep", "_OBJC_METACLASS_$_EDFoundationModelContextGenerator",
	"_OBJC_METACLASS_$_EDGmailLabelPersistence", "_OBJC_METACLASS_$_EDGroupedSender", "_OBJC_METACLASS_$_EDGroupedSenderQueryHandler",
	"_OBJC_METACLASS_$_EDHeuristicsMailboxPredictor", "_OBJC_METACLASS_$_EDIMAPTimeToDownloadAnalytics", "_OBJC_METACLASS_$_EDInMemoryThread",
	"_OBJC_METACLASS_$_EDInMemoryThreadCollection", "_OBJC_METACLASS_$_EDInMemoryThreadQueryHandler", "_OBJC_METACLASS_$_EDIndexedAttachment",
	"_OBJC_METACLASS_$_EDIndexedItems", "_OBJC_METACLASS_$_EDIndexedMessage", "_OBJC_METACLASS_$_EDIndexedRichLink",
	"_OBJC_METACLASS_$_EDIndexingDiagnosticsGatherer", "_OBJC_METACLASS_$_EDInteractionEvent",
	"_OBJC_METACLASS_$_EDInteractionEventLogLegacyPersistentBitsProvider", "_OBJC_METACLASS_$_EDInteractionEventLogMultiplexer",
	"_OBJC_METACLASS_$_EDInteractionEventLogPersistence", "_OBJC_METACLASS_$_EDInteractionEventLogSaltProvider", "_OBJC_METACLASS_$_EDInteractionLogger",
	"_OBJC_METACLASS_$_EDLexicon", "_OBJC_METACLASS_$_EDListUnsubscribeHandler", "_OBJC_METACLASS_$_EDLocalActionPersistence",
	"_OBJC_METACLASS_$_EDLocalSearchInfoCollector", "_OBJC_METACLASS_$_EDLocalizableStrings", "_OBJC_METACLASS_$_EDMailAnalyticsCollector",
	"_OBJC_METACLASS_$_EDMailDropMetadataGenerator", "_OBJC_METACLASS_$_EDMailDropWebViewScriptHandler", "_OBJC_METACLASS_$_EDMailboxAction",
	"_OBJC_METACLASS_$_EDMailboxActionPersistence", "_OBJC_METACLASS_$_EDMailboxPersistence", "_OBJC_METACLASS_$_EDMailboxPersistenceStatistics",
	"_OBJC_METACLASS_$_EDMailboxPredictionController", "_OBJC_METACLASS_$_EDMailboxProvider", "_OBJC_METACLASS_$_EDMailboxRepository",
	"_OBJC_METACLASS_$_EDMarkCertificateVerifier", "_OBJC_METACLASS_$_EDMessageActionHandler", "_OBJC_METACLASS_$_EDMessageActionProvider",
	"_OBJC_METACLASS_$_EDMessageAttachmentMetadata", "_OBJC_METACLASS_$_EDMessageAuthenticationAndCategoryMigrator",
	"_OBJC_METACLASS_$_EDMessageAuthenticationStateMigrator", "_OBJC_METACLASS_$_EDMessageAuthenticator",
	"_OBJC_METACLASS_$_EDMessageCategorizationResult", "_OBJC_METACLASS_$_EDMessageCategorizationResultMetadata", "_OBJC_METACLASS_$_EDMessageCategorizer",
	"_OBJC_METACLASS_$_EDMessageChangeManager", "_OBJC_METACLASS_$_EDMessageCountQueryHandler", "_OBJC_METACLASS_$_EDMessageDataLayoutManager",
	"_OBJC_METACLASS_$_EDMessageDecoder", "_OBJC_METACLASS_$_EDMessageGlobalDataBlackPearlUpgradeStep", "_OBJC_METACLASS_$_EDMessageListItemPredicates",
	"_OBJC_METACLASS_$_EDMessagePersistence", "_OBJC_METACLASS_$_EDMessagePersistenceStatistics", "_OBJC_METACLASS_$_EDMessageQueryEvaluator",
	"_OBJC_METACLASS_$_EDMessageQueryHandler", "_OBJC_METACLASS_$_EDMessageQueryHelper", "_OBJC_METACLASS_$_EDMessageQueryParser",
	"_OBJC_METACLASS_$_EDMessageQueryTransformer", "_OBJC_METACLASS_$_EDMessageRepository", "_OBJC_METACLASS_$_EDMessageRepositoryQueryHandler",
	"_OBJC_METACLASS_$_EDMessageSearchInfo", "_OBJC_METACLASS_$_EDMessageTransformer",
	"_OBJC_METACLASS_$_EDMigrateBlockedSenderEnabledToBlockedSenderActionEnumUpgradeStep", "_OBJC_METACLASS_$_EDMigrateCategoryTypeUpgradeStep",
	"_OBJC_METACLASS_$_EDMigrateServerMetadataFromPListUpgradeStep", "_OBJC_METACLASS_$_EDMigrateUserDefaultsUpgradeStep",
	"_OBJC_METACLASS_$_EDNonAcceptingServer", "_OBJC_METACLASS_$_EDOTCKeywords", "_OBJC_METACLASS_$_EDOutgoingMessageRepository",
	"_OBJC_METACLASS_$_EDOverrideRuleRecord", "_OBJC_METACLASS_$_EDPersistedAttachmentID", "_OBJC_METACLASS_$_EDPersistedBIMIInfo",
	"_OBJC_METACLASS_$_EDPersistedMessageID", "_OBJC_METACLASS_$_EDPersistedRichLinkID", "_OBJC_METACLASS_$_EDPersistence",
	"_OBJC_METACLASS_$_EDPersistenceAssociationPlaceholder", "_OBJC_METACLASS_$_EDPersistenceDatabase",
	"_OBJC_METACLASS_$_EDPersistenceDatabaseConnection", "_OBJC_METACLASS_$_EDPersistenceDatabaseConnectionPool",
	"_OBJC_METACLASS_$_EDPersistenceDatabaseGenerationWindow", "_OBJC_METACLASS_$_EDPersistenceDatabaseJournal",
	"_OBJC_METACLASS_$_EDPersistenceDatabaseJournalManager", "_OBJC_METACLASS_$_EDPersistenceDatabaseSchema",
	"_OBJC_METACLASS_$_EDPersistenceForeignKeyPlaceholder", "_OBJC_METACLASS_$_EDPersistenceHookRegistry",
	"_OBJC_METACLASS_$_EDPersonaPersistenceLayoutManager", "_OBJC_METACLASS_$_EDPopulateSendersTableMigrationStep",
	"_OBJC_METACLASS_$_EDPrecomputedThreadQueryHandler", "_OBJC_METACLASS_$_EDPreviouslyDownloadedMessageData",
	"_OBJC_METACLASS_$_EDProtectedDatabasePersistence", "_OBJC_METACLASS_$_EDQueryCreator", "_OBJC_METACLASS_$_EDReadLaterCloudStorage",
	"_OBJC_METACLASS_$_EDReadLaterCloudStorageChangeElement", "_OBJC_METACLASS_$_EDReadLaterPersistence",
	"_OBJC_METACLASS_$_EDRemindMeNotificationController", "_OBJC_METACLASS_$_EDRemoteClient", "_OBJC_METACLASS_$_EDRemoteClientResumer",
	"_OBJC_METACLASS_$_EDRemoteContentCacheConfiguration", "_OBJC_METACLASS_$_EDRemoteContentManager", "_OBJC_METACLASS_$_EDRemoteContentPersistence",
	"_OBJC_METACLASS_$_EDRemoveReadAndSendLaterTables", "_OBJC_METACLASS_$_EDRemoveUnusedSchemaTableUpgradeStep",
	"_OBJC_METACLASS_$_EDRenameThreadsTableUpgradeStep", "_OBJC_METACLASS_$_EDRichLinkData", "_OBJC_METACLASS_$_EDRichLinkPersistence",
	"_OBJC_METACLASS_$_EDSMIMEAnalyticsCollector", "_OBJC_METACLASS_$_EDSQLQueryLogger", "_OBJC_METACLASS_$_EDSQLQueryStatistics",
	"_OBJC_METACLASS_$_EDSearchProvider", "_OBJC_METACLASS_$_EDSearchableAttachment", "_OBJC_METACLASS_$_EDSearchableIndex",
	"_OBJC_METACLASS_$_EDSearchableIndexAnalyticsPersistence", "_OBJC_METACLASS_$_EDSearchableIndexAttachmentItem",
	"_OBJC_METACLASS_$_EDSearchableIndexAttachmentItemMetadatum", "_OBJC_METACLASS_$_EDSearchableIndexDiagnosticsController",
	"_OBJC_METACLASS_$_EDSearchableIndexDiagnosticsSnapshot", "_OBJC_METACLASS_$_EDSearchableIndexExpressionGenerator",
	"_OBJC_METACLASS_$_EDSearchableIndexItem", "_OBJC_METACLASS_$_EDSearchableIndexManager", "_OBJC_METACLASS_$_EDSearchableIndexPendingItem",
	"_OBJC_METACLASS_$_EDSearchableIndexPersistence", "_OBJC_METACLASS_$_EDSearchableIndexPersistenceAttachmentDatum",
	"_OBJC_METACLASS_$_EDSearchableIndexPersistenceRichLinkDatum", "_OBJC_METACLASS_$_EDSearchableIndexQueryTransformer",
	"_OBJC_METACLASS_$_EDSearchableIndexRichLinkItem", "_OBJC_METACLASS_$_EDSearchableIndexRichLinkItemMetadatum",
	"_OBJC_METACLASS_$_EDSearchableIndexScheduler", "_OBJC_METACLASS_$_EDSearchableIndexSchedulerState", "_OBJC_METACLASS_$_EDSearchableIndexState",
	"_OBJC_METACLASS_$_EDSearchableIndexUpdates", "_OBJC_METACLASS_$_EDSearchableMessage", "_OBJC_METACLASS_$_EDSearchableMessageAttachments",
	"_OBJC_METACLASS_$_EDSearchableMessageAuthenticationState", "_OBJC_METACLASS_$_EDSearchableMessageCategoryUpdate",
	"_OBJC_METACLASS_$_EDSearchableMessageFlags", "_OBJC_METACLASS_$_EDSearchableMessageUpdate",
	"_OBJC_METACLASS_$_EDSearchableMessagesIndexReindexTypeUpgradeStep", "_OBJC_METACLASS_$_EDSearchableRichLink",
	"_OBJC_METACLASS_$_EDSectionQueryItemHelper", "_OBJC_METACLASS_$_EDSelectedDecoder", "_OBJC_METACLASS_$_EDSendLaterUpdateController",
	"_OBJC_METACLASS_$_EDSenderPersistence", "_OBJC_METACLASS_$_EDSenderRepository", "_OBJC_METACLASS_$_EDServer",
	"_OBJC_METACLASS_$_EDServerMessagePersistence", "_OBJC_METACLASS_$_EDServerMessagePersistenceFactory",
	"_OBJC_METACLASS_$_EDSkyAddMessageAttachmentsAndMigrateAttachmentsTableUpgradeStep", "_OBJC_METACLASS_$_EDSortableThreadProxy",
	"_OBJC_METACLASS_$_EDSortableThreadProxyAdditionalProperties", "_OBJC_METACLASS_$_EDSpotlightDaemonClient", "_OBJC_METACLASS_$_EDSubjectTokenizer",
	"_OBJC_METACLASS_$_EDSynapseAttributes", "_OBJC_METACLASS_$_EDSyncableSettings", "_OBJC_METACLASS_$_EDTableMetadataPersistence",
	"_OBJC_METACLASS_$_EDTaskScheduler", "_OBJC_METACLASS_$_EDThreadMigrator", "_OBJC_METACLASS_$_EDThreadMigratorManager",
	"_OBJC_METACLASS_$_EDThreadPersistence", "_OBJC_METACLASS_$_EDThreadQueryHandler", "_OBJC_METACLASS_$_EDThreadScopeManager",
	"_OBJC_METACLASS_$_EDTransactionService", "_OBJC_METACLASS_$_EDTruncateMailboxUpgradeStep", "_OBJC_METACLASS_$_EDUbiquitousConversationManager",
	"_OBJC_METACLASS_$_EDUpdateOthersCategoryTypeUpgradeStep", "_OBJC_METACLASS_$_EDUpdateThrottler", "_OBJC_METACLASS_$_EDUserNotificationFilter",
	"_OBJC_METACLASS_$_EDUserNotificationMailboxCutoffController", "_OBJC_METACLASS_$_EDVIPManager", "_OBJC_METACLASS_$_EDVIPManagerProxy",
	"_OBJC_METACLASS_$_EDVisibleMessagesReloadRegistry", "_OBJC_METACLASS_$_EDWebContentParser", "_OBJC_METACLASS_$_EDWebContentParserResults",
	"_OBJC_METACLASS_$_EDWebContentParserState", "_OBJC_METACLASS_$_EDWidgetUpdateController", "_OBJC_METACLASS_$_EDiCloudAliasSupport",
	"_OBJC_METACLASS_$__EDCombinedMessageInfo", "_OBJC_METACLASS_$__EDDeleteReconciliationMergeHandler", "_OBJC_METACLASS_$__EDDisplayNameGroupingTrie",
	"_OBJC_METACLASS_$__EDDisplayNameGroupingTrieNode", "_OBJC_METACLASS_$__EDGroupedSenderList",
	"_OBJC_METACLASS_$__EDInMemoryThreadCollectionOldestThreadsState", "_OBJC_METACLASS_$__EDLazyWrappedMessage",
	"_OBJC_METACLASS_$__EDMailboxServerCount", "_OBJC_METACLASS_$__EDMessageChangeManagerFlagChange", "_OBJC_METACLASS_$__EDMessageDuplicateInfo",
	"_OBJC_METACLASS_$__EDMessageItemIDCollector", "_OBJC_METACLASS_$__EDMessageQueryHandlerList", "_OBJC_METACLASS_$__EDMessageQueryHelperEntry",
	"_OBJC_METACLASS_$__EDPartitionedObjectIDs", "_OBJC_METACLASS_$__EDPersistenceDatabaseConnectionWrapper",
	"_OBJC_METACLASS_$__EDReplaceReconciliationMergeHandler", "_OBJC_METACLASS_$__EDSenderAttributes", "_OBJC_METACLASS_$__EDSentToFilter",
	"_OBJC_METACLASS_$__EDThreadMigrationState", "_OBJC_METACLASS_$__EDThreadPersistence_PersistedThread",
	"_OBJC_METACLASS_$__EDThreadPersistence_SQLHelper", "_OBJC_METACLASS_$__EDThreadPersistence_StatementCache",
	"_OBJC_METACLASS_$__EDThreadPersistence_ThreadMessages", "_OBJC_METACLASS_$__EDThreadPersistence_ThreadScope",
	"_OBJC_METACLASS_$__EDThreadPositionChangeSet", "_OBJC_METACLASS_$__EDThreadQueryUnderlyingHandlers", "_OBJC_METACLASS_$__EDThreadScopeInfo",
	"_OBJC_METACLASS_$__EDUserActionState", "_OBJC_METACLASS_$__EDWrappedMessage", "__ef_log_EDAddBrandIndicatorEvidenceTableUpgradeStep",
	"__ef_log_EDBIMIManager", "__ef_log_EDBusinessCloudStorage", "__ef_log_EDDataDetectionPersistence", "__ef_log_EDGroupedSenderQueryHandler",
	"__ef_log_EDMailDropMetadataGenerator", "__ef_log_EDMailboxProvider", "__ef_log_EDMarkCertificateVerifier", "__ef_log_EDMessageAuthenticator",
	"__ef_log_EDPersistenceDatabaseConnectionPool", "__ef_log_EDPopulateSendersTableMigrationStep", "__ef_log_EDRemoteContentCacheConfiguration",
	"__ef_log_EDRemoteContentManager", "__ef_log_EDRemoteContentPersistence", "__ef_log_EDRichLinkPersistence", "__ef_log_EDSpotlightDaemonClient",
	"__ef_log_EDSyncableSettings", "__ef_log_EDWebContentParser", "__expandForComparisonPredicate", "__expandForCompoundPredicate", "__expandPredicate",
	"__groupMessagesBySender", "_experimentDeploymentIDKeyName", "_experimentIDKeyName", "_experimentTreatmentIDKeyName", "_finalRuleVersionKeyName",
	"_fuzzedCountForCount", "_fuzzedIntervalForInterval", "_kAccountId", "_kAppLastForegroundedTimestamp", "_kAppTimestampScheduledHour",
	"_kBiomeETLToCABackgroundTaskIdentifier", "_kBlackPearlBreakthroughVersion", "_kBlackPearlCategorizationVersion", "_kBlackPearlFinalRuleVersion",
	"_kBlackPearlModelVersion", "_kBlackPearlSenderModelVersion", "_kColumnNameAddress", "_kColumnNameBrandID", "_kColumnNameBusiness",
	"_kColumnNameBusinessAddressCategory", "_kColumnNameCategory", "_kColumnNameDisplayName", "_kColumnNameDomain", "_kColumnNameLastBCSSync",
	"_kColumnNameLastModified", "_kColumnNameLocalizedBrandName", "_kCoreAnalyticsBackgroundTaskIdentifier", "_kCurrCategoryView",
	"_kEDSearchableIndexOutboxIdentifier", "_kEDSearchableIndexTransportIdentifier", "_kElapsedTimeSinceEmailReceived", "_kEventNameAppOpen",
	"_kEventNameCategorization", "_kEventNameMessageGrain", "_kEventNameRead", "_kEventNameRecategorization", "_kHasIcloudAccountEnabled",
	"_kIsAllInboxesBlackPearlEnabled", "_kIsBreakthrough", "_kIsHistorical", "_kIsMailAccountBlackPearlEnabled", "_kIsMailAccountPersonalAccount",
	"_kIsRead", "_kIsThread", "_kLanguage", "_kMCCCategoryIsNonPersonalAccountKey", "_kMessageId", "_kMetadataPrimaryKey", "_kPredictedCategory",
	"_kPredictedSubcategory", "_kPrevCategoryView", "_kReasonCode", "_kRecategorizationBy", "_kRecategorizationByMessage", "_kRecategorizationBySender",
	"_kRecategorizationMailboxBlackPearl", "_kRecategorizationMailboxInbox", "_kRecategorizationMailboxJunk", "_kRecategorizationMailboxOther",
	"_kRecategorizationMailboxTrash", "_kReceiveTimestamp", "_kReceivingAccountDomain", "_kSearchableIndexItemAddressesAttributeKey",
	"_kSearchableIndexItemLinksAttributeKey", "_kSenderDomain", "_kSenderId", "_kTableNameBusinessAddresses", "_kTableNameBusinessCategories",
	"_kTableNameBusinesses", "_kTrialExperimentDeploymentID", "_kTrialExperimentID", "_kTrialExperimentTreatmentID", "_kTrialRolloutDeploymentID",
	"_kTrialRolloutFactorPackId", "_kTrialRolloutID", "_kUnhashedGlobalMessageID", "_kUserEmailDomainAol", "_kUserEmailDomainApple",
	"_kUserEmailDomainExchange", "_kUserEmailDomainGoogle", "_kUserEmailDomainOther", "_kUserEmailDomainOutlook", "_kUserEmailDomainYahoo",
	"_kUserEmailDomainiCloud", "_modelScoreKeyName", "_modelVersionKeyName", "_reasonCodesKeyName", "_rolloutDeploymentIDKeyName",
	"_rolloutFactorPackIDKeyName", "_rolloutIDKeyName", "_senderModelScoreKeyName", "_senderModelVersionKeyName", "_tsModelScoreKeyName",
	"_tsModelVersionKeyName",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"EDClientExtensionRequestedReloadNotification", "EDClientExtensionAvailabilityDidChange"},
	{"EDClientStateForegroundStateDidChangeKeyIsForeground", "EDClientStateForegroundStateDidChangeKeyIsForeground"},
	{"EDClientStateForegroundStateDidChangeKeyIsScheduled", "EDClientStateForegroundStateDidChangeKeyIsScheduled"},
	{"EDClientStateForegroundStateDidChangeNotification", "EDClientStateForegroundStateDidChange"},
	{"EDClientStateForegroundStateVisibleMailboxesDidChangeNotification", "EDClientStateForegroundStateVisibleMailboxesDidChange"},
	{"EDClientStateIsRunningTestsKey", "isRunningTests"}, {"EDClientStateVisibleMailboxObjectIDsKey", "visibleMailboxObjectIDs"},
	{"EDConversationFlagsChanged", "EDConversationFlagsChanged"},
	{"EDConversationFlagsChangedConversationIDKey", "EDConversationFlagsChangedConversationIDKey"},
	{"EDConversationFlagsChangesKey", "EDConversationFlagsChangesKey"}, {"EDConversationFlagsKey", "EDConversationFlagsKey"},
	{"EDConversationFlagsOldFlags", "EDConversationFlagsOldFlags"}, {"EDConversationFlagsReason", "EDConversationFlagsReason"},
	{"EDConversationRemoteCloudKitStoragePushNotificationName", "EDConversationRemoteCloudKitStoragePushNotificationName"},
	{"EDCoreAnalyticAccountMapperFile", "CAAccountMapper.plist"}, {"EDDDResultCategoryAddress", "address"},
	{"EDDDResultCategoryCalendarEvent", "calendarEvent"}, {"EDDDResultCategoryLink", "link"}, {"EDDDResultCategoryMisc", "misc"},
	{"EDDDResultCategoryPhoneNumber", "phoneNumber"}, {"EDIconApplicationBundleIdentifierKey", "ISIconApplicationBundleIdentifier"},
	{"EDIconConfigurationKey", "IconConfiguration"}, {"EDInteractionEventLogDataKeyDuration", "duration"},
	{"EDInteractionEventLogDataKeyFeatures", "features"}, {"EDInteractionEventLogDataKeyModelIdentifier", "model"},
	{"EDInteractionEventLogDataKeyModelVersion", "version"}, {"EDInteractionEventLogDataKeyScore", "score"},
	{"EDInteractionEventLogDataKeyScrolledToEnd", "scrolled_to_end"}, {"EDInteractionEventLogDataKeyValue", "value"},
	{"EDMOneTimeCodeDeleteVerificationCodesDomain", "com.apple.onetimepasscodes"}, {"EDMailSpotlightIndexErrorDomain", "EDMailSpotlightIndexErrorDomain"},
	{"EDMessageActionHandlerProvidersChangedNotification", "EDMessageActionHandlerProvidersChanged"}, {"EDMessageListItemPredicatesKeyPathBody", "body"},
	{"EDMessageListItemPredicatesKeyPathCategorizationState", "category.state"},
	{"EDMessageListItemPredicatesKeyPathConversationMute", "conversationNotificationLevel.isMute"},
	{"EDMessageListItemPredicatesKeyPathConversationNotify", "conversationNotificationLevel.isNotify"},
	{"EDMessageListItemPredicatesKeyPathLabels", "labels"}, {"EDMessageListItemPredicatesKeyPathListIDHash", "listIDHash"},
	{"EDMessageListItemPredicatesKeyPathMailboxObjectIDs", "mailboxObjectIDs.url.absoluteString"},
	{"EDMessageListItemPredicatesKeyPathMessageID", "messageID"}, {"EDMessageListItemPredicatesKeyPathMessageIDHeader", "messageIDHeader"},
	{"EDMessageListItemPredicatesKeyPathModelCategory", "category.modelCategory"},
	{"EDMessageListItemPredicatesKeyPathModelHighImpact", "category.modelHighImpact"},
	{"EDMessageListItemPredicatesKeyPathModelVersion", "category.modelVersion"},
	{"EDMessageListItemPredicatesKeyPathRecipientCcAddress", "ccList.emailAddressValue.simpleAddress"},
	{"EDMessageListItemPredicatesKeyPathRecipientCcDisplayName", "ccList.emailAddressValue.displayName"},
	{"EDMessageListItemPredicatesKeyPathRecipientToAddress", "toList.emailAddressValue.simpleAddress"},
	{"EDMessageListItemPredicatesKeyPathRecipientToDisplayName", "toList.emailAddressValue.displayName"},
	{"EDMessageListItemPredicatesKeyPathRecipients", "recipients"}, {"EDMessageListItemPredicatesKeyPathRowID", "rowid"},
	{"EDMessageListItemPredicatesKeyPathSenderAddress", "senderAddress.emailAddressValue.simpleAddress"},
	{"EDMessageListItemPredicatesKeyPathSenderCategory", "category.senderCategory"},
	{"EDMessageListItemPredicatesKeyPathSenderDisplayName", "senderAddress.emailAddressValue.displayName"},
	{"EDMessageListItemPredicatesKeyPathSpotlight", "Spotlight"}, {"EDMessageListItemPredicatesKeyPathSpotlightAnyRecipient", "AnyRecipient"},
	{"EDMessageListItemPredicatesKeyPathSpotlightSender", "From"}, {"EDMessageListItemPredicatesKeyPathSpotlightSubject", "Subject"},
	{"EDMessageListItemPredicatesKeyPathSubject", "subject.subjectString"}, {"EDMessageListItemPredicatesKeyPathValidationState", "validation.state"},
	{"EDNotificationDidSyncMailbox", "EDNotificationDidSyncMailbox"}, {"EDNotificationKeyMailbox", "EDNotificationKeyMailbox"},
	{"EDNotificationWillSyncMailbox", "EDNotificationWillSyncMailbox"}, {"EDOneTimeCodeDeleteVerificationCodesKey", "DeleteVerificationCodes"},
	{"EDOneTimeCodeDeleteVerificationCodesOnboardingVersionKey", "DeleteVerificationCodesOnboardingVersion"},
	{"EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification", "EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification"},
	{"EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification", "EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification"},
	{"EDPasswordSettingDomain", "com.apple.Passwords-Settings.extension"}, {"EDPersistedMessagePropertyAuthenticationState", "AuthenticationState"},
	{"EDPersistedMessagePropertyBrandIndicatorLocation", "BrandIndicatorLocation"}, {"EDPersistedMessagePropertyGeneratedSummary", "GeneratedSummary"},
	{"EDPropertyMapperLookupKeySelectIndex", "EDPropertyMapperLookupKeySelectIndex"}, {"EDReadLaterCloudStorageDictionaryKeyDate", "date"},
	{"EDReadLaterCloudStorageDictionaryKeyDisplayDate", "display-date"}, {"EDReadLaterCloudStorageDictionaryKeyMessageID", "message-id"},
	{"EDSearchableIndexAttachmentIsOrderFile", "EDSearchableIndexAttachmentIsOrderFile"},
	{"EDSearchableIndexDefaultsKeyLastKnownReindexReasons", "LastKnownReindexReasons"},
	{"EDSearchableIndexDefaultsKeyLocalIndexSnapshots", "InternalIndexingDiagnostics"},
	{"EDSearchableIndexDefaultsKeyRemoteIndexSnapsnots", "InternalRemoteIndexingDiagnostics"}, {"EDSearchableIndexDiagnosticsSnapshotKeyDate", "Date"},
	{"EDSearchableIndexDiagnosticsSnapshotKeyIndexableMessages", "IndexableMessages"},
	{"EDSearchableIndexDiagnosticsSnapshotKeyMessagesIndexed", "MessagesIndexed"},
	{"EDSearchableIndexDiagnosticsSnapshotKeyMessagesToRedonate", "MessagesToRedonate"}, {"EDSearchableIndexDiagnosticsSnapshotKeyTurboMode", "Turbo"},
	{"EDSearchableIndexItemEncryptedAttributeName", "Encrypted"},
	{"EDSearchableIndexQueryTransformerThreadDictionaryKeySnippetHints", "EDSearchableIndexQueryTransformer.snippetHints"},
	{"EDSearchableIndexSchedulerActivityTypeBudgeted", "budgeted"}, {"EDSearchableIndexSchedulerActivityTypeMaintenance", "maintenance"},
	{"EDSyncableSettingsKeyTrackingProtection", "tp"}, {"EDSyncableSettingsMapKeyCloudKey", "cloudKey"},
	{"EDSyncableSettingsMapKeyCustomMergeBlock", "customMergeBlock"}, {"EDSyncableSettingsMapKeyMergeType", "mergeType"},
	{"EDThreadSortKeyDateAscending", "DateAscending"}, {"EDThreadSortKeyDateDescending", "DateDescending"},
	{"EDThreadSortKeyDisplayDateAscending", "DisplayDateAscending"}, {"EDThreadSortKeyDisplayDateDescending", "DisplayDateDescending"},
	{"EDThreadSortKeyInvalid", "Invalid"}, {"EDThreadSortKeyIsUrgentAscending", "UrgentAscending"},
	{"EDThreadSortKeyIsUrgentDescending", "UrgentDescending"}, {"EDUserDefaultUserNotificationMailboxCutoffs", "UserNotificationMailboxCutoffs"},
	{"EMPersistenceConversationFlagChangeKeyIsMuted", "MessageConversationIsMuted"},
	{"EMPersistenceConversationFlagChangeKeyIsVIP", "MessageConversationIsVIP"},
	{"EMUserDefaultBlackPearlDeploymentID", "BlackPearlExperimentDeploymentID"}, {"EMUserDefaultBlackPearlExperimentID", "BlackPearlExperimentID"},
	{"EMUserDefaultBlackPearlFinalRuleVersion", "BlackPearlFinalRuleVersion"}, {"EMUserDefaultBlackPearlModelVersion", "BlackPearlModelVersion"},
	{"EMUserDefaultBlackPearlRolloutDeploymentID", "BlackPearlRolloutDeploymentID"},
	{"EMUserDefaultBlackPearlRolloutFactorPackID", "BlackPearlRolloutFactorPackID"}, {"EMUserDefaultBlackPearlRolloutID", "BlackPearlRolloutID"},
	{"EMUserDefaultBlackPearlSenderModelVersion", "BlackPearlSenderModelVersion"}, {"EMUserDefaultBlackPearlTSModelVersion", "BlackPearlTSModelVersion"},
	{"EMUserDefaultBlackPearlTreatmentID", "BlackPearlExperimentTreatmentID"},
	{"LibraryMessageRichLinkDataBecameAvailableNotification", "LibraryMessageRichLinkDataBecameAvailableNotification"},
	{"experimentDeploymentIDKeyName", "experimentDeploymentID"}, {"experimentIDKeyName", "experimentID"},
	{"experimentTreatmentIDKeyName", "experimentTreatmentID"}, {"finalRuleVersionKeyName", "finalRuleVersion"}, {"kAccountId", "accountId"},
	{"kAppLastForegroundedTimestamp", "lastForegroundedTimestamp"}, {"kAppTimestampScheduledHour", "scheduledHour"},
	{"kBiomeETLToCABackgroundTaskIdentifier", "com.apple.mail.blackpearl.biome.etl.coreanalytics"},
	{"kBlackPearlBreakthroughVersion", "blackPearlBreakthroughVersion"}, {"kBlackPearlCategorizationVersion", "blackPearlCategorizationVersion"},
	{"kBlackPearlFinalRuleVersion", "blackPearlFinalRuleVersion"}, {"kBlackPearlModelVersion", "blackPearlModelVersion"},
	{"kBlackPearlSenderModelVersion", "blackPearlSenderModelVersion"}, {"kColumnNameAddress", "address"}, {"kColumnNameBrandID", "brand_id"},
	{"kColumnNameBusiness", "business"}, {"kColumnNameBusinessAddressCategory", "category"}, {"kColumnNameCategory", "category"},
	{"kColumnNameDisplayName", "address_comment"}, {"kColumnNameDomain", "domain"}, {"kColumnNameLastBCSSync", "last_bcs_sync"},
	{"kColumnNameLastModified", "last_modified"}, {"kColumnNameLocalizedBrandName", "localized_brand_name"},
	{"kCoreAnalyticsBackgroundTaskIdentifier", "com.apple.mail.blackpearl.analytics"}, {"kCurrCategoryView", "currCategoryView"},
	{"kEDSearchableIndexOutboxIdentifier", "mailbox.outbox"}, {"kEDSearchableIndexTransportIdentifier", "com.apple.mail"},
	{"kElapsedTimeSinceEmailReceived", "elapsedTimeSinceEmailReceived"}, {"kEventNameAppOpen", "com.apple.mail.categorization.mailapp.open"},
	{"kEventNameCategorization", "com.apple.mail.categorization.receive"}, {"kEventNameMessageGrain", "com.apple.mail.categorization.message.sampled"},
	{"kEventNameRead", "com.apple.mail.categorization.read"}, {"kEventNameRecategorization", "com.apple.mail.categorization.recategorize"},
	{"kHasIcloudAccountEnabled", "hasIcloudAccountEnabled"}, {"kIsAllInboxesBlackPearlEnabled", "isAllInboxesBlackPearlEnabled"},
	{"kIsBreakthrough", "isBreakthrough"}, {"kIsHistorical", "isHistorical"}, {"kIsMailAccountBlackPearlEnabled", "isMailAccountBlackPearlEnabled"},
	{"kIsMailAccountPersonalAccount", "isMailAccountPersonalAccount"}, {"kIsRead", "isRead"}, {"kIsThread", "isThread"}, {"kLanguage", "language"},
	{"kMCCCategoryIsNonPersonalAccountKey", "kMCCCategoryIsNonPersonalAccountKey"}, {"kMessageId", "messageId"},
	{"kMetadataPrimaryKey", "metadataPrimaryKey"}, {"kPredictedCategory", "predictedCategory"}, {"kPredictedSubcategory", "predictedSubcategory"},
	{"kPrevCategoryView", "prevCategoryView"}, {"kReasonCode", "reasonCodes"}, {"kRecategorizationBy", "recategorizationBy"},
	{"kRecategorizationByMessage", "UserOnEmail"}, {"kRecategorizationBySender", "MailRuleOnSenderEmailID"},
	{"kRecategorizationMailboxBlackPearl", "BlackPearlMailbox"}, {"kRecategorizationMailboxInbox", "Inbox"}, {"kRecategorizationMailboxJunk", "Junk"},
	{"kRecategorizationMailboxOther", "Other"}, {"kRecategorizationMailboxTrash", "Trash"}, {"kReceiveTimestamp", "receivedTimestamp"},
	{"kReceivingAccountDomain", "receivingAccountDomain"}, {"kSearchableIndexItemAddressesAttributeKey", "com_apple_mail_addresses"},
	{"kSearchableIndexItemLinksAttributeKey", "com_apple_mail_links"}, {"kSenderDomain", "senderDomain"}, {"kSenderId", "senderId"},
	{"kTableNameBusinessAddresses", "business_addresses"}, {"kTableNameBusinessCategories", "business_categories"}, {"kTableNameBusinesses", "businesses"},
	{"kTrialExperimentDeploymentID", "trialExperimentDeploymentIdentifier"}, {"kTrialExperimentID", "trialExperimentIdentifier"},
	{"kTrialExperimentTreatmentID", "trialExperimentTreatmentIdentifier"}, {"kTrialRolloutDeploymentID", "trialRolloutDeploymentIdentifier"},
	{"kTrialRolloutFactorPackId", "trialRolloutFactorPackIdentifier"}, {"kTrialRolloutID", "trialRolloutIdentifier"},
	{"kUnhashedGlobalMessageID", "unhashedGlobalMessageIDs"}, {"kUserEmailDomainAol", "Aol"}, {"kUserEmailDomainApple", "Apple"},
	{"kUserEmailDomainExchange", "Exchange"}, {"kUserEmailDomainGoogle", "Google"}, {"kUserEmailDomainOther", "Other"},
	{"kUserEmailDomainOutlook", "Outlook"}, {"kUserEmailDomainYahoo", "Yahoo"}, {"kUserEmailDomainiCloud", "iCloud"}, {"modelScoreKeyName", "score"},
	{"modelVersionKeyName", "modelVersion"}, {"reasonCodesKeyName", "reasonCodes"}, {"rolloutDeploymentIDKeyName", "rolloutDeploymentID"},
	{"rolloutFactorPackIDKeyName", "rolloutFactorPackID"}, {"rolloutIDKeyName", "rolloutID"}, {"senderModelScoreKeyName", "senderScore"},
	{"senderModelVersionKeyName", "senderModelVersion"}, {"tsModelScoreKeyName", "tsScore"}, {"tsModelVersionKeyName", "tsModelVersion"},
};

static const char *const kFunctions[] = {
	"EDAttachmentsLog", "EDCategoryPowerLogDidCreateInstance", "EDDescriptionForConversationFlags", "EDIndexableItemCompare", "EDLibraryLog",
	"EDRemindMeLog", "EDSenderLog", "EDUserNotificationCenterLog", "_ef_log_EDAddBrandIndicatorEvidenceTableUpgradeStep", "_ef_log_EDBIMIManager",
	"_ef_log_EDBusinessCloudStorage", "_ef_log_EDDataDetectionPersistence", "_ef_log_EDGroupedSenderQueryHandler", "_ef_log_EDMailDropMetadataGenerator",
	"_ef_log_EDMailboxProvider", "_ef_log_EDMarkCertificateVerifier", "_ef_log_EDMessageAuthenticator", "_ef_log_EDPersistenceDatabaseConnectionPool",
	"_ef_log_EDPopulateSendersTableMigrationStep", "_ef_log_EDRemoteContentCacheConfiguration", "_ef_log_EDRemoteContentManager",
	"_ef_log_EDRemoteContentPersistence", "_ef_log_EDRichLinkPersistence", "_ef_log_EDSpotlightDaemonClient", "_ef_log_EDSyncableSettings",
	"_ef_log_EDWebContentParser", "_expandForComparisonPredicate", "_expandForCompoundPredicate", "_expandPredicate", "_groupMessagesBySender",
	"fuzzedCountForCount", "fuzzedIntervalForInterval",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 292,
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

/* The Swift names, sorted by strcmp; present when the framework is built with Swift. */
static const char *const kSwiftNames[] = {
	"_$s11EmailDaemon19MailMessageEntityIDV04maildF016uniqueIdentifier18fileProtectionTypeACSS_SSSo06NSFilekL0atcfC",
	"_$s11EmailDaemon19MailMessageEntityIDV04maildF0SSvM",
	"_$s11EmailDaemon19MailMessageEntityIDV04maildF0SSvg",
	"_$s11EmailDaemon19MailMessageEntityIDV04maildF0SSvpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV04maildF0SSvs",
	"_$s11EmailDaemon19MailMessageEntityIDV06bundleF0SSvg",
	"_$s11EmailDaemon19MailMessageEntityIDV06bundleF0SSvpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV07encodedF0SSvM",
	"_$s11EmailDaemon19MailMessageEntityIDV07encodedF0SSvg",
	"_$s11EmailDaemon19MailMessageEntityIDV07encodedF0SSvpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV07encodedF0SSvs",
	"_$s11EmailDaemon19MailMessageEntityIDV15protectionClassSo20NSFileProtectionTypeavg",
	"_$s11EmailDaemon19MailMessageEntityIDV15protectionClassSo20NSFileProtectionTypeavpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV16uniqueIdentifierSSvM",
	"_$s11EmailDaemon19MailMessageEntityIDV16uniqueIdentifierSSvg",
	"_$s11EmailDaemon19MailMessageEntityIDV16uniqueIdentifierSSvpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV16uniqueIdentifierSSvs",
	"_$s11EmailDaemon19MailMessageEntityIDV4withACSgSS_tcfC",
	"_$s11EmailDaemon19MailMessageEntityIDV5usingACSo9EMMessageC_tcfC",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionO013searchIndexereG0SSvgZ",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionO013searchIndexereG0SSvpZMV",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionO04maileG0SSvgZ",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionO04maileG0SSvpZMV",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionOMa",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionOMn",
	"_$s11EmailDaemon19MailMessageEntityIDV7VersionON",
	"_$s11EmailDaemon19MailMessageEntityIDV7versionSSvg",
	"_$s11EmailDaemon19MailMessageEntityIDV7versionSSvpMV",
	"_$s11EmailDaemon19MailMessageEntityIDV9delimiterSSvgZ",
	"_$s11EmailDaemon19MailMessageEntityIDV9delimiterSSvpZMV",
	"_$s11EmailDaemon19MailMessageEntityIDVMa",
	"_$s11EmailDaemon19MailMessageEntityIDVMn",
	"_$s11EmailDaemon19MailMessageEntityIDVN",
};
enum { kSwiftCount = (int)(sizeof(kSwiftNames) / sizeof(kSwiftNames[0])) };
static uint32_t swift_n, swift_fnd; // 1 when the framework links libswiftCore and libswiftFoundation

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
			else if (strcmp(nm, "/usr/lib/swift/libswiftCore.dylib") == 0) ++swift_n;
			else if (strcmp(nm, "/usr/lib/swift/libswiftFoundation.dylib") == 0) ++swift_fnd;
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/CoreData.framework/") && ends_with(nm, "/CoreData")) ++has_ext;
				else if (strstr(nm, "/Email.framework/") && ends_with(nm, "/Email")) ++has_ext;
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
	    has_fnd != 1 || has_ext != 2 || swift_n > 1 || swift_fnd != swift_n || sym_n != 1 || dysym_n != 1 || nextdef != (uint32_t)(kExpectedCount + (swift_n ? kSwiftCount : 0)) || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1], *swift[kSwiftCount + 1]; int count = 0, swiftCount = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (swift_n && strncmp(nm, "_$s", 3) == 0) {
			if (swiftCount < kSwiftCount + 1) swift[swiftCount] = nm;
			++swiftCount;
			continue;
		}
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	if (swiftCount != (swift_n ? kSwiftCount : 0)) { fprintf(stderr, "FAIL Swift export count=%d\n", swiftCount); return f + 1; }
	qsort(swift, (size_t)swiftCount, sizeof(swift[0]), cmp_strp);
	for (int i = 0; i < swiftCount; ++i)
		if (strcmp(swift[i], kSwiftNames[i]) != 0) { fprintf(stderr, "FAIL Swift exp[%d]=%s\n", i, swift[i]); ++f; }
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
	{"EDAccountECAccountTransformer", "NSValueTransformer"},
	{"EDCloudKitControl", "NSManagedObject"},
	{"EDConversationInfo", "NSManagedObject"},
	{"EDGroupedSender", "EMRepositoryObject"},
	{"EDGroupedSenderQueryHandler", "EDMessageRepositoryQueryHandler"},
	{"EDInMemoryThreadQueryHandler", "EDMessageRepositoryQueryHandler"},
	{"EDMessageQueryHandler", "EDMessageRepositoryQueryHandler"},
	{"EDPrecomputedThreadQueryHandler", "EDMessageRepositoryQueryHandler"},
	{"_EDLazyWrappedMessage", "_EDWrappedMessage"},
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
	// A managed object needs an entity; a plain init of one gives nil.
	if ([cls isSubclassOfClass:NSClassFromString(@"NSManagedObject")])
		return f + check_fwd_pipe((id)cls, NSSelectorFromString(@"edPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"edPipeClsIndSel"), 0, name) +
		       check_fwd_closed((id)cls, NSSelectorFromString(@"edClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"edClosedClsIndSel"), 0, name);
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"edPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"edPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"edPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"edPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"edClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"edClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"edClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"edClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

@interface MockEDProbe : NSObject { @public int *deallocFlag; }
@end
@implementation MockEDProbe
- (void)dealloc { if (deallocFlag) *deallocFlag = 1; [super dealloc]; }
@end

@interface MockEDListener : NSXPCListener {
@public
	int resumeCount;
	int *deallocFlag;
	NSXPCListenerEndpoint *mockEndpoint;
}
@end
@implementation MockEDListener
- (void)resume { __sync_fetch_and_add(&resumeCount, 1); }
- (NSXPCListenerEndpoint *)endpoint { return mockEndpoint; }
- (void)dealloc { if (deallocFlag) *deallocFlag = 1; [mockEndpoint release]; [super dealloc]; }
@end

__attribute__((noinline))
static void install_proxy_handler(EDSyncableSettings *settings, int *outCalls, id *outPayload)
{
	int tag = 77;
	[settings setProxyChangeHandler:^(NSDictionary *info) {
		if (tag == 77) { *outCalls += 1; *outPayload = info; }
	}];
}

__attribute__((noinline))
static void scrub_stack(void)
{
	volatile char pad[512];
	for (size_t i = 0; i < sizeof(pad); ++i) pad[i] = 0x5a;
}

static int check_daemon_compose_helpers(void)
{
	int f = 0;
	if (![EDServer instancesRespondToSelector:@selector(initWithDaemonInterfaceFactory:listener:)] ||
	    ![EDServer instancesRespondToSelector:@selector(serverXPCEndpoint)] ||
	    ![EDServer instancesRespondToSelector:@selector(start)] ||
	    ![EDSyncableSettings instancesRespondToSelector:@selector(setProxyChangeHandler:)] ||
	    ![EDSyncableSettings instancesRespondToSelector:@selector(beginSyncing)]) {
		fprintf(stderr, "FAIL EmailDaemon selectors missing\n"); return 1;
	}

	int factoryDead = 0, listenerDead = 0, resumed = 0, fieldsOk = 0;
	EDServer *srv = nil;
	NSXPCListenerEndpoint *mockEp = [[NSXPCListenerEndpoint alloc] init];
	@autoreleasepool {
		MockEDProbe *factory = [[MockEDProbe alloc] init];
		factory->deallocFlag = &factoryDead;
		MockEDListener *ml = [[MockEDListener alloc] init];
		ml->deallocFlag = &listenerDead;
		ml->mockEndpoint = [mockEp retain];
		srv = [[EDServer alloc] initWithDaemonInterfaceFactory:factory listener:ml];
		fieldsOk = (srv != nil && [srv daemonInterfaceFactory] == factory && [srv listener] == ml &&
		            [srv serverXPCEndpoint] == mockEp);
		dispatch_apply(8, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t idx) {
			(void)idx;
			@autoreleasepool { [srv start]; }
		});
		resumed = ml->resumeCount;
		[factory release];
		[ml release];
	}
	if (!fieldsOk || factoryDead || listenerDead || resumed != 1) {
		fprintf(stderr, "FAIL EDServer retain/endpoint/start\n"); ++f;
	}
	[srv release];
	if (!factoryDead || !listenerDead) { fprintf(stderr, "FAIL EDServer release\n"); ++f; }
	[mockEp release];

	NSXPCListener *anon = [NSXPCListener anonymousListener];
	EDServer *realSrv = [[EDServer alloc] initWithDaemonInterfaceFactory:nil listener:anon];
	NSXPCListenerEndpoint *realEp = [realSrv serverXPCEndpoint];
	[realSrv start];
	if (!realSrv || !realEp || ![realEp isKindOfClass:[NSXPCListenerEndpoint class]]) {
		fprintf(stderr, "FAIL EDServer real listener\n"); ++f;
	}
	[anon invalidate];
	[realSrv release];

	EDServer *badSrv = [[EDServer alloc] initWithDaemonInterfaceFactory:nil listener:(id)[NSNumber numberWithInt:1]];
	EDServer *bareSrv = [[EDServer alloc] init];
	[badSrv start];
	[bareSrv start];
	if (!badSrv || [badSrv daemonInterfaceFactory] != nil || [badSrv listener] != nil || [badSrv serverXPCEndpoint] != nil ||
	    !bareSrv || [bareSrv listener] != nil || [bareSrv serverXPCEndpoint] != nil) {
		fprintf(stderr, "FAIL EDServer bad/bare\n"); ++f;
	}

	EDSyncableSettings *settings = [[EDSyncableSettings alloc] init];
	int calls = 0;
	id payload = nil;
	install_proxy_handler(settings, &calls, &payload);
	scrub_stack();
	void (^blk)(NSDictionary *) = [settings proxyChangeHandler];
	NSDictionary *dict = [NSDictionary dictionaryWithObject:@"v" forKey:@"k"];
	if (blk) blk(dict);
	[settings beginSyncing];
	if (!blk || calls != 1 || payload != dict) { fprintf(stderr, "FAIL EDSyncableSettings handler\n"); ++f; }
	[settings setProxyChangeHandler:(id)[NSNumber numberWithInt:1]];
	if ([settings proxyChangeHandler] != nil) { fprintf(stderr, "FAIL EDSyncableSettings non-block number\n"); ++f; }
	install_proxy_handler(settings, &calls, &payload);
	[settings setProxyChangeHandler:(id)[[[NSObject alloc] init] autorelease]];
	if ([settings proxyChangeHandler] != nil) { fprintf(stderr, "FAIL EDSyncableSettings non-copying obj\n"); ++f; }
	install_proxy_handler(settings, &calls, &payload);
	[settings setProxyChangeHandler:nil];
	if ([settings proxyChangeHandler] != nil) { fprintf(stderr, "FAIL EDSyncableSettings clear\n"); ++f; }

	[settings release]; [bareSrv release]; [badSrv release];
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
		id made = [NSClassFromString(@"EDServer") alloc];
		if ([made performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil] != made || [made performSelector:NSSelectorFromString(@"initialDarlingTest")]) { fprintf(stderr, "FAIL unknown initializer\n"); ++f; }
		[made release];
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; swift_n && i < kSwiftCount; ++i) { // without the name: empty property descriptors share an address
			Dl_info di; const void *p = dlsym(h, kSwiftNames[i] + 1);
			if (!p || dladdr(p, &di) == 0 || di.dli_fbase != hdr) { fprintf(stderr, "FAIL owner %s\n", kSwiftNames[i]); ++f; }
		}
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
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
		f += check_daemon_compose_helpers();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL emaildaemon_test: %d\n", f); return 1; }
		printf("PASS: emaildaemon_test\n");
		return 0;
	}
}
