/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailDaemon/EmailDaemon.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailDaemon.m must be compiled with MRC (-fno-objc-arc)"
#endif

EMAILDAEMON_EXPORT NSString * const EDClientExtensionRequestedReloadNotification = @"EDClientExtensionAvailabilityDidChange";
EMAILDAEMON_EXPORT NSString * const EDClientStateForegroundStateDidChangeKeyIsForeground = @"EDClientStateForegroundStateDidChangeKeyIsForeground";
EMAILDAEMON_EXPORT NSString * const EDClientStateForegroundStateDidChangeKeyIsScheduled = @"EDClientStateForegroundStateDidChangeKeyIsScheduled";
EMAILDAEMON_EXPORT NSString * const EDClientStateForegroundStateDidChangeNotification = @"EDClientStateForegroundStateDidChange";
EMAILDAEMON_EXPORT NSString * const EDClientStateForegroundStateVisibleMailboxesDidChangeNotification = @"EDClientStateForegroundStateVisibleMailboxesDidChange";
EMAILDAEMON_EXPORT NSString * const EDClientStateIsRunningTestsKey = @"isRunningTests";
EMAILDAEMON_EXPORT NSString * const EDClientStateVisibleMailboxObjectIDsKey = @"visibleMailboxObjectIDs";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsChanged = @"EDConversationFlagsChanged";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsChangedConversationIDKey = @"EDConversationFlagsChangedConversationIDKey";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsChangesKey = @"EDConversationFlagsChangesKey";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsKey = @"EDConversationFlagsKey";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsOldFlags = @"EDConversationFlagsOldFlags";
EMAILDAEMON_EXPORT NSString * const EDConversationFlagsReason = @"EDConversationFlagsReason";
EMAILDAEMON_EXPORT NSString * const EDConversationRemoteCloudKitStoragePushNotificationName = @"EDConversationRemoteCloudKitStoragePushNotificationName";
EMAILDAEMON_EXPORT NSString * const EDCoreAnalyticAccountMapperFile = @"CAAccountMapper.plist";
EMAILDAEMON_EXPORT NSString * const EDDDResultCategoryAddress = @"address";
EMAILDAEMON_EXPORT NSString * const EDDDResultCategoryCalendarEvent = @"calendarEvent";
EMAILDAEMON_EXPORT NSString * const EDDDResultCategoryLink = @"link";
EMAILDAEMON_EXPORT NSString * const EDDDResultCategoryMisc = @"misc";
EMAILDAEMON_EXPORT NSString * const EDDDResultCategoryPhoneNumber = @"phoneNumber";
EMAILDAEMON_EXPORT NSString * const EDIconApplicationBundleIdentifierKey = @"ISIconApplicationBundleIdentifier";
EMAILDAEMON_EXPORT NSString * const EDIconConfigurationKey = @"IconConfiguration";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyDuration = @"duration";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyFeatures = @"features";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyModelIdentifier = @"model";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyModelVersion = @"version";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyScore = @"score";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyScrolledToEnd = @"scrolled_to_end";
EMAILDAEMON_EXPORT NSString * const EDInteractionEventLogDataKeyValue = @"value";
EMAILDAEMON_EXPORT NSString * const EDMOneTimeCodeDeleteVerificationCodesDomain = @"com.apple.onetimepasscodes";
EMAILDAEMON_EXPORT NSString * const EDMailSpotlightIndexErrorDomain = @"EDMailSpotlightIndexErrorDomain";
EMAILDAEMON_EXPORT NSString * const EDMessageActionHandlerProvidersChangedNotification = @"EDMessageActionHandlerProvidersChanged";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathBody = @"body";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathCategorizationState = @"category.state";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathConversationMute = @"conversationNotificationLevel.isMute";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathConversationNotify = @"conversationNotificationLevel.isNotify";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathLabels = @"labels";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathListIDHash = @"listIDHash";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathMailboxObjectIDs = @"mailboxObjectIDs.url.absoluteString";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathMessageID = @"messageID";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathMessageIDHeader = @"messageIDHeader";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathModelCategory = @"category.modelCategory";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathModelHighImpact = @"category.modelHighImpact";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathModelVersion = @"category.modelVersion";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRecipientCcAddress = @"ccList.emailAddressValue.simpleAddress";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRecipientCcDisplayName = @"ccList.emailAddressValue.displayName";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRecipientToAddress = @"toList.emailAddressValue.simpleAddress";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRecipientToDisplayName = @"toList.emailAddressValue.displayName";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRecipients = @"recipients";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathRowID = @"rowid";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSenderAddress = @"senderAddress.emailAddressValue.simpleAddress";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSenderCategory = @"category.senderCategory";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSenderDisplayName = @"senderAddress.emailAddressValue.displayName";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSpotlight = @"Spotlight";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSpotlightAnyRecipient = @"AnyRecipient";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSpotlightSender = @"From";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSpotlightSubject = @"Subject";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathSubject = @"subject.subjectString";
EMAILDAEMON_EXPORT NSString * const EDMessageListItemPredicatesKeyPathValidationState = @"validation.state";
EMAILDAEMON_EXPORT NSString * const EDNotificationDidSyncMailbox = @"EDNotificationDidSyncMailbox";
EMAILDAEMON_EXPORT NSString * const EDNotificationKeyMailbox = @"EDNotificationKeyMailbox";
EMAILDAEMON_EXPORT NSString * const EDNotificationWillSyncMailbox = @"EDNotificationWillSyncMailbox";
EMAILDAEMON_EXPORT NSString * const EDOneTimeCodeDeleteVerificationCodesKey = @"DeleteVerificationCodes";
EMAILDAEMON_EXPORT NSString * const EDOneTimeCodeDeleteVerificationCodesOnboardingVersionKey = @"DeleteVerificationCodesOnboardingVersion";
EMAILDAEMON_EXPORT NSString * const EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification = @"EDOneTimeCodeOnboardingAlertUserSelectedDisableNotification";
EMAILDAEMON_EXPORT NSString * const EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification = @"EDOneTimeCodeOnboardingAlertUserSelectedEnableNotification";
EMAILDAEMON_EXPORT NSString * const EDPasswordSettingDomain = @"com.apple.Passwords-Settings.extension";
EMAILDAEMON_EXPORT NSString * const EDPersistedMessagePropertyAuthenticationState = @"AuthenticationState";
EMAILDAEMON_EXPORT NSString * const EDPersistedMessagePropertyBrandIndicatorLocation = @"BrandIndicatorLocation";
EMAILDAEMON_EXPORT NSString * const EDPersistedMessagePropertyGeneratedSummary = @"GeneratedSummary";
EMAILDAEMON_EXPORT NSString * const EDPropertyMapperLookupKeySelectIndex = @"EDPropertyMapperLookupKeySelectIndex";
EMAILDAEMON_EXPORT NSString * const EDReadLaterCloudStorageDictionaryKeyDate = @"date";
EMAILDAEMON_EXPORT NSString * const EDReadLaterCloudStorageDictionaryKeyDisplayDate = @"display-date";
EMAILDAEMON_EXPORT NSString * const EDReadLaterCloudStorageDictionaryKeyMessageID = @"message-id";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexAttachmentIsOrderFile = @"EDSearchableIndexAttachmentIsOrderFile";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDefaultsKeyLastKnownReindexReasons = @"LastKnownReindexReasons";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDefaultsKeyLocalIndexSnapshots = @"InternalIndexingDiagnostics";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDefaultsKeyRemoteIndexSnapsnots = @"InternalRemoteIndexingDiagnostics";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDiagnosticsSnapshotKeyDate = @"Date";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDiagnosticsSnapshotKeyIndexableMessages = @"IndexableMessages";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDiagnosticsSnapshotKeyMessagesIndexed = @"MessagesIndexed";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDiagnosticsSnapshotKeyMessagesToRedonate = @"MessagesToRedonate";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexDiagnosticsSnapshotKeyTurboMode = @"Turbo";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexItemEncryptedAttributeName = @"Encrypted";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexQueryTransformerThreadDictionaryKeySnippetHints = @"EDSearchableIndexQueryTransformer.snippetHints";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexSchedulerActivityTypeBudgeted = @"budgeted";
EMAILDAEMON_EXPORT NSString * const EDSearchableIndexSchedulerActivityTypeMaintenance = @"maintenance";
EMAILDAEMON_EXPORT NSString * const EDSyncableSettingsKeyTrackingProtection = @"tp";
EMAILDAEMON_EXPORT NSString * const EDSyncableSettingsMapKeyCloudKey = @"cloudKey";
EMAILDAEMON_EXPORT NSString * const EDSyncableSettingsMapKeyCustomMergeBlock = @"customMergeBlock";
EMAILDAEMON_EXPORT NSString * const EDSyncableSettingsMapKeyMergeType = @"mergeType";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyDateAscending = @"DateAscending";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyDateDescending = @"DateDescending";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyDisplayDateAscending = @"DisplayDateAscending";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyDisplayDateDescending = @"DisplayDateDescending";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyInvalid = @"Invalid";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyIsUrgentAscending = @"UrgentAscending";
EMAILDAEMON_EXPORT NSString * const EDThreadSortKeyIsUrgentDescending = @"UrgentDescending";
EMAILDAEMON_EXPORT NSString * const EDUserDefaultUserNotificationMailboxCutoffs = @"UserNotificationMailboxCutoffs";
EMAILDAEMON_EXPORT NSString * const EMPersistenceConversationFlagChangeKeyIsMuted = @"MessageConversationIsMuted";
EMAILDAEMON_EXPORT NSString * const EMPersistenceConversationFlagChangeKeyIsVIP = @"MessageConversationIsVIP";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlDeploymentID = @"BlackPearlExperimentDeploymentID";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlExperimentID = @"BlackPearlExperimentID";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlFinalRuleVersion = @"BlackPearlFinalRuleVersion";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlModelVersion = @"BlackPearlModelVersion";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlRolloutDeploymentID = @"BlackPearlRolloutDeploymentID";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlRolloutFactorPackID = @"BlackPearlRolloutFactorPackID";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlRolloutID = @"BlackPearlRolloutID";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlSenderModelVersion = @"BlackPearlSenderModelVersion";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlTSModelVersion = @"BlackPearlTSModelVersion";
EMAILDAEMON_EXPORT NSString * const EMUserDefaultBlackPearlTreatmentID = @"BlackPearlExperimentTreatmentID";
EMAILDAEMON_EXPORT NSString * const LibraryMessageRichLinkDataBecameAvailableNotification = @"LibraryMessageRichLinkDataBecameAvailableNotification";
EMAILDAEMON_EXPORT NSString * const experimentDeploymentIDKeyName = @"experimentDeploymentID";
EMAILDAEMON_EXPORT NSString * const experimentIDKeyName = @"experimentID";
EMAILDAEMON_EXPORT NSString * const experimentTreatmentIDKeyName = @"experimentTreatmentID";
EMAILDAEMON_EXPORT NSString * const finalRuleVersionKeyName = @"finalRuleVersion";
EMAILDAEMON_EXPORT NSString * const kAccountId = @"accountId";
EMAILDAEMON_EXPORT NSString * const kAppLastForegroundedTimestamp = @"lastForegroundedTimestamp";
EMAILDAEMON_EXPORT NSString * const kAppTimestampScheduledHour = @"scheduledHour";
EMAILDAEMON_EXPORT NSString * const kBiomeETLToCABackgroundTaskIdentifier = @"com.apple.mail.blackpearl.biome.etl.coreanalytics";
EMAILDAEMON_EXPORT NSString * const kBlackPearlBreakthroughVersion = @"blackPearlBreakthroughVersion";
EMAILDAEMON_EXPORT NSString * const kBlackPearlCategorizationVersion = @"blackPearlCategorizationVersion";
EMAILDAEMON_EXPORT NSString * const kBlackPearlFinalRuleVersion = @"blackPearlFinalRuleVersion";
EMAILDAEMON_EXPORT NSString * const kBlackPearlModelVersion = @"blackPearlModelVersion";
EMAILDAEMON_EXPORT NSString * const kBlackPearlSenderModelVersion = @"blackPearlSenderModelVersion";
EMAILDAEMON_EXPORT NSString * const kColumnNameAddress = @"address";
EMAILDAEMON_EXPORT NSString * const kColumnNameBrandID = @"brand_id";
EMAILDAEMON_EXPORT NSString * const kColumnNameBusiness = @"business";
EMAILDAEMON_EXPORT NSString * const kColumnNameBusinessAddressCategory = @"category";
EMAILDAEMON_EXPORT NSString * const kColumnNameCategory = @"category";
EMAILDAEMON_EXPORT NSString * const kColumnNameDisplayName = @"address_comment";
EMAILDAEMON_EXPORT NSString * const kColumnNameDomain = @"domain";
EMAILDAEMON_EXPORT NSString * const kColumnNameLastBCSSync = @"last_bcs_sync";
EMAILDAEMON_EXPORT NSString * const kColumnNameLastModified = @"last_modified";
EMAILDAEMON_EXPORT NSString * const kColumnNameLocalizedBrandName = @"localized_brand_name";
EMAILDAEMON_EXPORT NSString * const kCoreAnalyticsBackgroundTaskIdentifier = @"com.apple.mail.blackpearl.analytics";
EMAILDAEMON_EXPORT NSString * const kCurrCategoryView = @"currCategoryView";
EMAILDAEMON_EXPORT NSString * const kEDSearchableIndexOutboxIdentifier = @"mailbox.outbox";
EMAILDAEMON_EXPORT NSString * const kEDSearchableIndexTransportIdentifier = @"com.apple.mail";
EMAILDAEMON_EXPORT NSString * const kElapsedTimeSinceEmailReceived = @"elapsedTimeSinceEmailReceived";
EMAILDAEMON_EXPORT NSString * const kEventNameAppOpen = @"com.apple.mail.categorization.mailapp.open";
EMAILDAEMON_EXPORT NSString * const kEventNameCategorization = @"com.apple.mail.categorization.receive";
EMAILDAEMON_EXPORT NSString * const kEventNameMessageGrain = @"com.apple.mail.categorization.message.sampled";
EMAILDAEMON_EXPORT NSString * const kEventNameRead = @"com.apple.mail.categorization.read";
EMAILDAEMON_EXPORT NSString * const kEventNameRecategorization = @"com.apple.mail.categorization.recategorize";
EMAILDAEMON_EXPORT NSString * const kHasIcloudAccountEnabled = @"hasIcloudAccountEnabled";
EMAILDAEMON_EXPORT NSString * const kIsAllInboxesBlackPearlEnabled = @"isAllInboxesBlackPearlEnabled";
EMAILDAEMON_EXPORT NSString * const kIsBreakthrough = @"isBreakthrough";
EMAILDAEMON_EXPORT NSString * const kIsHistorical = @"isHistorical";
EMAILDAEMON_EXPORT NSString * const kIsMailAccountBlackPearlEnabled = @"isMailAccountBlackPearlEnabled";
EMAILDAEMON_EXPORT NSString * const kIsMailAccountPersonalAccount = @"isMailAccountPersonalAccount";
EMAILDAEMON_EXPORT NSString * const kIsRead = @"isRead";
EMAILDAEMON_EXPORT NSString * const kIsThread = @"isThread";
EMAILDAEMON_EXPORT NSString * const kLanguage = @"language";
EMAILDAEMON_EXPORT NSString * const kMCCCategoryIsNonPersonalAccountKey = @"kMCCCategoryIsNonPersonalAccountKey";
EMAILDAEMON_EXPORT NSString * const kMessageId = @"messageId";
EMAILDAEMON_EXPORT NSString * const kMetadataPrimaryKey = @"metadataPrimaryKey";
EMAILDAEMON_EXPORT NSString * const kPredictedCategory = @"predictedCategory";
EMAILDAEMON_EXPORT NSString * const kPredictedSubcategory = @"predictedSubcategory";
EMAILDAEMON_EXPORT NSString * const kPrevCategoryView = @"prevCategoryView";
EMAILDAEMON_EXPORT NSString * const kReasonCode = @"reasonCodes";
EMAILDAEMON_EXPORT NSString * const kRecategorizationBy = @"recategorizationBy";
EMAILDAEMON_EXPORT NSString * const kRecategorizationByMessage = @"UserOnEmail";
EMAILDAEMON_EXPORT NSString * const kRecategorizationBySender = @"MailRuleOnSenderEmailID";
EMAILDAEMON_EXPORT NSString * const kRecategorizationMailboxBlackPearl = @"BlackPearlMailbox";
EMAILDAEMON_EXPORT NSString * const kRecategorizationMailboxInbox = @"Inbox";
EMAILDAEMON_EXPORT NSString * const kRecategorizationMailboxJunk = @"Junk";
EMAILDAEMON_EXPORT NSString * const kRecategorizationMailboxOther = @"Other";
EMAILDAEMON_EXPORT NSString * const kRecategorizationMailboxTrash = @"Trash";
EMAILDAEMON_EXPORT NSString * const kReceiveTimestamp = @"receivedTimestamp";
EMAILDAEMON_EXPORT NSString * const kReceivingAccountDomain = @"receivingAccountDomain";
EMAILDAEMON_EXPORT NSString * const kSearchableIndexItemAddressesAttributeKey = @"com_apple_mail_addresses";
EMAILDAEMON_EXPORT NSString * const kSearchableIndexItemLinksAttributeKey = @"com_apple_mail_links";
EMAILDAEMON_EXPORT NSString * const kSenderDomain = @"senderDomain";
EMAILDAEMON_EXPORT NSString * const kSenderId = @"senderId";
EMAILDAEMON_EXPORT NSString * const kTableNameBusinessAddresses = @"business_addresses";
EMAILDAEMON_EXPORT NSString * const kTableNameBusinessCategories = @"business_categories";
EMAILDAEMON_EXPORT NSString * const kTableNameBusinesses = @"businesses";
EMAILDAEMON_EXPORT NSString * const kTrialExperimentDeploymentID = @"trialExperimentDeploymentIdentifier";
EMAILDAEMON_EXPORT NSString * const kTrialExperimentID = @"trialExperimentIdentifier";
EMAILDAEMON_EXPORT NSString * const kTrialExperimentTreatmentID = @"trialExperimentTreatmentIdentifier";
EMAILDAEMON_EXPORT NSString * const kTrialRolloutDeploymentID = @"trialRolloutDeploymentIdentifier";
EMAILDAEMON_EXPORT NSString * const kTrialRolloutFactorPackId = @"trialRolloutFactorPackIdentifier";
EMAILDAEMON_EXPORT NSString * const kTrialRolloutID = @"trialRolloutIdentifier";
EMAILDAEMON_EXPORT NSString * const kUnhashedGlobalMessageID = @"unhashedGlobalMessageIDs";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainAol = @"Aol";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainApple = @"Apple";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainExchange = @"Exchange";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainGoogle = @"Google";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainOther = @"Other";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainOutlook = @"Outlook";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainYahoo = @"Yahoo";
EMAILDAEMON_EXPORT NSString * const kUserEmailDomainiCloud = @"iCloud";
EMAILDAEMON_EXPORT NSString * const modelScoreKeyName = @"score";
EMAILDAEMON_EXPORT NSString * const modelVersionKeyName = @"modelVersion";
EMAILDAEMON_EXPORT NSString * const reasonCodesKeyName = @"reasonCodes";
EMAILDAEMON_EXPORT NSString * const rolloutDeploymentIDKeyName = @"rolloutDeploymentID";
EMAILDAEMON_EXPORT NSString * const rolloutFactorPackIDKeyName = @"rolloutFactorPackID";
EMAILDAEMON_EXPORT NSString * const rolloutIDKeyName = @"rolloutID";
EMAILDAEMON_EXPORT NSString * const senderModelScoreKeyName = @"senderScore";
EMAILDAEMON_EXPORT NSString * const senderModelVersionKeyName = @"senderModelVersion";
EMAILDAEMON_EXPORT NSString * const tsModelScoreKeyName = @"tsScore";
EMAILDAEMON_EXPORT NSString * const tsModelVersionKeyName = @"tsModelVersion";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define EMAILDAEMON_STUB_FN(fn) EMAILDAEMON_EXPORT void *fn(void) { return NULL; }
EMAILDAEMON_STUB_FN(EDAttachmentsLog)
EMAILDAEMON_STUB_FN(EDCategoryPowerLogDidCreateInstance)
EMAILDAEMON_STUB_FN(EDDescriptionForConversationFlags)
EMAILDAEMON_STUB_FN(EDIndexableItemCompare)
EMAILDAEMON_STUB_FN(EDLibraryLog)
EMAILDAEMON_STUB_FN(EDRemindMeLog)
EMAILDAEMON_STUB_FN(EDSenderLog)
EMAILDAEMON_STUB_FN(EDUserNotificationCenterLog)
EMAILDAEMON_STUB_FN(_ef_log_EDAddBrandIndicatorEvidenceTableUpgradeStep)
EMAILDAEMON_STUB_FN(_ef_log_EDBIMIManager)
EMAILDAEMON_STUB_FN(_ef_log_EDBusinessCloudStorage)
EMAILDAEMON_STUB_FN(_ef_log_EDDataDetectionPersistence)
EMAILDAEMON_STUB_FN(_ef_log_EDGroupedSenderQueryHandler)
EMAILDAEMON_STUB_FN(_ef_log_EDMailDropMetadataGenerator)
EMAILDAEMON_STUB_FN(_ef_log_EDMailboxProvider)
EMAILDAEMON_STUB_FN(_ef_log_EDMarkCertificateVerifier)
EMAILDAEMON_STUB_FN(_ef_log_EDMessageAuthenticator)
EMAILDAEMON_STUB_FN(_ef_log_EDPersistenceDatabaseConnectionPool)
EMAILDAEMON_STUB_FN(_ef_log_EDPopulateSendersTableMigrationStep)
EMAILDAEMON_STUB_FN(_ef_log_EDRemoteContentCacheConfiguration)
EMAILDAEMON_STUB_FN(_ef_log_EDRemoteContentManager)
EMAILDAEMON_STUB_FN(_ef_log_EDRemoteContentPersistence)
EMAILDAEMON_STUB_FN(_ef_log_EDRichLinkPersistence)
EMAILDAEMON_STUB_FN(_ef_log_EDSpotlightDaemonClient)
EMAILDAEMON_STUB_FN(_ef_log_EDSyncableSettings)
EMAILDAEMON_STUB_FN(_ef_log_EDWebContentParser)
EMAILDAEMON_STUB_FN(_expandForComparisonPredicate)
EMAILDAEMON_STUB_FN(_expandForCompoundPredicate)
EMAILDAEMON_STUB_FN(_expandPredicate)
EMAILDAEMON_STUB_FN(_groupMessagesBySender)
EMAILDAEMON_STUB_FN(fuzzedCountForCount)
EMAILDAEMON_STUB_FN(fuzzedIntervalForInterval)
#undef EMAILDAEMON_STUB_FN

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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		EmailDaemonForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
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
EMAILDAEMON_FWD_CLASS(EDCleanModelResultColumnsUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDClientResumer)
EMAILDAEMON_FWD_CLASS(EDClientState)
EMAILDAEMON_FWD_CLASS(EDCloudMirroringPersistentStore)
EMAILDAEMON_FWD_CLASS(EDConcreteLocalSearchProvider)
EMAILDAEMON_FWD_CLASS(EDConversationDailyCloudExportActivityManager)
EMAILDAEMON_FWD_CLASS(EDConversationDailyiCloudExporter)
EMAILDAEMON_FWD_CLASS(EDConversationMultipleRemoteStorage)
EMAILDAEMON_FWD_CLASS(EDConversationPersistence)
EMAILDAEMON_FWD_CLASS(EDConversationPruningActivityManager)
EMAILDAEMON_FWD_CLASS(EDConversationRemoteCloudKitStorage)
EMAILDAEMON_FWD_CLASS(EDConversationRemoteKVSStorage)
EMAILDAEMON_FWD_CLASS(EDCoreAnalyticAccountMapper)
EMAILDAEMON_FWD_CLASS(EDCoreAnalyticAccountMapperService)
EMAILDAEMON_FWD_CLASS(EDCoreAnalyticsBiomeInteractionEventLog)
EMAILDAEMON_FWD_CLASS(EDDaemonInterfaceFactory)
EMAILDAEMON_FWD_CLASS(EDDataDetectionPersistence)
EMAILDAEMON_FWD_CLASS(EDDataDetectionUtilities)
EMAILDAEMON_FWD_CLASS(EDDefaultSendLaterUpdateControllerAlarmDateProvider)
EMAILDAEMON_FWD_CLASS(EDDiagnosticInfoGatherer)
EMAILDAEMON_FWD_CLASS(EDDisplayNameGroupingTrie)
EMAILDAEMON_FWD_CLASS(EDDropMessagesReadIndexUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDEnqueuedDonation)
EMAILDAEMON_FWD_CLASS(EDExistingMessageWithMessageIDHeader)
EMAILDAEMON_FWD_CLASS(EDFetchController)
EMAILDAEMON_FWD_CLASS(EDForceRecategorizationUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDFoundationModelContextGenerator)
EMAILDAEMON_FWD_CLASS(EDGmailLabelPersistence)
EMAILDAEMON_FWD_CLASS(EDHeuristicsMailboxPredictor)
EMAILDAEMON_FWD_CLASS(EDIMAPTimeToDownloadAnalytics)
EMAILDAEMON_FWD_CLASS(EDInMemoryThread)
EMAILDAEMON_FWD_CLASS(EDInMemoryThreadCollection)
EMAILDAEMON_FWD_CLASS(EDIndexedAttachment)
EMAILDAEMON_FWD_CLASS(EDIndexedItems)
EMAILDAEMON_FWD_CLASS(EDIndexedMessage)
EMAILDAEMON_FWD_CLASS(EDIndexedRichLink)
EMAILDAEMON_FWD_CLASS(EDIndexingDiagnosticsGatherer)
EMAILDAEMON_FWD_CLASS(EDInteractionEvent)
EMAILDAEMON_FWD_CLASS(EDInteractionEventLogLegacyPersistentBitsProvider)
EMAILDAEMON_FWD_CLASS(EDInteractionEventLogMultiplexer)
EMAILDAEMON_FWD_CLASS(EDInteractionEventLogPersistence)
EMAILDAEMON_FWD_CLASS(EDInteractionEventLogSaltProvider)
EMAILDAEMON_FWD_CLASS(EDInteractionLogger)
EMAILDAEMON_FWD_CLASS(EDLexicon)
EMAILDAEMON_FWD_CLASS(EDListUnsubscribeHandler)
EMAILDAEMON_FWD_CLASS(EDLocalActionPersistence)
EMAILDAEMON_FWD_CLASS(EDLocalSearchInfoCollector)
EMAILDAEMON_FWD_CLASS(EDLocalizableStrings)
EMAILDAEMON_FWD_CLASS(EDMailAnalyticsCollector)
EMAILDAEMON_FWD_CLASS(EDMailDropMetadataGenerator)
EMAILDAEMON_FWD_CLASS(EDMailDropWebViewScriptHandler)
EMAILDAEMON_FWD_CLASS(EDMailboxAction)
EMAILDAEMON_FWD_CLASS(EDMailboxActionPersistence)
EMAILDAEMON_FWD_CLASS(EDMailboxPersistence)
EMAILDAEMON_FWD_CLASS(EDMailboxPersistenceStatistics)
EMAILDAEMON_FWD_CLASS(EDMailboxPredictionController)
EMAILDAEMON_FWD_CLASS(EDMailboxProvider)
EMAILDAEMON_FWD_CLASS(EDMailboxRepository)
EMAILDAEMON_FWD_CLASS(EDMarkCertificateVerifier)
EMAILDAEMON_FWD_CLASS(EDMessageActionHandler)
EMAILDAEMON_FWD_CLASS(EDMessageActionProvider)
EMAILDAEMON_FWD_CLASS(EDMessageAttachmentMetadata)
EMAILDAEMON_FWD_CLASS(EDMessageAuthenticationAndCategoryMigrator)
EMAILDAEMON_FWD_CLASS(EDMessageAuthenticationStateMigrator)
EMAILDAEMON_FWD_CLASS(EDMessageAuthenticator)
EMAILDAEMON_FWD_CLASS(EDMessageCategorizationResult)
EMAILDAEMON_FWD_CLASS(EDMessageCategorizationResultMetadata)
EMAILDAEMON_FWD_CLASS(EDMessageCategorizer)
EMAILDAEMON_FWD_CLASS(EDMessageChangeManager)
EMAILDAEMON_FWD_CLASS(EDMessageCountQueryHandler)
EMAILDAEMON_FWD_CLASS(EDMessageDataLayoutManager)
EMAILDAEMON_FWD_CLASS(EDMessageDecoder)
EMAILDAEMON_FWD_CLASS(EDMessageGlobalDataBlackPearlUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDMessageListItemPredicates)
EMAILDAEMON_FWD_CLASS(EDMessagePersistence)
EMAILDAEMON_FWD_CLASS(EDMessagePersistenceStatistics)
EMAILDAEMON_FWD_CLASS(EDMessageQueryEvaluator)
EMAILDAEMON_FWD_CLASS(EDMessageQueryHelper)
EMAILDAEMON_FWD_CLASS(EDMessageQueryParser)
EMAILDAEMON_FWD_CLASS(EDMessageQueryTransformer)
EMAILDAEMON_FWD_CLASS(EDMessageRepository)
EMAILDAEMON_FWD_CLASS(EDMessageRepositoryQueryHandler)
EMAILDAEMON_FWD_CLASS(EDMessageSearchInfo)
EMAILDAEMON_FWD_CLASS(EDMessageTransformer)
EMAILDAEMON_FWD_CLASS(EDMigrateBlockedSenderEnabledToBlockedSenderActionEnumUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDMigrateCategoryTypeUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDMigrateServerMetadataFromPListUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDMigrateUserDefaultsUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDNonAcceptingServer)
EMAILDAEMON_FWD_CLASS(EDOTCKeywords)
EMAILDAEMON_FWD_CLASS(EDOutgoingMessageRepository)
EMAILDAEMON_FWD_CLASS(EDOverrideRuleRecord)
EMAILDAEMON_FWD_CLASS(EDPersistedAttachmentID)
EMAILDAEMON_FWD_CLASS(EDPersistedBIMIInfo)
EMAILDAEMON_FWD_CLASS(EDPersistedMessageID)
EMAILDAEMON_FWD_CLASS(EDPersistedRichLinkID)
EMAILDAEMON_FWD_CLASS(EDPersistence)
EMAILDAEMON_FWD_CLASS(EDPersistenceAssociationPlaceholder)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabase)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseConnection)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseConnectionPool)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseGenerationWindow)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseJournal)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseJournalManager)
EMAILDAEMON_FWD_CLASS(EDPersistenceDatabaseSchema)
EMAILDAEMON_FWD_CLASS(EDPersistenceForeignKeyPlaceholder)
EMAILDAEMON_FWD_CLASS(EDPersistenceHookRegistry)
EMAILDAEMON_FWD_CLASS(EDPersonaPersistenceLayoutManager)
EMAILDAEMON_FWD_CLASS(EDPopulateSendersTableMigrationStep)
EMAILDAEMON_FWD_CLASS(EDPreviouslyDownloadedMessageData)
EMAILDAEMON_FWD_CLASS(EDProtectedDatabasePersistence)
EMAILDAEMON_FWD_CLASS(EDQueryCreator)
EMAILDAEMON_FWD_CLASS(EDReadLaterCloudStorage)
EMAILDAEMON_FWD_CLASS(EDReadLaterCloudStorageChangeElement)
EMAILDAEMON_FWD_CLASS(EDReadLaterPersistence)
EMAILDAEMON_FWD_CLASS(EDRemindMeNotificationController)
EMAILDAEMON_FWD_CLASS(EDRemoteClient)
EMAILDAEMON_FWD_CLASS(EDRemoteClientResumer)
EMAILDAEMON_FWD_CLASS(EDRemoteContentCacheConfiguration)
EMAILDAEMON_FWD_CLASS(EDRemoteContentManager)
EMAILDAEMON_FWD_CLASS(EDRemoteContentPersistence)
EMAILDAEMON_FWD_CLASS(EDRemoveReadAndSendLaterTables)
EMAILDAEMON_FWD_CLASS(EDRemoveUnusedSchemaTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDRenameThreadsTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDRichLinkData)
EMAILDAEMON_FWD_CLASS(EDRichLinkPersistence)
EMAILDAEMON_FWD_CLASS(EDSMIMEAnalyticsCollector)
EMAILDAEMON_FWD_CLASS(EDSQLQueryLogger)
EMAILDAEMON_FWD_CLASS(EDSQLQueryStatistics)
EMAILDAEMON_FWD_CLASS(EDSearchProvider)
EMAILDAEMON_FWD_CLASS(EDSearchableAttachment)
EMAILDAEMON_FWD_CLASS(EDSearchableIndex)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexAnalyticsPersistence)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexAttachmentItem)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexAttachmentItemMetadatum)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexDiagnosticsController)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexDiagnosticsSnapshot)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexExpressionGenerator)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexItem)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexManager)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexPendingItem)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexPersistence)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexPersistenceAttachmentDatum)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexPersistenceRichLinkDatum)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexQueryTransformer)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexRichLinkItem)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexRichLinkItemMetadatum)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexScheduler)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexSchedulerState)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexState)
EMAILDAEMON_FWD_CLASS(EDSearchableIndexUpdates)
EMAILDAEMON_FWD_CLASS(EDSearchableMessage)
EMAILDAEMON_FWD_CLASS(EDSearchableMessageAttachments)
EMAILDAEMON_FWD_CLASS(EDSearchableMessageAuthenticationState)
EMAILDAEMON_FWD_CLASS(EDSearchableMessageCategoryUpdate)
EMAILDAEMON_FWD_CLASS(EDSearchableMessageFlags)
EMAILDAEMON_FWD_CLASS(EDSearchableMessageUpdate)
EMAILDAEMON_FWD_CLASS(EDSearchableMessagesIndexReindexTypeUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDSearchableRichLink)
EMAILDAEMON_FWD_CLASS(EDSectionQueryItemHelper)
EMAILDAEMON_FWD_CLASS(EDSelectedDecoder)
EMAILDAEMON_FWD_CLASS(EDSendLaterUpdateController)
EMAILDAEMON_FWD_CLASS(EDSenderPersistence)
EMAILDAEMON_FWD_CLASS(EDSenderRepository)
EMAILDAEMON_FWD_CLASS(EDServer)
EMAILDAEMON_FWD_CLASS(EDServerMessagePersistence)
EMAILDAEMON_FWD_CLASS(EDServerMessagePersistenceFactory)
EMAILDAEMON_FWD_CLASS(EDSkyAddMessageAttachmentsAndMigrateAttachmentsTableUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDSortableThreadProxy)
EMAILDAEMON_FWD_CLASS(EDSortableThreadProxyAdditionalProperties)
EMAILDAEMON_FWD_CLASS(EDSpotlightDaemonClient)
EMAILDAEMON_FWD_CLASS(EDSubjectTokenizer)
EMAILDAEMON_FWD_CLASS(EDSynapseAttributes)
EMAILDAEMON_FWD_CLASS(EDSyncableSettings)
EMAILDAEMON_FWD_CLASS(EDTableMetadataPersistence)
EMAILDAEMON_FWD_CLASS(EDTaskScheduler)
EMAILDAEMON_FWD_CLASS(EDThreadMigrator)
EMAILDAEMON_FWD_CLASS(EDThreadMigratorManager)
EMAILDAEMON_FWD_CLASS(EDThreadPersistence)
EMAILDAEMON_FWD_CLASS(EDThreadQueryHandler)
EMAILDAEMON_FWD_CLASS(EDThreadScopeManager)
EMAILDAEMON_FWD_CLASS(EDTransactionService)
EMAILDAEMON_FWD_CLASS(EDTruncateMailboxUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDUbiquitousConversationManager)
EMAILDAEMON_FWD_CLASS(EDUpdateOthersCategoryTypeUpgradeStep)
EMAILDAEMON_FWD_CLASS(EDUpdateThrottler)
EMAILDAEMON_FWD_CLASS(EDUserNotificationFilter)
EMAILDAEMON_FWD_CLASS(EDUserNotificationMailboxCutoffController)
EMAILDAEMON_FWD_CLASS(EDVIPManager)
EMAILDAEMON_FWD_CLASS(EDVIPManagerProxy)
EMAILDAEMON_FWD_CLASS(EDVisibleMessagesReloadRegistry)
EMAILDAEMON_FWD_CLASS(EDWebContentParser)
EMAILDAEMON_FWD_CLASS(EDWebContentParserResults)
EMAILDAEMON_FWD_CLASS(EDWebContentParserState)
EMAILDAEMON_FWD_CLASS(EDWidgetUpdateController)
EMAILDAEMON_FWD_CLASS(EDiCloudAliasSupport)
EMAILDAEMON_FWD_CLASS(_EDCombinedMessageInfo)
EMAILDAEMON_FWD_CLASS(_EDDeleteReconciliationMergeHandler)
EMAILDAEMON_FWD_CLASS(_EDDisplayNameGroupingTrie)
EMAILDAEMON_FWD_CLASS(_EDDisplayNameGroupingTrieNode)
EMAILDAEMON_FWD_CLASS(_EDGroupedSenderList)
EMAILDAEMON_FWD_CLASS(_EDInMemoryThreadCollectionOldestThreadsState)
EMAILDAEMON_FWD_CLASS(_EDMailboxServerCount)
EMAILDAEMON_FWD_CLASS(_EDMessageChangeManagerFlagChange)
EMAILDAEMON_FWD_CLASS(_EDMessageDuplicateInfo)
EMAILDAEMON_FWD_CLASS(_EDMessageItemIDCollector)
EMAILDAEMON_FWD_CLASS(_EDMessageQueryHandlerList)
EMAILDAEMON_FWD_CLASS(_EDMessageQueryHelperEntry)
EMAILDAEMON_FWD_CLASS(_EDPartitionedObjectIDs)
EMAILDAEMON_FWD_CLASS(_EDPersistenceDatabaseConnectionWrapper)
EMAILDAEMON_FWD_CLASS(_EDReplaceReconciliationMergeHandler)
EMAILDAEMON_FWD_CLASS(_EDSenderAttributes)
EMAILDAEMON_FWD_CLASS(_EDSentToFilter)
EMAILDAEMON_FWD_CLASS(_EDThreadMigrationState)
EMAILDAEMON_FWD_CLASS(_EDThreadPersistence_PersistedThread)
EMAILDAEMON_FWD_CLASS(_EDThreadPersistence_SQLHelper)
EMAILDAEMON_FWD_CLASS(_EDThreadPersistence_StatementCache)
EMAILDAEMON_FWD_CLASS(_EDThreadPersistence_ThreadMessages)
EMAILDAEMON_FWD_CLASS(_EDThreadPersistence_ThreadScope)
EMAILDAEMON_FWD_CLASS(_EDThreadPositionChangeSet)
EMAILDAEMON_FWD_CLASS(_EDThreadQueryUnderlyingHandlers)
EMAILDAEMON_FWD_CLASS(_EDThreadScopeInfo)
EMAILDAEMON_FWD_CLASS(_EDUserActionState)
EMAILDAEMON_FWD_CLASS(_EDWrappedMessage)
EMAILDAEMON_FWD_CLASS(EDAccountECAccountTransformer)
EMAILDAEMON_FWD_CLASS(EDCloudKitControl)
EMAILDAEMON_FWD_CLASS(EDConversationInfo)
EMAILDAEMON_FWD_CLASS(EDGroupedSender)
EMAILDAEMON_FWD_CLASS(EDGroupedSenderQueryHandler)
EMAILDAEMON_FWD_CLASS(EDInMemoryThreadQueryHandler)
EMAILDAEMON_FWD_CLASS(EDMessageQueryHandler)
EMAILDAEMON_FWD_CLASS(EDPrecomputedThreadQueryHandler)
EMAILDAEMON_FWD_CLASS(_EDLazyWrappedMessage)

#undef EMAILDAEMON_FWD_CLASS

static char kEDServerFactoryKey;
static char kEDServerListenerKey;
static char kEDServerStartedKey;
static char kEDSyncProxyChangeHandlerKey;

@implementation EDServer (Compose)
- (instancetype)initWithDaemonInterfaceFactory:(id)daemonInterfaceFactory
                                      listener:(NSXPCListener *)listener
{
	self = [super init];
	if (self == nil) return nil;
	@synchronized (self) {
		objc_setAssociatedObject(self, &kEDServerFactoryKey, daemonInterfaceFactory, OBJC_ASSOCIATION_RETAIN);
		NSXPCListener *validListener = [listener isKindOfClass:[NSXPCListener class]] ? listener : nil;
		objc_setAssociatedObject(self, &kEDServerListenerKey, validListener, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &kEDServerStartedKey, nil, OBJC_ASSOCIATION_RETAIN);
	}
	return self;
}

- (id)daemonInterfaceFactory
{
	return objc_getAssociatedObject(self, &kEDServerFactoryKey);
}

- (NSXPCListener *)listener
{
	return objc_getAssociatedObject(self, &kEDServerListenerKey);
}

- (NSXPCListenerEndpoint *)serverXPCEndpoint
{
	return [[self listener] endpoint];
}

- (void)start
{
	@synchronized (self) {
		if ([objc_getAssociatedObject(self, &kEDServerStartedKey) boolValue]) return;
		objc_setAssociatedObject(self, &kEDServerStartedKey, [NSNumber numberWithBool:YES], OBJC_ASSOCIATION_RETAIN);
		[[self listener] resume];
	}
}
@end

@implementation EDSyncableSettings (Compose)
- (void)setProxyChangeHandler:(void (^)(NSDictionary *))proxyChangeHandler
{
	Class blockCls = objc_getClass("NSBlock");
	id valid = (proxyChangeHandler && (!blockCls || [(id)proxyChangeHandler isKindOfClass:blockCls]))
		? (id)proxyChangeHandler : nil;
	objc_setAssociatedObject(self, &kEDSyncProxyChangeHandlerKey, valid, OBJC_ASSOCIATION_COPY);
}

- (void (^)(NSDictionary *))proxyChangeHandler
{
	return (void (^)(NSDictionary *))objc_getAssociatedObject(self, &kEDSyncProxyChangeHandlerKey);
}

- (void)beginSyncing
{
	(void)self;
}
@end
