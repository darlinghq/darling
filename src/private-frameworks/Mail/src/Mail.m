/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Mail/Mail.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Mail.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAIL_EXPORT NSString * const MFAccountEmailAliasesDidChangeNotification = @"AccountEmailAliasesDidChange";
MAIL_EXPORT NSString * const MFAccountInfoDidChangeNotification = @"AccountInfoDidChange";
MAIL_EXPORT NSString * const MFAccountMailboxListingDidChangeNotification = @"AccountMailboxListingDidChange";
MAIL_EXPORT NSString * const MFAccountOfflineStatusDidChangeNotification = @"AccountOfflineStatusDidChange";
MAIL_EXPORT NSString * const MFAddressManagerDidLoadNotification = @"MFAddressManagerDidLoadNotification";
MAIL_EXPORT NSString * const MFCalendarBundleIdentifier = @"com.apple.iCal";
MAIL_EXPORT NSString * const MFCategoriesForMessagesChangedNotification = @"CategoriesForMessagesChanged";
MAIL_EXPORT NSString * const MFCriterionExpressionAllVIPSenders = @"AllVIPSenders";
MAIL_EXPORT NSString * const MFDefaultsKeyAddGmailLabelsToEmlxMinimumID = @"AddGmailLabelsToEmlxMinimumID";
MAIL_EXPORT NSString * const MFDefaultsKeyConversationsNeedCalculating = @"ConversationsNeedCalculating";
MAIL_EXPORT NSString * const MFDefaultsKeyCurrentTransferMailboxURLString = @"CurrentTransferMailboxURLString";
MAIL_EXPORT NSString * const MFDefaultsKeyJunkMailEvaluationAfterRules = @"junkMailEvaluationAfterRules";
MAIL_EXPORT NSString * const MFDefaultsKeyJunkMailTrustHeaders = @"junkMailTrustHeaders";
MAIL_EXPORT NSString * const MFDefaultsKeySQLiteDatabaseIsCorrupted = @"MFSQLiteDatabaseIsCorruptedKey";
MAIL_EXPORT NSString * const MFDefaultsKeySignaturePlacedAboveQuotedText = @"SignaturePlacedAboveQuotedText";
MAIL_EXPORT NSString * const MFDefaultsKeySignatureSelectionFromComposeAccessoryView = @"SignatureSelectedFromAccessoryView";
MAIL_EXPORT NSString * const MFDeletePOPMessagesCompletedNotification = @"DeletePOPMessagesCompleted";
MAIL_EXPORT NSString * const MFDeletePOPMessagesStartedNotification = @"DeletePOPMessagesStarted";
MAIL_EXPORT NSString * const MFDeliveryAccountsDidChangeNotification = @"DeliveryAccountsDidChange";
MAIL_EXPORT NSString * const MFDidRefreshAccountStatusNotification = @"MFDidRefreshAccountStatus";
MAIL_EXPORT NSString * const MFDidUpdateAccountStatusNotification = @"MFDidUpdateAccountStatus";
MAIL_EXPORT NSString * const MFDirectoryNameMailboxData = @"Data";
MAIL_EXPORT NSString * const MFDirectoryNameMessages = @"Messages";
MAIL_EXPORT NSString * const MFFavoritesKeyFavorites = @"Favorites";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxAccountURLString = @"MailboxUidAccountURLString";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxIsContainer = @"MailboxUidIsContainer";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxIsPreferredSelection = @"IsPrefferedSelection";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxName = @"MailboxUidName";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxPersistentIdentifier = @"MailboxUidPersistentIdentifier";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesMailboxType = @"MailboxUidType";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesSelectedSubmailboxPersistentIdentifier = @"SelectedSubMailboxPersistentIdentifier";
MAIL_EXPORT NSString * const MFFavoritesKeyFavoritesVersion = @"FavoritesVersion";
MAIL_EXPORT NSString * const MFFileNameEnvelopeIndex = @"Envelope Index";
MAIL_EXPORT NSString * const MFFileNameFlagMailboxesProperties = @"FlagMailboxes.plist";
MAIL_EXPORT NSString * const MFFileNameSmartMailboxesLocalProperties = @"SmartMailboxesLocalProperties.plist";
MAIL_EXPORT NSString * const MFFlagMailboxVisibilityChangedNotification = @"FlagMailboxVisibilityChanged";
MAIL_EXPORT NSString * const MFFlagMailboxesMailboxesKey = @"mailboxes";
MAIL_EXPORT NSString * const MFFlagMailboxesUnreadCountKey = @"MailboxUnreadCount";
MAIL_EXPORT NSString * const MFHelpAnchorCouldNotCreateMailbox = @"mlhlp1021";
MAIL_EXPORT NSString * const MFHelpAnchorRenameNotSupported = @"mlhlp1024";
MAIL_EXPORT NSString * const MFHelpAnchorTransferFailure = @"mlhlp1000";
MAIL_EXPORT NSString * const MFKVSKeyPrefixFlagName = @"FlagName_";
MAIL_EXPORT NSString * const MFLibraryConversationsChangedNotification = @"LibraryConversationsChangedNotification";
MAIL_EXPORT NSString * const MFLibraryDeletedMailboxesNotification = @"LibraryDeletedMailboxesNotification";
MAIL_EXPORT NSString * const MFLibraryGeneratedSummaryUpdatedNotification = @"LibraryGeneratedSummaryUpdatedNotification";
MAIL_EXPORT NSString * const MFLibraryMessageBodyTextBecameAvailableNotification = @"LibraryMessageBodyTextBecameAvailableNotification";
MAIL_EXPORT NSString * const MFLibraryMessageDisplayDateDidChangeNotification = @"MFLibraryMessageDisplayDateDidChange";
MAIL_EXPORT NSString * const MFLibraryMessageReadLaterDateDidChangeNotification = @"MFLibraryMessageReadLaterDateDidChange";
MAIL_EXPORT NSString * const MFLibraryMessagesAddedNotification = @"LibraryMessagesAddedNotification";
MAIL_EXPORT NSString * const MFLibraryMessagesCompactedNotification = @"LibraryMessagesCompactedNotification";
MAIL_EXPORT NSString * const MFLibraryMessagesFlagsChangedNotification = @"LibraryMessagesFlagsChangedNotification";
MAIL_EXPORT NSString * const MFLibraryMessagesGmailLabelsChangedNotification = @"LibraryMessagesGmailLabelsChangedNotification";
MAIL_EXPORT NSString * const MFLibraryMessagesUpdatedNotification = @"LibraryMessagesUpdatedNotification";
MAIL_EXPORT NSString * const MFLibraryRemindMeAlarmDidFireNotification = @"MFLibraryRemindMeAlarmDidFire";
MAIL_EXPORT NSString * const MFMailAccountInitializedMailboxListNotification = @"MailAccountInitializedMailboxList";
MAIL_EXPORT NSString * const MFMailAccountNeedsCheckingNotification = @"MailAccountNeedsCheckingNotification";
MAIL_EXPORT NSString * const MFMailAccountRemovalFractionCompleteDistributedNotification = @"MFMailAccountRemovalFractionCompleteDistributedNotification";
MAIL_EXPORT NSString * const MFMailAccountWillBeDeletedNotification = @"MailAccountWillBeDeletedNotification";
MAIL_EXPORT NSString * const MFMailAccountsWereAddedNotification = @"AccountsWereAdded";
MAIL_EXPORT NSString * const MFMailAccountsWereRemovedNotification = @"AccountsWereRemoved";
MAIL_EXPORT NSString * const MFMailDataclassPropertyCachePolicy = @"CachePolicy";
MAIL_EXPORT NSString * const MFMailDataclassPropertyStoreDraftsOnServer = @"StoreDraftsOnServer";
MAIL_EXPORT NSString * const MFMailDataclassPropertyStoreJunkOnServer = @"StoreJunkOnServer";
MAIL_EXPORT NSString * const MFMailDataclassPropertyStoreSentMessagesOnServer = @"StoreSentMessagesOnServer";
MAIL_EXPORT NSString * const MFMailDataclassPropertyStoreTrashOnServer = @"StoreTrashOnServer";
MAIL_EXPORT NSString * const MFMailboxChildrenKey = @"MailboxChildren";
MAIL_EXPORT NSString * const MFMailboxDidBecomeInvalidNotification = @"MailboxUidDidBecomeInvalidNotification";
MAIL_EXPORT NSString * const MFMailboxDisplayCountDidChangeNotification = @"MailboxDisplayCountDidChange";
MAIL_EXPORT NSString * const MFMailboxKeyName = @"MailboxName";
MAIL_EXPORT NSString * const MFMailboxPreviousPersistentUIIdentifierKey = @"MFMailboxPreviousPersistentUIIdentifierKey";
MAIL_EXPORT NSString * const MFMailboxPublicStatusDidChangeNotification = @"MailboxPublicStatusDidChange";
MAIL_EXPORT NSString * const MFMailboxUserInfoDidChangeNotification = @"MailboxUserInfoDidChange";
MAIL_EXPORT NSString * const MFMailboxWasRenamedNotification = @"MailboxUidWasRenamedNotification";
MAIL_EXPORT NSString * const MFMailboxWillBecomeInvalidNotification = @"MailboxUidWillBecomeInvalidNotification";
MAIL_EXPORT NSString * const MFMessageRuleNotificationCenterNotification = @"MailRuleNotificationCenterAction";
MAIL_EXPORT NSString * const MFMessageSecurityExtensionHasChanged = @"MFMessageSecurityExtensionHasChanged";
MAIL_EXPORT NSString * const MFMessageStoreDidCloseNotification = @"MessageStoreDidClose";
MAIL_EXPORT NSString * const MFMessageStoreDidOpenNotification = @"MessageStoreDidOpen";
MAIL_EXPORT NSString * const MFMessageStoreFinishedLoadingNotification = @"MessageStoreFinishedLoading";
MAIL_EXPORT NSString * const MFMessageStoreMessagesAddedNotification = @"MessageStoreMessagesAdded";

static inline void MailForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MAIL_FWD_CLASS(Cls) \
	MAIL_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailForwardInvocation(self, inv); } \
	@end

MAIL_FWD_CLASS(MCMessageToMEMessageTransformer)
MAIL_FWD_CLASS(MFAccount)
MAIL_FWD_CLASS(MFAccountStatus)
MAIL_FWD_CLASS(MFAccountURLMigrator)
MAIL_FWD_CLASS(MFAddressManager)
MAIL_FWD_CLASS(MFConversationCalculator)
MAIL_FWD_CLASS(MFCriterion)
MAIL_FWD_CLASS(MFCriterionSearchContext)
MAIL_FWD_CLASS(MFDefaults)
MAIL_FWD_CLASS(MFEMLXUpgrader)
MAIL_FWD_CLASS(MFGlobalBodyFetchContext)
MAIL_FWD_CLASS(MFJunkMailFilter)
MAIL_FWD_CLASS(MFLegacyAccountStorage)
MAIL_FWD_CLASS(MFLibrary)
MAIL_FWD_CLASS(MFLibraryMessageWriter)
MAIL_FWD_CLASS(MFLibraryUpgrader)
MAIL_FWD_CLASS(MFMailDropPreferencesManager)
MAIL_FWD_CLASS(MFMailbox)
MAIL_FWD_CLASS(MFMailboxCountUpdater)
MAIL_FWD_CLASS(MFMailboxDirectoryScanner)
MAIL_FWD_CLASS(MFMailboxPredictor)
MAIL_FWD_CLASS(MFMboxDocument)
MAIL_FWD_CLASS(MFMessageAddressee)
MAIL_FWD_CLASS(MFMessageContext)
MAIL_FWD_CLASS(MFMessageRouter)
MAIL_FWD_CLASS(MFMessageRule)
MAIL_FWD_CLASS(MFMessageSortingInformation)
MAIL_FWD_CLASS(MFMessageSortingValue)
MAIL_FWD_CLASS(MFMessageStore)
MAIL_FWD_CLASS(MFMutedMessagesHandler)
MAIL_FWD_CLASS(MFPersistenceManager)
MAIL_FWD_CLASS(MFPersistenceVersionUpgrader)
MAIL_FWD_CLASS(MFRedundantContentMarkup)
MAIL_FWD_CLASS(MFRedundantTextIdentifier)
MAIL_FWD_CLASS(MFSMIMEConfigurationProvider)
MAIL_FWD_CLASS(MFSearchableIndexInstantAnswersResultsCollector)
MAIL_FWD_CLASS(MFSearchableIndexQueryFactory_macOS)
MAIL_FWD_CLASS(MFSearchableIndexTopHitsResultsCollector)
MAIL_FWD_CLASS(MFSignature)
MAIL_FWD_CLASS(MFSignatureManager)
MAIL_FWD_CLASS(MFSizeEngine)
MAIL_FWD_CLASS(MFSmartMailboxUnreadCountManager)
MAIL_FWD_CLASS(MFSnippetCalculator)
MAIL_FWD_CLASS(MFSnippetManager)
MAIL_FWD_CLASS(MFSoundPlayList)
MAIL_FWD_CLASS(MFSyncedFile)
MAIL_FWD_CLASS(MFUsageCounter)
MAIL_FWD_CLASS(MFVIPSendersController)
MAIL_FWD_CLASS(MailFramework)
MAIL_FWD_CLASS(MFCategorySubsystem_macOS)
MAIL_FWD_CLASS(MFDeliveryAccount)
MAIL_FWD_CLASS(MFLibraryMessage)
MAIL_FWD_CLASS(MFLibraryStore)
MAIL_FWD_CLASS(MFMailAccount)
MAIL_FWD_CLASS(MFMessageCriterion)
MAIL_FWD_CLASS(MFMessageThread)
MAIL_FWD_CLASS(MFNeXTMailbox)
MAIL_FWD_CLASS(MFPOPSizeEngine)
MAIL_FWD_CLASS(MFPostUserNotificationOperation)
MAIL_FWD_CLASS(MFRecoveredMessage)
MAIL_FWD_CLASS(MFRecoveredStore)
MAIL_FWD_CLASS(MFRemoteStoreSizeEngine)
MAIL_FWD_CLASS(MFSearchableIndexItem_macOS)
MAIL_FWD_CLASS(MFSearchableIndexManager_macOS)
MAIL_FWD_CLASS(MFSpecialMailbox)
MAIL_FWD_CLASS(MFSyncedRulesFile)
MAIL_FWD_CLASS(MFSyncedSmartMailboxesFile)
MAIL_FWD_CLASS(MFUserProfileProvider_macOS)
MAIL_FWD_CLASS(MFEWSDeliveryAccount)
MAIL_FWD_CLASS(MFEWSSizeEngine)
MAIL_FWD_CLASS(MFGmailLabelStore)
MAIL_FWD_CLASS(MFIMAPSizeEngine)
MAIL_FWD_CLASS(MFLocalAccount)
MAIL_FWD_CLASS(MFMessageRuleCriterion)
MAIL_FWD_CLASS(MFPOPAccount)
MAIL_FWD_CLASS(MFRemoteStore)
MAIL_FWD_CLASS(MFRemoteStoreAccount)
MAIL_FWD_CLASS(MFSMTPAccount)
MAIL_FWD_CLASS(MFEWSAccount)
MAIL_FWD_CLASS(MFIMAPAccount)
MAIL_FWD_CLASS(MFLibraryIMAPStore)

#undef MAIL_FWD_CLASS
