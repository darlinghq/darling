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
MAIL_EXPORT NSString * const MFMessageStoreMessagesSnippetHintsUpdatedNotification = @"MessageStoreMessagesSnippetHintsUpdated";
MAIL_EXPORT NSString * const MFMessageStoreMessagesSnippetsUpdatedNotification = @"MessageStoreMessagesSnippetsUpdated";
MAIL_EXPORT NSString * const MFMessageStoreStructureChangedNotification = @"MessageStoreStructureChanged";
MAIL_EXPORT NSString * const MFMessageThreadPendingTaskID = @"MFMessageThreadPendingTaskID";
MAIL_EXPORT NSString * const MFNotificationKeyAccount = @"Account";
MAIL_EXPORT NSString * const MFNotificationKeyAccountStatus = @"AccountStatus";
MAIL_EXPORT NSString * const MFNotificationKeyAccountStatusDetails = @"AccountStatusDetails";
MAIL_EXPORT NSString * const MFNotificationKeyAccountType = @"AccountType";
MAIL_EXPORT NSString * const MFNotificationKeyFlags = @"flags";
MAIL_EXPORT NSString * const MFNotificationKeyLibraryConversationsRemoved = @"LibraryConversationsRemovedKey";
MAIL_EXPORT NSString * const MFNotificationKeyLibraryConversationsUpdated = @"LibraryConversationsUpdatedKey";
MAIL_EXPORT NSString * const MFNotificationKeyLibraryNewConversationsByMessages = @"LibraryNewConversationsByMessagesKey";
MAIL_EXPORT NSString * const MFNotificationKeyLibraryOldConversationsByMessages = @"LibraryOldConversationsByMessagesKey";
MAIL_EXPORT NSString * const MFNotificationKeyMailboxes = @"mailboxes";
MAIL_EXPORT NSString * const MFNotificationKeyMessages = @"Messages";
MAIL_EXPORT NSString * const MFNotificationKeyMessagesAddedDuringOpen = @"MessageStoreMessagesAddedDuringOpen";
MAIL_EXPORT NSString * const MFNotificationKeyNewMailboxChildren = @"NewMailboxChildrenKey";
MAIL_EXPORT NSString * const MFNotificationKeyNotificationCenterActionMessages = @"MailRuleNotificationCenterActionMessages";
MAIL_EXPORT NSString * const MFNotificationKeyOldMailboxChildren = @"OldMailboxChildrenKey";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeEndTime = @"MFOutOfOfficeSettingsEndTime";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeError = @"MFOutOfOfficeSettingsError";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeExternalReply = @"MFOutOfOfficeSettingsExternalReply";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeInternalReply = @"MFOutOfOfficeSettingsInternalReply";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeStartTime = @"MFOutOfOfficeSettingsStartTime";
MAIL_EXPORT NSString * const MFNotificationKeyOutOfOfficeState = @"MFOutOfOfficeSettingsOofState";
MAIL_EXPORT NSString * const MFNotificationKeyPOPSizeEngineAddedMessages = @"POPSizeEngineAddedMessages";
MAIL_EXPORT NSString * const MFNotificationKeyPOPSizeEngineChangedMessages = @"POPSizeEngineChangedMessages";
MAIL_EXPORT NSString * const MFNotificationKeyPOPSizeEngineDeletedMessages = @"POPSizeEngineDeletedMessages";
MAIL_EXPORT NSString * const MFNotificationKeyQueryIdentifier = @"queryIdentifier";
MAIL_EXPORT NSString * const MFNotificationKeySelectedMailbox = @"SelectedMailboxKey";
MAIL_EXPORT NSString * const MFNotificationKeySizeEngineChangedMailbox = @"SizeEngineChangedMailbox";
MAIL_EXPORT NSString * const MFNotificationKeySizeEngineChangedQuotaName = @"SizeEngineChangedQuotaName";
MAIL_EXPORT NSString * const MFNotificationKeySizeEngineNewActivity = @"SizeEngineNewActivity";
MAIL_EXPORT NSString * const MFNotificationKeySnippetHints = @"snippetHints";
MAIL_EXPORT NSString * const MFNotificationKeySnippetsForMessages = @"MessageStoreMessageSnippetsForMessagesKey";
MAIL_EXPORT NSString * const MFNotificationKeyUserInitiated = @"UserInitiated";
MAIL_EXPORT NSString * const MFOutOfOfficeSettingsErrorNotification = @"MFOutOfOfficeSettingsErrorNotification";
MAIL_EXPORT NSString * const MFOutOfOfficeSettingsReceivedNotification = @"MFOutOfOfficeSettingsReceivedNotification";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeyDeleted = @"deleted";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeyDownloaded = @"downloaded";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeyReceivedDate = @"received_date";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeySender = @"sender";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeySize = @"size";
MAIL_EXPORT NSString * const MFPOPSizeInfoKeySubject = @"subject";
MAIL_EXPORT NSString * const MFRuleKeyActive = @"Active";
MAIL_EXPORT NSString * const MFRuleKeyName = @"RuleName";
MAIL_EXPORT NSString * const MFSMIMEDefaultEncryptOutgoingMessages = @"EncryptOutgoingMessages";
MAIL_EXPORT NSString * const MFSMIMEDefaultSignOutgoingMessages = @"SignOutgoingMessages";
MAIL_EXPORT NSString * const MFSearchedMailboxPreferencesDidChangeNotification = @"SearchedMailboxPreferencesDidChange";
MAIL_EXPORT NSString * const MFShowSignaturePopUpPreferencesChangedNotification = @"ShowSignaturePopUpPreferencesChanged";
MAIL_EXPORT NSString * const MFSizeEngineDidChangeStatusNotification = @"SizeEngineDidChangeStatusNotification";
MAIL_EXPORT NSString * const MFSizeEngineDidUpdateNotification = @"SizeEngineDidUpdateNotification";
MAIL_EXPORT NSString * const MFSizeEngineEveryQuotaName = @"SizeEngineEveryQuotaName";
MAIL_EXPORT NSString * const MFSmartMailboxKeyID = @"MailboxID";
MAIL_EXPORT NSString * const MFSmartMailboxUserCriteriaCriterionName = @"user criteria";
MAIL_EXPORT NSString * const MFSmartMailboxUserInfoChangedNotification = @"SmartMailboxUserInfoChangedNotification";
MAIL_EXPORT NSString * const MFSmartMailboxesDidSaveToDiskNotification = @"SmartMailboxesDidSaveToDiskNotification";
MAIL_EXPORT NSString * const MFSmartMailboxesWillSaveToDiskNotification = @"SmartMailboxesWillSaveToDiskNotification";
MAIL_EXPORT NSString * const MFSnippetManagerCalculatedSnippetNotification = @"MFSnippetManagerCalculatedSnippetNotification";
MAIL_EXPORT NSString * const MFSnippetManagerNotificationKeySkippedMessages = @"MFSnippetManagerNotificationKeySkippedMessages";
MAIL_EXPORT NSString * const MFSnippetManagerNotificationKeySnippetForMessage = @"MFSnippetManagerNotificationKeySnippetForMessage";
MAIL_EXPORT NSString * const MFSortOrderBlocked = @"isblocked";
MAIL_EXPORT NSString * const MFSortOrderColor = @"color";
MAIL_EXPORT NSString * const MFSortOrderDateReceived = @"received-date";
MAIL_EXPORT NSString * const MFSortOrderDateSent = @"sent-date";
MAIL_EXPORT NSString * const MFSortOrderDisplayDate = @"display-date";
MAIL_EXPORT NSString * const MFSortOrderFlags = @"flags";
MAIL_EXPORT NSString * const MFSortOrderFollowUpDate = @"follow-up-date";
MAIL_EXPORT NSString * const MFSortOrderLocation = @"location";
MAIL_EXPORT NSString * const MFSortOrderMuted = @"ismuted";
MAIL_EXPORT NSString * const MFSortOrderNumberOfAttachments = @"size";
MAIL_EXPORT NSString * const MFSortOrderPriority = @"priority";
MAIL_EXPORT NSString * const MFSortOrderReadLaterDate = @"read-later-date";
MAIL_EXPORT NSString * const MFSortOrderReadStatus = @"readstatus";
MAIL_EXPORT NSString * const MFSortOrderReceiver = @"to";
MAIL_EXPORT NSString * const MFSortOrderSendLaterDate = @"send-later-date";
MAIL_EXPORT NSString * const MFSortOrderSender = @"from";
MAIL_EXPORT NSString * const MFSortOrderSize = @"bytes";
MAIL_EXPORT NSString * const MFSortOrderSubject = @"subject";
MAIL_EXPORT NSString * const MFSortOrderUniqueID = @"library-id";
MAIL_EXPORT NSString * const MFSortOrderVIP = @"isvip";
MAIL_EXPORT NSString * const MFStringKeyActivityFetchingNewMailFormat = @"ActivityFetchingNewMailFormat";
MAIL_EXPORT NSString * const MFStringKeyAllSignaturesItem = @"AllSignaturesItem";
MAIL_EXPORT NSString * const MFStringKeyAppendNotAllowedFormat = @"AppendNotAllowedFormat%1$@";
MAIL_EXPORT NSString * const MFStringKeyAppleNewsRuleName = @"AppleNewsRuleName";
MAIL_EXPORT NSString * const MFStringKeyCopyOfFormat = @"CopyOfFormat%1$@";
MAIL_EXPORT NSString * const MFStringKeyErrorTitle = @"ErrorTitle";
MAIL_EXPORT NSString * const MFStringKeyFlagsSpecialMailboxName = @"FlagsSpecialMailboxName";
MAIL_EXPORT NSString * const MFStringKeyIMAPAddingMessages = @"IMAPAddingMessages";
MAIL_EXPORT NSString * const MFStringKeyIMAPChangingFlagsTaskName = @"IMAPChangingFlagsTaskName";
MAIL_EXPORT NSString * const MFStringKeyInvalidRuleTitle = @"InvalidRuleTitle";
MAIL_EXPORT NSString * const MFStringKeyMailboxDisplayFormat = @"MailboxDisplayFormat%1$@%2$@";
MAIL_EXPORT NSString * const MFStringKeyNoOfflineMailboxRenaming = @"NoOfflineMailboxRenaming";
MAIL_EXPORT NSString * const MFStringKeyNoneMenuItem = @"NoneMenuItem";
MAIL_EXPORT NSString * const MFStringKeySaveMessageFailedMessage = @"SaveMessageFailedMessage";
MAIL_EXPORT NSString * const MFStringKeySendLaterIdentifier = @"Send Later";
MAIL_EXPORT NSString * const MFStringKeySignatureNoneMenuItem = @"SignatureNoneMenuItem";
MAIL_EXPORT NSString * const MFStringKeyVIPSpecialMailboxName = @"VIPSpecialMailboxName";
MAIL_EXPORT NSString * const MFStringKeyWarningTitle = @"WarningTitle";
MAIL_EXPORT NSString * const MFStringKeyWritingChangesToDiskFormat = @"WritingChangesToDiskFormat";
MAIL_EXPORT NSString * const MFSyncedFileDidChangeNotification = @"MFSyncedFileDidChange";
MAIL_EXPORT NSString * const MFTopHitsQueryIdentifier = @"topHitsQuery";
MAIL_EXPORT NSString * const MFURLInfoKeyAccount = @"Account";
MAIL_EXPORT NSString * const MFURLInfoKeyRelativePath = @"RelativePath";
MAIL_EXPORT NSString * const MFVIPSendersDidChangeNotification = @"VIPSendersDidChange";
MAIL_EXPORT NSString * const MFWillRefreshAccountStatusNotification = @"MFWillRefreshAccountStatus";
MAIL_EXPORT NSString * const StringTableAccessibility = @"Accessibility";
MAIL_EXPORT NSString * const StringTableAccountInfo = @"AccountInfoStrings";
MAIL_EXPORT NSString * const StringTableAlerts = @"Alerts";
MAIL_EXPORT NSString * const StringTableAssistant = @"Assistant";
MAIL_EXPORT NSString * const StringTableCompose = @"Compose";
MAIL_EXPORT NSString * const StringTableEncryption = @"Encryption";
MAIL_EXPORT NSString * const StringTableIOErrorWindow = @"IOErrorWindow";
MAIL_EXPORT NSString * const StringTableLockStealing = @"LockStealing";
MAIL_EXPORT NSString * const StringTableMenuItems = @"MenuItems";
MAIL_EXPORT NSString * const StringTablePreferences = @"Preferences";
MAIL_EXPORT NSString * const StringTableReadOnlyError = @"ReadOnlyError";
MAIL_EXPORT NSString * const StringTableStartup = @"Startup";
MAIL_EXPORT NSString * const SwipeActionDefaultsKey = @"SwipeAction";
MAIL_EXPORT NSString * const kMFNotificationIdentifierButtonArchive = @"com.apple.mail.archiveButton";
MAIL_EXPORT NSString * const kMFNotificationIdentifierButtonDelete = @"com.apple.mail.deleteButton";
MAIL_EXPORT NSString * const kMFNotificationIdentifierButtonMarkAsRead = @"com.apple.mail.markAsReadButton";
MAIL_EXPORT NSString * const kMFNotificationIdentifierButtonReply = @"com.apple.mail.replyButton";
MAIL_EXPORT NSString * const kMFUserNotificationKeyMailboxID = @"mailboxID";
MAIL_EXPORT NSString * const kMFUserNotificationKeyMessageID = @"messageID";
MAIL_EXPORT NSString * const kMFUserNotificationKeyMessageIDHeaderHash = @"messageIDHeaderHash";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MAIL_STUB_FN(fn) MAIL_EXPORT void *fn(void) { return NULL; }
MAIL_STUB_FN(MFAttachmentTypeForUTType)
MAIL_STUB_FN(MFCompareFunctionForSortOrder)
MAIL_STUB_FN(MFGetComparatorFromCompareFunction)
MAIL_STUB_FN(MFMailDropLog)
#undef MAIL_STUB_FN

/* Rung 4: the first four bytes, from a guest probe (see PROVENANCE.md). GUESS: const, the type, and zero in the upper half. */
MAIL_EXPORT const long MFLibraryLoadConversationFlags = 32;
MAIL_EXPORT const long MFLibraryLoadIncludeConversations = 32768;
MAIL_EXPORT const long MFLibraryLoadIncludeToCCInfo = 262144;
MAIL_EXPORT const long MFLibraryLoadLabels = 16;
MAIL_EXPORT const long MFLibraryLoadMessageGlobalData = 1048576;
MAIL_EXPORT const long MFLibraryLoadSender = 4;
MAIL_EXPORT const long MFLibraryLoadSenderBucketData = 2097152;
MAIL_EXPORT const long MFLibraryLoadSubject = 2;
MAIL_EXPORT const long MFLibraryLoadTo = 8;
MAIL_EXPORT const long MFPOPAccountDeleteMessagesOnServerIntervalDefaultValue = 7;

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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		MailForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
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

// GUESS: PROVENANCE.md says why.
@implementation MFLibrary (Shared)
+ (MFLibrary *)defaultLibrary { return DarlingStubSharedObject(self); }
- (NSString *)databaseUUIDString
{
	static NSString *uuid; // there is no database that could keep it
	static dispatch_once_t once;
	dispatch_once(&once, ^{ uuid = [NSUUID.UUID.UUIDString retain]; });
	return uuid;
}
@end

@implementation MFSpecialMailbox (Shared)
static MFSpecialMailbox *specialMailbox(Class cls, SEL selector, NSString *name)
{
	@synchronized (cls) {
		MFSpecialMailbox *mailbox = DarlingStubSharedObjectForSelector(cls, selector);
		objc_setAssociatedObject(mailbox, @selector(displayName), name, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(mailbox, @selector(persistentUIIdentifier), NSStringFromSelector(selector), OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(mailbox, @selector(isSpecialMailbox), @YES, OBJC_ASSOCIATION_RETAIN);
		return mailbox;
	}
}
+ (MFSpecialMailbox *)inboxMailbox { return specialMailbox(self, _cmd, @"Inbox"); }
+ (MFSpecialMailbox *)outboxMailbox { return specialMailbox(self, _cmd, @"Outbox"); }
+ (MFSpecialMailbox *)draftsMailbox { return specialMailbox(self, _cmd, @"Drafts"); }
+ (MFSpecialMailbox *)sentMessagesMailbox { return specialMailbox(self, _cmd, @"Sent"); }
+ (MFSpecialMailbox *)junkMailbox { return specialMailbox(self, _cmd, @"Junk"); }
+ (MFSpecialMailbox *)trashMailbox { return specialMailbox(self, _cmd, @"Trash"); }
+ (MFSpecialMailbox *)archiveMailbox { return specialMailbox(self, _cmd, @"Archive"); }
+ (MFSpecialMailbox *)flagsMailbox { return specialMailbox(self, _cmd, @"Flagged"); }
+ (MFSpecialMailbox *)VIPSendersMailbox { return specialMailbox(self, _cmd, @"VIPs"); }
+ (MFSpecialMailbox *)readLaterMailbox { return specialMailbox(self, _cmd, @"Read Later"); }
+ (MFSpecialMailbox *)followUpMailbox { return specialMailbox(self, _cmd, @"Follow Up"); }
+ (MFSpecialMailbox *)sendLaterMailbox { return specialMailbox(self, _cmd, @"Send Later"); }
- (NSString *)displayName { return objc_getAssociatedObject(self, @selector(displayName)); }
- (NSString *)displayNameUsingAccountNameIfSpecial:(BOOL)useAccountName allowOrphanedAlertString:(BOOL)allowAlert { return self.displayName; }
- (NSString *)persistentUIIdentifier { return objc_getAssociatedObject(self, @selector(persistentUIIdentifier)); }
- (BOOL)isSpecialMailbox { return objc_getAssociatedObject(self, @selector(isSpecialMailbox)) != nil; }
- (BOOL)isDraftsMailbox { return [self.persistentUIIdentifier isEqual:@"draftsMailbox"]; }
- (BOOL)isOutbox { return [self.persistentUIIdentifier isEqual:@"outboxMailbox"]; }
- (BOOL)isSentMailbox { return [self.persistentUIIdentifier isEqual:@"sentMessagesMailbox"]; }
- (MFMailbox *)selfOrOnlyVisibleChildHidingGmail:(BOOL)hidingGmail { (void)hidingGmail; return self; }
- (id)account { return [MFLocalAccount localAccount]; }
- (BOOL)isAccountActive { return [[MFLocalAccount localAccount] isAccountActive]; }
- (NSInteger)mailboxType
{
	// GUESS: our own numbers, none checked against macOS. A mailbox that is not special answers 0.
	static const struct { NSString *identifier; NSInteger type; } types[] = {
		{@"inboxMailbox", 1}, {@"outboxMailbox", 2}, {@"draftsMailbox", 3}, {@"sentMessagesMailbox", 4},
		{@"junkMailbox", 5}, {@"trashMailbox", 6}, {@"archiveMailbox", 7}, {@"flagsMailbox", 8},
		{@"VIPSendersMailbox", 9}, {@"readLaterMailbox", 10}, {@"followUpMailbox", 11}, {@"sendLaterMailbox", 12},
	};
	for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
		if ([self.persistentUIIdentifier isEqual:types[i].identifier]) return types[i].type;
	}
	return 0;
}
- (NSInteger)type { return self.mailboxType; }
- (NSUInteger)displayCount { return 0; }
- (BOOL)hasMessages { return NO; }
- (BOOL)isPlaceholder { return NO; }
- (BOOL)isSpotlightMailbox { return NO; }
- (MFMailbox *)parent { return nil; }
- (NSString *)accountRelativePath { return @""; }
- (NSURL *)URL { return nil; }
- (id)userInfoObjectForKey:(id)key { (void)key; return nil; }
@end

@implementation MailFramework (Framework)
// Any object, kept and never copied: see PROVENANCE.md.
+ (void)setUserAgent:(id)userAgent
{
	Class cls = [MailFramework class];
	@autoreleasepool {
		@synchronized (cls) {
			objc_setAssociatedObject(cls, @selector(userAgent), userAgent, OBJC_ASSOCIATION_RETAIN);
		}
	}
}
+ (id)userAgent
{
	Class cls = [MailFramework class];
	id agent = nil;
	@autoreleasepool {
		@synchronized (cls) {
			agent = [objc_getAssociatedObject(cls, @selector(userAgent)) retain];
		}
	}
	return [agent autorelease];
}
+ (NSBundle *)bundle
{
	return [NSBundle bundleForClass:[MailFramework class]];
}
@end

@implementation MFDefaults (Shared)
+ (MFDefaults *)sharedInstance { return DarlingStubSharedObject(self); }
- (NSInteger)composeMode
{
	NSInteger mode = 1;
	@autoreleasepool {
		@synchronized (self) {
			NSNumber *stored = objc_getAssociatedObject(self, @selector(composeMode));
			if (stored != nil) mode = [stored integerValue];
		}
	}
	return mode;
}
- (void)setComposeMode:(NSInteger)mode
{
	@autoreleasepool {
		@synchronized (self) {
			objc_setAssociatedObject(self, @selector(composeMode), [NSNumber numberWithInteger:mode], OBJC_ASSOCIATION_RETAIN);
		}
	}
}
@end

@implementation MFSignatureManager (Shared)
+ (MFSignatureManager *)sharedInstance { return DarlingStubSharedObject(self); }
- (NSUInteger)numberOfSignatures { return 0; }
- (BOOL)showComposeAccessoryView { return NO; }
- (id)defaultSignatureForAccount:(id)account { (void)account; return nil; }
- (void)configurePopUpButton:(id)popUpButton forAccount:(id)account defaultSignature:(id)signature selectionMethod:(NSInteger)method showAccount:(BOOL)showAccount
{
	(void)popUpButton;
	(void)account;
	(void)signature;
	(void)method;
	(void)showAccount;
}
@end

@implementation MFLocalAccount (Shared)
+ (MFLocalAccount *)localAccount { return DarlingStubSharedObject(self); }
- (NSString *)identifier { return @"LocalAccountId"; }
- (BOOL)isAccountActive { return YES; }
- (MFMailbox *)rootMailbox
{
	MFMailbox *root = nil;
	@autoreleasepool {
		@synchronized (self) {
			root = [objc_getAssociatedObject(self, @selector(rootMailbox)) retain];
			if (!root) {
				root = [MFMailbox new];
				objc_setAssociatedObject(self, @selector(rootMailbox), root, OBJC_ASSOCIATION_RETAIN);
			}
		}
	}
	return [root autorelease];
}
@end

@implementation MFMailAccount (Compose)
+ (NSArray *)mailAccounts { return @[]; }
+ (NSArray *)activeAccounts { return @[]; }
+ (NSArray *)trashMailboxes { return @[]; }
+ (NSArray *)junkMailboxes { return @[]; }
+ (BOOL)haveAccountsBeenConfigured { return NO; }
+ (void)completeDeferredAccountInitialization {}
+ (NSArray *)allEmailAddressesIncludingDisplayName:(BOOL)includeDisplayName { (void)includeDisplayName; return @[]; }
+ (MFMailAccount *)accountContainingEmailAddress:(NSString *)address { (void)address; return nil; }
+ (NSString *)preferredEmailAddressToReplyToMessage:(id)message { (void)message; return nil; }
+ (void)refreshAllEmailAliases {}
@end

@implementation MFMailbox (Compose)
+ (MFMailbox *)mailboxWithIdentifier:(NSString *)identifier { (void)identifier; return nil; }
@end

@implementation MFSnippetManager (Shared)
+ (MFSnippetManager *)sharedInstance { return DarlingStubSharedObject(self); }
@end

@implementation MFUserProfileProvider_macOS (Shared)
+ (MFUserProfileProvider_macOS *)defaultProvider { return DarlingStubSharedObject(self); }
@end

@implementation MFVIPSendersController (Shared)
+ (MFVIPSendersController *)sharedInstance { return DarlingStubSharedObject(self); }
@end

// What Mail asks for at start. PROVENANCE.md says which answers are guesses.
@implementation MFMailbox (Start)
- (NSString *)extendedDisplayName { return self.displayName; }
- (NSUInteger)numberOfSortedChildrenHidingGmail:(BOOL)hidingGmail { (void)hidingGmail; return self.children.count; }
@end

@implementation MFMailAccount (Start)
+ (NSArray *)accountsInitializingMailboxList { return @[]; }
@end

@implementation MFLocalAccount (Start)
- (NSString *)displayName { return @"On This Computer"; }
// GUESS: the user of this computer, on this computer.
- (NSString *)username { return NSUserName(); }
- (NSString *)hostname { return @"localhost"; }

// There are no aliases: nothing is given and the answer is NO. GUESS: both arguments are out-arguments, as the
// "get" in the name says by convention.
- (BOOL)getDefaultEmailAliasDisplayName:(NSString **)displayName emailAddress:(NSString **)emailAddress
{
	DARLING_NOT_IMPLEMENTED();
	if (displayName) *displayName = nil;
	if (emailAddress) *emailAddress = nil;
	return NO;
}
@end

@implementation MFPersistenceManager (Start)
// The directory is only named, not made.
+ (NSURL *)mailDataSupportDirectoryURL
{
	return [NSURL fileURLWithPath:[[EMPersistenceLayoutManager baseMailDirectoryPath] stringByAppendingPathComponent:@"MailData"] isDirectory:YES];
}
@end

@implementation MFSearchableIndexManager_macOS (Start)
+ (NSString *)searchableIndexBundleID { return @"com.apple.mail"; }
@end

@implementation MFVIPSendersController (Start)
// The manager that EMDaemonInterface answers too. It keeps nothing.
- (id)vipManager
{
	DARLING_NOT_IMPLEMENTED();
	return DarlingStubSharedObject([EMVIPManager class]);
}
@end

@implementation NSUserDefaults (MailStart)
- (BOOL)autosaveWindows { return [self boolForKey:@"autosaveWindows"]; }
@end
