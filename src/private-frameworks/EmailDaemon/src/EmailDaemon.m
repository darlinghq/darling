/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailDaemon/EmailDaemon.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailDaemon.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void EmailDaemonForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EMAILDAEMON_FWD_CLASS(Cls) \
	EMAILDAEMON_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailDaemonForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailDaemonForwardInvocation(self, inv); } \
	@end

EMAILDAEMON_FWD_CLASS(DefaultEDRemindMeNotificationControllerAlarmDateProvider)
EMAILDAEMON_FWD_CLASS(ECWebContentObserver)
EMAILDAEMON_FWD_CLASS(EDAccountRepository)
EMAILDAEMON_FWD_CLASS(EDActivityPersistence)
EMAILDAEMON_FWD_CLASS(EDActivityRegistry)
EMAILDAEMON_FWD_CLASS(EDAddBrandIndicatorEvidenceTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddBrandIndicatorsTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddBusinessAddressesTableCategoryColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddBusinessColumnsUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddBusinessesSchemaUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddCategorizationStateUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddDisplayDateColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddDownloadStateToMessageGlobalDataUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddFollowUpJsonStringForModelEvaluationForSuggestionsColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddFrecencyAndServerMetadataUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddGeneratedSummaryUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddIndexingAnalyticsTablesUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddIsUrgentColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMailboxDatabaseIDColumnToMailboxActionsDataUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMailboxSyncInfoUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessageIDHeaderUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessagesBrandIndicatorColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessagesDeletedDateReceivedIndexUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessagesFollowUpColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessagesSearchableMessageColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddMessagesValidationStateUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddReadLaterTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddRebuildTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddRemoteContentLinksTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddRichLinkTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddSearchableDataDetectionResultsTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddSendLaterTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddSenderCategoryColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddSendersTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddThreadTablesUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAddUnsubscribeFlagsStep)
EMAILDAEMON_FWD_CLASS(EDAddiCloudCleanupColumnUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDAttachment)
EMAILDAEMON_FWD_CLASS(EDAttachmentFileWriter)
EMAILDAEMON_FWD_CLASS(EDAttachmentMetadata)
EMAILDAEMON_FWD_CLASS(EDAttachmentPersistence)
EMAILDAEMON_FWD_CLASS(EDAttachmentPersistenceManager)
EMAILDAEMON_FWD_CLASS(EDBIMIManager)
EMAILDAEMON_FWD_CLASS(EDBatchingMessageQueryIterator)
EMAILDAEMON_FWD_CLASS(EDBiomeBlackPearlLogger)
EMAILDAEMON_FWD_CLASS(EDBiomeInteractionEventLog)
EMAILDAEMON_FWD_CLASS(EDBusinessChatServicesBusinessesGrouping)
EMAILDAEMON_FWD_CLASS(EDBusinessCloudStorage)
EMAILDAEMON_FWD_CLASS(EDBusinessCommonPrefixGroupingUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDBusinessConnectMetadataProvider)
EMAILDAEMON_FWD_CLASS(EDBusinessPersistence)
EMAILDAEMON_FWD_CLASS(EDCachingMailboxPredictor)
EMAILDAEMON_FWD_CLASS(EDCategorizationProgress)
EMAILDAEMON_FWD_CLASS(EDCategorizationSyncManager)
EMAILDAEMON_FWD_CLASS(EDCategoryCoreAnalyticsLogger)
EMAILDAEMON_FWD_CLASS(EDCategoryMigrator)
EMAILDAEMON_FWD_CLASS(EDCategoryPersistence)
EMAILDAEMON_FWD_CLASS(EDCategoryPowerLog)
EMAILDAEMON_FWD_CLASS(EDCategorySubsystem)
EMAILDAEMON_FWD_CLASS(EDAccountECAccountTransformer)

#undef EMAILDAEMON_FWD_CLASS
