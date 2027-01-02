// CFLAGS: -Isrc/private-frameworks/Mail/include -Isrc/private-frameworks/MailCore/include -Isrc/private-frameworks/EmailDaemon/include -Isrc/private-frameworks/Email/include -Isrc/private-frameworks/EmailFoundation/include -Isrc/private-frameworks/AppleAccount/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework Mail -framework Email -framework EmailDaemon -framework MailCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for Mail.framework (MRC). */

#if !defined(__LP64__)
#error "mail.m is LP64-only"
#endif

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Mail/Mail.h>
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
#error "mail.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/Mail.framework/Versions/A/Mail";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_MFAccountEmailAliasesDidChangeNotification", "_MFAccountInfoDidChangeNotification", "_MFAccountMailboxListingDidChangeNotification",
	"_MFAccountOfflineStatusDidChangeNotification", "_MFAddressManagerDidLoadNotification", "_MFAttachmentTypeForUTType", "_MFCalendarBundleIdentifier",
	"_MFCategoriesForMessagesChangedNotification", "_MFCompareFunctionForSortOrder", "_MFCriterionExpressionAllVIPSenders",
	"_MFDefaultsKeyAddGmailLabelsToEmlxMinimumID", "_MFDefaultsKeyConversationsNeedCalculating", "_MFDefaultsKeyCurrentTransferMailboxURLString",
	"_MFDefaultsKeyJunkMailEvaluationAfterRules", "_MFDefaultsKeyJunkMailTrustHeaders", "_MFDefaultsKeySQLiteDatabaseIsCorrupted",
	"_MFDefaultsKeySignaturePlacedAboveQuotedText", "_MFDefaultsKeySignatureSelectionFromComposeAccessoryView",
	"_MFDeletePOPMessagesCompletedNotification", "_MFDeletePOPMessagesStartedNotification", "_MFDeliveryAccountsDidChangeNotification",
	"_MFDidRefreshAccountStatusNotification", "_MFDidUpdateAccountStatusNotification", "_MFDirectoryNameMailboxData", "_MFDirectoryNameMessages",
	"_MFFavoritesKeyFavorites", "_MFFavoritesKeyFavoritesMailboxAccountURLString", "_MFFavoritesKeyFavoritesMailboxIsContainer",
	"_MFFavoritesKeyFavoritesMailboxIsPreferredSelection", "_MFFavoritesKeyFavoritesMailboxName", "_MFFavoritesKeyFavoritesMailboxPersistentIdentifier",
	"_MFFavoritesKeyFavoritesMailboxType", "_MFFavoritesKeyFavoritesSelectedSubmailboxPersistentIdentifier", "_MFFavoritesKeyFavoritesVersion",
	"_MFFileNameEnvelopeIndex", "_MFFileNameFlagMailboxesProperties", "_MFFileNameSmartMailboxesLocalProperties",
	"_MFFlagMailboxVisibilityChangedNotification", "_MFFlagMailboxesMailboxesKey", "_MFFlagMailboxesUnreadCountKey", "_MFGetComparatorFromCompareFunction",
	"_MFHelpAnchorCouldNotCreateMailbox", "_MFHelpAnchorRenameNotSupported", "_MFHelpAnchorTransferFailure", "_MFKVSKeyPrefixFlagName",
	"_MFLibraryConversationsChangedNotification", "_MFLibraryDeletedMailboxesNotification", "_MFLibraryGeneratedSummaryUpdatedNotification",
	"_MFLibraryLoadConversationFlags", "_MFLibraryLoadIncludeConversations", "_MFLibraryLoadIncludeToCCInfo", "_MFLibraryLoadLabels",
	"_MFLibraryLoadMessageGlobalData", "_MFLibraryLoadSender", "_MFLibraryLoadSenderBucketData", "_MFLibraryLoadSubject", "_MFLibraryLoadTo",
	"_MFLibraryMessageBodyTextBecameAvailableNotification", "_MFLibraryMessageDisplayDateDidChangeNotification",
	"_MFLibraryMessageReadLaterDateDidChangeNotification", "_MFLibraryMessagesAddedNotification", "_MFLibraryMessagesCompactedNotification",
	"_MFLibraryMessagesFlagsChangedNotification", "_MFLibraryMessagesGmailLabelsChangedNotification", "_MFLibraryMessagesUpdatedNotification",
	"_MFLibraryRemindMeAlarmDidFireNotification", "_MFMailAccountInitializedMailboxListNotification", "_MFMailAccountNeedsCheckingNotification",
	"_MFMailAccountRemovalFractionCompleteDistributedNotification", "_MFMailAccountWillBeDeletedNotification", "_MFMailAccountsWereAddedNotification",
	"_MFMailAccountsWereRemovedNotification", "_MFMailDataclassPropertyCachePolicy", "_MFMailDataclassPropertyStoreDraftsOnServer",
	"_MFMailDataclassPropertyStoreJunkOnServer", "_MFMailDataclassPropertyStoreSentMessagesOnServer", "_MFMailDataclassPropertyStoreTrashOnServer",
	"_MFMailDropLog", "_MFMailboxChildrenKey", "_MFMailboxDidBecomeInvalidNotification", "_MFMailboxDisplayCountDidChangeNotification",
	"_MFMailboxKeyName", "_MFMailboxPreviousPersistentUIIdentifierKey", "_MFMailboxPublicStatusDidChangeNotification",
	"_MFMailboxUserInfoDidChangeNotification", "_MFMailboxWasRenamedNotification", "_MFMailboxWillBecomeInvalidNotification",
	"_MFMessageRuleNotificationCenterNotification", "_MFMessageSecurityExtensionHasChanged", "_MFMessageStoreDidCloseNotification",
	"_MFMessageStoreDidOpenNotification", "_MFMessageStoreFinishedLoadingNotification", "_MFMessageStoreMessagesAddedNotification",
	"_MFMessageStoreMessagesSnippetHintsUpdatedNotification", "_MFMessageStoreMessagesSnippetsUpdatedNotification",
	"_MFMessageStoreStructureChangedNotification", "_MFMessageThreadPendingTaskID", "_MFNotificationKeyAccount", "_MFNotificationKeyAccountStatus",
	"_MFNotificationKeyAccountStatusDetails", "_MFNotificationKeyAccountType", "_MFNotificationKeyFlags", "_MFNotificationKeyLibraryConversationsRemoved",
	"_MFNotificationKeyLibraryConversationsUpdated", "_MFNotificationKeyLibraryNewConversationsByMessages",
	"_MFNotificationKeyLibraryOldConversationsByMessages", "_MFNotificationKeyMailboxes", "_MFNotificationKeyMessages",
	"_MFNotificationKeyMessagesAddedDuringOpen", "_MFNotificationKeyNewMailboxChildren", "_MFNotificationKeyNotificationCenterActionMessages",
	"_MFNotificationKeyOldMailboxChildren", "_MFNotificationKeyOutOfOfficeEndTime", "_MFNotificationKeyOutOfOfficeError",
	"_MFNotificationKeyOutOfOfficeExternalReply", "_MFNotificationKeyOutOfOfficeInternalReply", "_MFNotificationKeyOutOfOfficeStartTime",
	"_MFNotificationKeyOutOfOfficeState", "_MFNotificationKeyPOPSizeEngineAddedMessages", "_MFNotificationKeyPOPSizeEngineChangedMessages",
	"_MFNotificationKeyPOPSizeEngineDeletedMessages", "_MFNotificationKeyQueryIdentifier", "_MFNotificationKeySelectedMailbox",
	"_MFNotificationKeySizeEngineChangedMailbox", "_MFNotificationKeySizeEngineChangedQuotaName", "_MFNotificationKeySizeEngineNewActivity",
	"_MFNotificationKeySnippetHints", "_MFNotificationKeySnippetsForMessages", "_MFNotificationKeyUserInitiated",
	"_MFOutOfOfficeSettingsErrorNotification", "_MFOutOfOfficeSettingsReceivedNotification", "_MFPOPAccountDeleteMessagesOnServerIntervalDefaultValue",
	"_MFPOPSizeInfoKeyDeleted", "_MFPOPSizeInfoKeyDownloaded", "_MFPOPSizeInfoKeyReceivedDate", "_MFPOPSizeInfoKeySender", "_MFPOPSizeInfoKeySize",
	"_MFPOPSizeInfoKeySubject", "_MFRuleKeyActive", "_MFRuleKeyName", "_MFSMIMEDefaultEncryptOutgoingMessages", "_MFSMIMEDefaultSignOutgoingMessages",
	"_MFSearchedMailboxPreferencesDidChangeNotification", "_MFShowSignaturePopUpPreferencesChangedNotification",
	"_MFSizeEngineDidChangeStatusNotification", "_MFSizeEngineDidUpdateNotification", "_MFSizeEngineEveryQuotaName", "_MFSmartMailboxKeyID",
	"_MFSmartMailboxUserCriteriaCriterionName", "_MFSmartMailboxUserInfoChangedNotification", "_MFSmartMailboxesDidSaveToDiskNotification",
	"_MFSmartMailboxesWillSaveToDiskNotification", "_MFSnippetManagerCalculatedSnippetNotification", "_MFSnippetManagerNotificationKeySkippedMessages",
	"_MFSnippetManagerNotificationKeySnippetForMessage", "_MFSortOrderBlocked", "_MFSortOrderColor", "_MFSortOrderDateReceived", "_MFSortOrderDateSent",
	"_MFSortOrderDisplayDate", "_MFSortOrderFlags", "_MFSortOrderFollowUpDate", "_MFSortOrderLocation", "_MFSortOrderMuted",
	"_MFSortOrderNumberOfAttachments", "_MFSortOrderPriority", "_MFSortOrderReadLaterDate", "_MFSortOrderReadStatus", "_MFSortOrderReceiver",
	"_MFSortOrderSendLaterDate", "_MFSortOrderSender", "_MFSortOrderSize", "_MFSortOrderSubject", "_MFSortOrderUniqueID", "_MFSortOrderVIP",
	"_MFStringKeyActivityFetchingNewMailFormat", "_MFStringKeyAllSignaturesItem", "_MFStringKeyAppendNotAllowedFormat", "_MFStringKeyAppleNewsRuleName",
	"_MFStringKeyCopyOfFormat", "_MFStringKeyErrorTitle", "_MFStringKeyFlagsSpecialMailboxName", "_MFStringKeyIMAPAddingMessages",
	"_MFStringKeyIMAPChangingFlagsTaskName", "_MFStringKeyInvalidRuleTitle", "_MFStringKeyMailboxDisplayFormat", "_MFStringKeyNoOfflineMailboxRenaming",
	"_MFStringKeyNoneMenuItem", "_MFStringKeySaveMessageFailedMessage", "_MFStringKeySendLaterIdentifier", "_MFStringKeySignatureNoneMenuItem",
	"_MFStringKeyVIPSpecialMailboxName", "_MFStringKeyWarningTitle", "_MFStringKeyWritingChangesToDiskFormat", "_MFSyncedFileDidChangeNotification",
	"_MFTopHitsQueryIdentifier", "_MFURLInfoKeyAccount", "_MFURLInfoKeyRelativePath", "_MFVIPSendersDidChangeNotification",
	"_MFWillRefreshAccountStatusNotification", "_OBJC_CLASS_$_MCMessageToMEMessageTransformer", "_OBJC_CLASS_$_MFAccount", "_OBJC_CLASS_$_MFAccountStatus",
	"_OBJC_CLASS_$_MFAccountURLMigrator", "_OBJC_CLASS_$_MFAddressManager", "_OBJC_CLASS_$_MFCategorySubsystem_macOS",
	"_OBJC_CLASS_$_MFConversationCalculator", "_OBJC_CLASS_$_MFCriterion", "_OBJC_CLASS_$_MFCriterionSearchContext", "_OBJC_CLASS_$_MFDefaults",
	"_OBJC_CLASS_$_MFDeliveryAccount", "_OBJC_CLASS_$_MFEMLXUpgrader", "_OBJC_CLASS_$_MFEWSAccount", "_OBJC_CLASS_$_MFEWSDeliveryAccount",
	"_OBJC_CLASS_$_MFEWSSizeEngine", "_OBJC_CLASS_$_MFGlobalBodyFetchContext", "_OBJC_CLASS_$_MFGmailLabelStore", "_OBJC_CLASS_$_MFIMAPAccount",
	"_OBJC_CLASS_$_MFIMAPSizeEngine", "_OBJC_CLASS_$_MFJunkMailFilter", "_OBJC_CLASS_$_MFLegacyAccountStorage", "_OBJC_CLASS_$_MFLibrary",
	"_OBJC_CLASS_$_MFLibraryIMAPStore", "_OBJC_CLASS_$_MFLibraryMessage", "_OBJC_CLASS_$_MFLibraryMessageWriter", "_OBJC_CLASS_$_MFLibraryStore",
	"_OBJC_CLASS_$_MFLibraryUpgrader", "_OBJC_CLASS_$_MFLocalAccount", "_OBJC_CLASS_$_MFMailAccount", "_OBJC_CLASS_$_MFMailDropPreferencesManager",
	"_OBJC_CLASS_$_MFMailbox", "_OBJC_CLASS_$_MFMailboxCountUpdater", "_OBJC_CLASS_$_MFMailboxDirectoryScanner", "_OBJC_CLASS_$_MFMailboxPredictor",
	"_OBJC_CLASS_$_MFMboxDocument", "_OBJC_CLASS_$_MFMessageAddressee", "_OBJC_CLASS_$_MFMessageContext", "_OBJC_CLASS_$_MFMessageCriterion",
	"_OBJC_CLASS_$_MFMessageRouter", "_OBJC_CLASS_$_MFMessageRule", "_OBJC_CLASS_$_MFMessageRuleCriterion", "_OBJC_CLASS_$_MFMessageSortingInformation",
	"_OBJC_CLASS_$_MFMessageSortingValue", "_OBJC_CLASS_$_MFMessageStore", "_OBJC_CLASS_$_MFMessageThread", "_OBJC_CLASS_$_MFMutedMessagesHandler",
	"_OBJC_CLASS_$_MFNeXTMailbox", "_OBJC_CLASS_$_MFPOPAccount", "_OBJC_CLASS_$_MFPOPSizeEngine", "_OBJC_CLASS_$_MFPersistenceManager",
	"_OBJC_CLASS_$_MFPersistenceVersionUpgrader", "_OBJC_CLASS_$_MFPostUserNotificationOperation", "_OBJC_CLASS_$_MFRecoveredMessage",
	"_OBJC_CLASS_$_MFRecoveredStore", "_OBJC_CLASS_$_MFRedundantContentMarkup", "_OBJC_CLASS_$_MFRedundantTextIdentifier", "_OBJC_CLASS_$_MFRemoteStore",
	"_OBJC_CLASS_$_MFRemoteStoreAccount", "_OBJC_CLASS_$_MFRemoteStoreSizeEngine", "_OBJC_CLASS_$_MFSMIMEConfigurationProvider",
	"_OBJC_CLASS_$_MFSMTPAccount", "_OBJC_CLASS_$_MFSearchableIndexInstantAnswersResultsCollector", "_OBJC_CLASS_$_MFSearchableIndexItem_macOS",
	"_OBJC_CLASS_$_MFSearchableIndexManager_macOS", "_OBJC_CLASS_$_MFSearchableIndexQueryFactory_macOS",
	"_OBJC_CLASS_$_MFSearchableIndexTopHitsResultsCollector", "_OBJC_CLASS_$_MFSignature", "_OBJC_CLASS_$_MFSignatureManager",
	"_OBJC_CLASS_$_MFSizeEngine", "_OBJC_CLASS_$_MFSmartMailboxUnreadCountManager", "_OBJC_CLASS_$_MFSnippetCalculator", "_OBJC_CLASS_$_MFSnippetManager",
	"_OBJC_CLASS_$_MFSoundPlayList", "_OBJC_CLASS_$_MFSpecialMailbox", "_OBJC_CLASS_$_MFSyncedFile", "_OBJC_CLASS_$_MFSyncedRulesFile",
	"_OBJC_CLASS_$_MFSyncedSmartMailboxesFile", "_OBJC_CLASS_$_MFUsageCounter", "_OBJC_CLASS_$_MFUserProfileProvider_macOS",
	"_OBJC_CLASS_$_MFVIPSendersController", "_OBJC_CLASS_$_MailFramework", "_OBJC_METACLASS_$_MCMessageToMEMessageTransformer",
	"_OBJC_METACLASS_$_MFAccount", "_OBJC_METACLASS_$_MFAccountStatus", "_OBJC_METACLASS_$_MFAccountURLMigrator", "_OBJC_METACLASS_$_MFAddressManager",
	"_OBJC_METACLASS_$_MFCategorySubsystem_macOS", "_OBJC_METACLASS_$_MFConversationCalculator", "_OBJC_METACLASS_$_MFCriterion",
	"_OBJC_METACLASS_$_MFCriterionSearchContext", "_OBJC_METACLASS_$_MFDefaults", "_OBJC_METACLASS_$_MFDeliveryAccount",
	"_OBJC_METACLASS_$_MFEMLXUpgrader", "_OBJC_METACLASS_$_MFEWSAccount", "_OBJC_METACLASS_$_MFEWSDeliveryAccount", "_OBJC_METACLASS_$_MFEWSSizeEngine",
	"_OBJC_METACLASS_$_MFGlobalBodyFetchContext", "_OBJC_METACLASS_$_MFGmailLabelStore", "_OBJC_METACLASS_$_MFIMAPAccount",
	"_OBJC_METACLASS_$_MFIMAPSizeEngine", "_OBJC_METACLASS_$_MFJunkMailFilter", "_OBJC_METACLASS_$_MFLegacyAccountStorage", "_OBJC_METACLASS_$_MFLibrary",
	"_OBJC_METACLASS_$_MFLibraryIMAPStore", "_OBJC_METACLASS_$_MFLibraryMessage", "_OBJC_METACLASS_$_MFLibraryMessageWriter",
	"_OBJC_METACLASS_$_MFLibraryStore", "_OBJC_METACLASS_$_MFLibraryUpgrader", "_OBJC_METACLASS_$_MFLocalAccount", "_OBJC_METACLASS_$_MFMailAccount",
	"_OBJC_METACLASS_$_MFMailDropPreferencesManager", "_OBJC_METACLASS_$_MFMailbox", "_OBJC_METACLASS_$_MFMailboxCountUpdater",
	"_OBJC_METACLASS_$_MFMailboxDirectoryScanner", "_OBJC_METACLASS_$_MFMailboxPredictor", "_OBJC_METACLASS_$_MFMboxDocument",
	"_OBJC_METACLASS_$_MFMessageAddressee", "_OBJC_METACLASS_$_MFMessageContext", "_OBJC_METACLASS_$_MFMessageCriterion",
	"_OBJC_METACLASS_$_MFMessageRouter", "_OBJC_METACLASS_$_MFMessageRule", "_OBJC_METACLASS_$_MFMessageRuleCriterion",
	"_OBJC_METACLASS_$_MFMessageSortingInformation", "_OBJC_METACLASS_$_MFMessageSortingValue", "_OBJC_METACLASS_$_MFMessageStore",
	"_OBJC_METACLASS_$_MFMessageThread", "_OBJC_METACLASS_$_MFMutedMessagesHandler", "_OBJC_METACLASS_$_MFNeXTMailbox", "_OBJC_METACLASS_$_MFPOPAccount",
	"_OBJC_METACLASS_$_MFPOPSizeEngine", "_OBJC_METACLASS_$_MFPersistenceManager", "_OBJC_METACLASS_$_MFPersistenceVersionUpgrader",
	"_OBJC_METACLASS_$_MFPostUserNotificationOperation", "_OBJC_METACLASS_$_MFRecoveredMessage", "_OBJC_METACLASS_$_MFRecoveredStore",
	"_OBJC_METACLASS_$_MFRedundantContentMarkup", "_OBJC_METACLASS_$_MFRedundantTextIdentifier", "_OBJC_METACLASS_$_MFRemoteStore",
	"_OBJC_METACLASS_$_MFRemoteStoreAccount", "_OBJC_METACLASS_$_MFRemoteStoreSizeEngine", "_OBJC_METACLASS_$_MFSMIMEConfigurationProvider",
	"_OBJC_METACLASS_$_MFSMTPAccount", "_OBJC_METACLASS_$_MFSearchableIndexInstantAnswersResultsCollector",
	"_OBJC_METACLASS_$_MFSearchableIndexItem_macOS", "_OBJC_METACLASS_$_MFSearchableIndexManager_macOS",
	"_OBJC_METACLASS_$_MFSearchableIndexQueryFactory_macOS", "_OBJC_METACLASS_$_MFSearchableIndexTopHitsResultsCollector", "_OBJC_METACLASS_$_MFSignature",
	"_OBJC_METACLASS_$_MFSignatureManager", "_OBJC_METACLASS_$_MFSizeEngine", "_OBJC_METACLASS_$_MFSmartMailboxUnreadCountManager",
	"_OBJC_METACLASS_$_MFSnippetCalculator", "_OBJC_METACLASS_$_MFSnippetManager", "_OBJC_METACLASS_$_MFSoundPlayList",
	"_OBJC_METACLASS_$_MFSpecialMailbox", "_OBJC_METACLASS_$_MFSyncedFile", "_OBJC_METACLASS_$_MFSyncedRulesFile",
	"_OBJC_METACLASS_$_MFSyncedSmartMailboxesFile", "_OBJC_METACLASS_$_MFUsageCounter", "_OBJC_METACLASS_$_MFUserProfileProvider_macOS",
	"_OBJC_METACLASS_$_MFVIPSendersController", "_OBJC_METACLASS_$_MailFramework", "_StringTableAccessibility", "_StringTableAccountInfo",
	"_StringTableAlerts", "_StringTableAssistant", "_StringTableCompose", "_StringTableEncryption", "_StringTableIOErrorWindow",
	"_StringTableLockStealing", "_StringTableMenuItems", "_StringTablePreferences", "_StringTableReadOnlyError", "_StringTableStartup",
	"_SwipeActionDefaultsKey", "_kMFNotificationIdentifierButtonArchive", "_kMFNotificationIdentifierButtonDelete",
	"_kMFNotificationIdentifierButtonMarkAsRead", "_kMFNotificationIdentifierButtonReply", "_kMFUserNotificationKeyMailboxID",
	"_kMFUserNotificationKeyMessageID", "_kMFUserNotificationKeyMessageIDHeaderHash",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"MFAccountEmailAliasesDidChangeNotification", "AccountEmailAliasesDidChange"}, {"MFAccountInfoDidChangeNotification", "AccountInfoDidChange"},
	{"MFAccountMailboxListingDidChangeNotification", "AccountMailboxListingDidChange"},
	{"MFAccountOfflineStatusDidChangeNotification", "AccountOfflineStatusDidChange"},
	{"MFAddressManagerDidLoadNotification", "MFAddressManagerDidLoadNotification"}, {"MFCalendarBundleIdentifier", "com.apple.iCal"},
	{"MFCategoriesForMessagesChangedNotification", "CategoriesForMessagesChanged"}, {"MFCriterionExpressionAllVIPSenders", "AllVIPSenders"},
	{"MFDefaultsKeyAddGmailLabelsToEmlxMinimumID", "AddGmailLabelsToEmlxMinimumID"},
	{"MFDefaultsKeyConversationsNeedCalculating", "ConversationsNeedCalculating"},
	{"MFDefaultsKeyCurrentTransferMailboxURLString", "CurrentTransferMailboxURLString"},
	{"MFDefaultsKeyJunkMailEvaluationAfterRules", "junkMailEvaluationAfterRules"}, {"MFDefaultsKeyJunkMailTrustHeaders", "junkMailTrustHeaders"},
	{"MFDefaultsKeySQLiteDatabaseIsCorrupted", "MFSQLiteDatabaseIsCorruptedKey"},
	{"MFDefaultsKeySignaturePlacedAboveQuotedText", "SignaturePlacedAboveQuotedText"},
	{"MFDefaultsKeySignatureSelectionFromComposeAccessoryView", "SignatureSelectedFromAccessoryView"},
	{"MFDeletePOPMessagesCompletedNotification", "DeletePOPMessagesCompleted"}, {"MFDeletePOPMessagesStartedNotification", "DeletePOPMessagesStarted"},
	{"MFDeliveryAccountsDidChangeNotification", "DeliveryAccountsDidChange"}, {"MFDidRefreshAccountStatusNotification", "MFDidRefreshAccountStatus"},
	{"MFDidUpdateAccountStatusNotification", "MFDidUpdateAccountStatus"}, {"MFDirectoryNameMailboxData", "Data"}, {"MFDirectoryNameMessages", "Messages"},
	{"MFFavoritesKeyFavorites", "Favorites"}, {"MFFavoritesKeyFavoritesMailboxAccountURLString", "MailboxUidAccountURLString"},
	{"MFFavoritesKeyFavoritesMailboxIsContainer", "MailboxUidIsContainer"}, {"MFFavoritesKeyFavoritesMailboxIsPreferredSelection", "IsPrefferedSelection"},
	{"MFFavoritesKeyFavoritesMailboxName", "MailboxUidName"}, {"MFFavoritesKeyFavoritesMailboxPersistentIdentifier", "MailboxUidPersistentIdentifier"},
	{"MFFavoritesKeyFavoritesMailboxType", "MailboxUidType"},
	{"MFFavoritesKeyFavoritesSelectedSubmailboxPersistentIdentifier", "SelectedSubMailboxPersistentIdentifier"},
	{"MFFavoritesKeyFavoritesVersion", "FavoritesVersion"}, {"MFFileNameEnvelopeIndex", "Envelope Index"},
	{"MFFileNameFlagMailboxesProperties", "FlagMailboxes.plist"}, {"MFFileNameSmartMailboxesLocalProperties", "SmartMailboxesLocalProperties.plist"},
	{"MFFlagMailboxVisibilityChangedNotification", "FlagMailboxVisibilityChanged"}, {"MFFlagMailboxesMailboxesKey", "mailboxes"},
	{"MFFlagMailboxesUnreadCountKey", "MailboxUnreadCount"}, {"MFHelpAnchorCouldNotCreateMailbox", "mlhlp1021"},
	{"MFHelpAnchorRenameNotSupported", "mlhlp1024"}, {"MFHelpAnchorTransferFailure", "mlhlp1000"}, {"MFKVSKeyPrefixFlagName", "FlagName_"},
	{"MFLibraryConversationsChangedNotification", "LibraryConversationsChangedNotification"},
	{"MFLibraryDeletedMailboxesNotification", "LibraryDeletedMailboxesNotification"},
	{"MFLibraryGeneratedSummaryUpdatedNotification", "LibraryGeneratedSummaryUpdatedNotification"},
	{"MFLibraryMessageBodyTextBecameAvailableNotification", "LibraryMessageBodyTextBecameAvailableNotification"},
	{"MFLibraryMessageDisplayDateDidChangeNotification", "MFLibraryMessageDisplayDateDidChange"},
	{"MFLibraryMessageReadLaterDateDidChangeNotification", "MFLibraryMessageReadLaterDateDidChange"},
	{"MFLibraryMessagesAddedNotification", "LibraryMessagesAddedNotification"},
	{"MFLibraryMessagesCompactedNotification", "LibraryMessagesCompactedNotification"},
	{"MFLibraryMessagesFlagsChangedNotification", "LibraryMessagesFlagsChangedNotification"},
	{"MFLibraryMessagesGmailLabelsChangedNotification", "LibraryMessagesGmailLabelsChangedNotification"},
	{"MFLibraryMessagesUpdatedNotification", "LibraryMessagesUpdatedNotification"},
	{"MFLibraryRemindMeAlarmDidFireNotification", "MFLibraryRemindMeAlarmDidFire"},
	{"MFMailAccountInitializedMailboxListNotification", "MailAccountInitializedMailboxList"},
	{"MFMailAccountNeedsCheckingNotification", "MailAccountNeedsCheckingNotification"},
	{"MFMailAccountRemovalFractionCompleteDistributedNotification", "MFMailAccountRemovalFractionCompleteDistributedNotification"},
	{"MFMailAccountWillBeDeletedNotification", "MailAccountWillBeDeletedNotification"}, {"MFMailAccountsWereAddedNotification", "AccountsWereAdded"},
	{"MFMailAccountsWereRemovedNotification", "AccountsWereRemoved"}, {"MFMailDataclassPropertyCachePolicy", "CachePolicy"},
	{"MFMailDataclassPropertyStoreDraftsOnServer", "StoreDraftsOnServer"}, {"MFMailDataclassPropertyStoreJunkOnServer", "StoreJunkOnServer"},
	{"MFMailDataclassPropertyStoreSentMessagesOnServer", "StoreSentMessagesOnServer"}, {"MFMailDataclassPropertyStoreTrashOnServer", "StoreTrashOnServer"},
	{"MFMailboxChildrenKey", "MailboxChildren"}, {"MFMailboxDidBecomeInvalidNotification", "MailboxUidDidBecomeInvalidNotification"},
	{"MFMailboxDisplayCountDidChangeNotification", "MailboxDisplayCountDidChange"}, {"MFMailboxKeyName", "MailboxName"},
	{"MFMailboxPreviousPersistentUIIdentifierKey", "MFMailboxPreviousPersistentUIIdentifierKey"},
	{"MFMailboxPublicStatusDidChangeNotification", "MailboxPublicStatusDidChange"}, {"MFMailboxUserInfoDidChangeNotification", "MailboxUserInfoDidChange"},
	{"MFMailboxWasRenamedNotification", "MailboxUidWasRenamedNotification"},
	{"MFMailboxWillBecomeInvalidNotification", "MailboxUidWillBecomeInvalidNotification"},
	{"MFMessageRuleNotificationCenterNotification", "MailRuleNotificationCenterAction"},
	{"MFMessageSecurityExtensionHasChanged", "MFMessageSecurityExtensionHasChanged"}, {"MFMessageStoreDidCloseNotification", "MessageStoreDidClose"},
	{"MFMessageStoreDidOpenNotification", "MessageStoreDidOpen"}, {"MFMessageStoreFinishedLoadingNotification", "MessageStoreFinishedLoading"},
	{"MFMessageStoreMessagesAddedNotification", "MessageStoreMessagesAdded"},
	{"MFMessageStoreMessagesSnippetHintsUpdatedNotification", "MessageStoreMessagesSnippetHintsUpdated"},
	{"MFMessageStoreMessagesSnippetsUpdatedNotification", "MessageStoreMessagesSnippetsUpdated"},
	{"MFMessageStoreStructureChangedNotification", "MessageStoreStructureChanged"}, {"MFMessageThreadPendingTaskID", "MFMessageThreadPendingTaskID"},
	{"MFNotificationKeyAccount", "Account"}, {"MFNotificationKeyAccountStatus", "AccountStatus"},
	{"MFNotificationKeyAccountStatusDetails", "AccountStatusDetails"}, {"MFNotificationKeyAccountType", "AccountType"},
	{"MFNotificationKeyFlags", "flags"}, {"MFNotificationKeyLibraryConversationsRemoved", "LibraryConversationsRemovedKey"},
	{"MFNotificationKeyLibraryConversationsUpdated", "LibraryConversationsUpdatedKey"},
	{"MFNotificationKeyLibraryNewConversationsByMessages", "LibraryNewConversationsByMessagesKey"},
	{"MFNotificationKeyLibraryOldConversationsByMessages", "LibraryOldConversationsByMessagesKey"}, {"MFNotificationKeyMailboxes", "mailboxes"},
	{"MFNotificationKeyMessages", "Messages"}, {"MFNotificationKeyMessagesAddedDuringOpen", "MessageStoreMessagesAddedDuringOpen"},
	{"MFNotificationKeyNewMailboxChildren", "NewMailboxChildrenKey"},
	{"MFNotificationKeyNotificationCenterActionMessages", "MailRuleNotificationCenterActionMessages"},
	{"MFNotificationKeyOldMailboxChildren", "OldMailboxChildrenKey"}, {"MFNotificationKeyOutOfOfficeEndTime", "MFOutOfOfficeSettingsEndTime"},
	{"MFNotificationKeyOutOfOfficeError", "MFOutOfOfficeSettingsError"},
	{"MFNotificationKeyOutOfOfficeExternalReply", "MFOutOfOfficeSettingsExternalReply"},
	{"MFNotificationKeyOutOfOfficeInternalReply", "MFOutOfOfficeSettingsInternalReply"},
	{"MFNotificationKeyOutOfOfficeStartTime", "MFOutOfOfficeSettingsStartTime"}, {"MFNotificationKeyOutOfOfficeState", "MFOutOfOfficeSettingsOofState"},
	{"MFNotificationKeyPOPSizeEngineAddedMessages", "POPSizeEngineAddedMessages"},
	{"MFNotificationKeyPOPSizeEngineChangedMessages", "POPSizeEngineChangedMessages"},
	{"MFNotificationKeyPOPSizeEngineDeletedMessages", "POPSizeEngineDeletedMessages"}, {"MFNotificationKeyQueryIdentifier", "queryIdentifier"},
	{"MFNotificationKeySelectedMailbox", "SelectedMailboxKey"}, {"MFNotificationKeySizeEngineChangedMailbox", "SizeEngineChangedMailbox"},
	{"MFNotificationKeySizeEngineChangedQuotaName", "SizeEngineChangedQuotaName"}, {"MFNotificationKeySizeEngineNewActivity", "SizeEngineNewActivity"},
	{"MFNotificationKeySnippetHints", "snippetHints"}, {"MFNotificationKeySnippetsForMessages", "MessageStoreMessageSnippetsForMessagesKey"},
	{"MFNotificationKeyUserInitiated", "UserInitiated"}, {"MFOutOfOfficeSettingsErrorNotification", "MFOutOfOfficeSettingsErrorNotification"},
	{"MFOutOfOfficeSettingsReceivedNotification", "MFOutOfOfficeSettingsReceivedNotification"}, {"MFPOPSizeInfoKeyDeleted", "deleted"},
	{"MFPOPSizeInfoKeyDownloaded", "downloaded"}, {"MFPOPSizeInfoKeyReceivedDate", "received_date"}, {"MFPOPSizeInfoKeySender", "sender"},
	{"MFPOPSizeInfoKeySize", "size"}, {"MFPOPSizeInfoKeySubject", "subject"}, {"MFRuleKeyActive", "Active"}, {"MFRuleKeyName", "RuleName"},
	{"MFSMIMEDefaultEncryptOutgoingMessages", "EncryptOutgoingMessages"}, {"MFSMIMEDefaultSignOutgoingMessages", "SignOutgoingMessages"},
	{"MFSearchedMailboxPreferencesDidChangeNotification", "SearchedMailboxPreferencesDidChange"},
	{"MFShowSignaturePopUpPreferencesChangedNotification", "ShowSignaturePopUpPreferencesChanged"},
	{"MFSizeEngineDidChangeStatusNotification", "SizeEngineDidChangeStatusNotification"},
	{"MFSizeEngineDidUpdateNotification", "SizeEngineDidUpdateNotification"}, {"MFSizeEngineEveryQuotaName", "SizeEngineEveryQuotaName"},
	{"MFSmartMailboxKeyID", "MailboxID"}, {"MFSmartMailboxUserCriteriaCriterionName", "user criteria"},
	{"MFSmartMailboxUserInfoChangedNotification", "SmartMailboxUserInfoChangedNotification"},
	{"MFSmartMailboxesDidSaveToDiskNotification", "SmartMailboxesDidSaveToDiskNotification"},
	{"MFSmartMailboxesWillSaveToDiskNotification", "SmartMailboxesWillSaveToDiskNotification"},
	{"MFSnippetManagerCalculatedSnippetNotification", "MFSnippetManagerCalculatedSnippetNotification"},
	{"MFSnippetManagerNotificationKeySkippedMessages", "MFSnippetManagerNotificationKeySkippedMessages"},
	{"MFSnippetManagerNotificationKeySnippetForMessage", "MFSnippetManagerNotificationKeySnippetForMessage"}, {"MFSortOrderBlocked", "isblocked"},
	{"MFSortOrderColor", "color"}, {"MFSortOrderDateReceived", "received-date"}, {"MFSortOrderDateSent", "sent-date"},
	{"MFSortOrderDisplayDate", "display-date"}, {"MFSortOrderFlags", "flags"}, {"MFSortOrderFollowUpDate", "follow-up-date"},
	{"MFSortOrderLocation", "location"}, {"MFSortOrderMuted", "ismuted"}, {"MFSortOrderNumberOfAttachments", "size"}, {"MFSortOrderPriority", "priority"},
	{"MFSortOrderReadLaterDate", "read-later-date"}, {"MFSortOrderReadStatus", "readstatus"}, {"MFSortOrderReceiver", "to"},
	{"MFSortOrderSendLaterDate", "send-later-date"}, {"MFSortOrderSender", "from"}, {"MFSortOrderSize", "bytes"}, {"MFSortOrderSubject", "subject"},
	{"MFSortOrderUniqueID", "library-id"}, {"MFSortOrderVIP", "isvip"}, {"MFStringKeyActivityFetchingNewMailFormat", "ActivityFetchingNewMailFormat"},
	{"MFStringKeyAllSignaturesItem", "AllSignaturesItem"}, {"MFStringKeyAppendNotAllowedFormat", "AppendNotAllowedFormat%1$@"},
	{"MFStringKeyAppleNewsRuleName", "AppleNewsRuleName"}, {"MFStringKeyCopyOfFormat", "CopyOfFormat%1$@"}, {"MFStringKeyErrorTitle", "ErrorTitle"},
	{"MFStringKeyFlagsSpecialMailboxName", "FlagsSpecialMailboxName"}, {"MFStringKeyIMAPAddingMessages", "IMAPAddingMessages"},
	{"MFStringKeyIMAPChangingFlagsTaskName", "IMAPChangingFlagsTaskName"}, {"MFStringKeyInvalidRuleTitle", "InvalidRuleTitle"},
	{"MFStringKeyMailboxDisplayFormat", "MailboxDisplayFormat%1$@%2$@"}, {"MFStringKeyNoOfflineMailboxRenaming", "NoOfflineMailboxRenaming"},
	{"MFStringKeyNoneMenuItem", "NoneMenuItem"}, {"MFStringKeySaveMessageFailedMessage", "SaveMessageFailedMessage"},
	{"MFStringKeySendLaterIdentifier", "Send Later"}, {"MFStringKeySignatureNoneMenuItem", "SignatureNoneMenuItem"},
	{"MFStringKeyVIPSpecialMailboxName", "VIPSpecialMailboxName"}, {"MFStringKeyWarningTitle", "WarningTitle"},
	{"MFStringKeyWritingChangesToDiskFormat", "WritingChangesToDiskFormat"}, {"MFSyncedFileDidChangeNotification", "MFSyncedFileDidChange"},
	{"MFTopHitsQueryIdentifier", "topHitsQuery"}, {"MFURLInfoKeyAccount", "Account"}, {"MFURLInfoKeyRelativePath", "RelativePath"},
	{"MFVIPSendersDidChangeNotification", "VIPSendersDidChange"}, {"MFWillRefreshAccountStatusNotification", "MFWillRefreshAccountStatus"},
	{"StringTableAccessibility", "Accessibility"}, {"StringTableAccountInfo", "AccountInfoStrings"}, {"StringTableAlerts", "Alerts"},
	{"StringTableAssistant", "Assistant"}, {"StringTableCompose", "Compose"}, {"StringTableEncryption", "Encryption"},
	{"StringTableIOErrorWindow", "IOErrorWindow"}, {"StringTableLockStealing", "LockStealing"}, {"StringTableMenuItems", "MenuItems"},
	{"StringTablePreferences", "Preferences"}, {"StringTableReadOnlyError", "ReadOnlyError"}, {"StringTableStartup", "Startup"},
	{"SwipeActionDefaultsKey", "SwipeAction"}, {"kMFNotificationIdentifierButtonArchive", "com.apple.mail.archiveButton"},
	{"kMFNotificationIdentifierButtonDelete", "com.apple.mail.deleteButton"},
	{"kMFNotificationIdentifierButtonMarkAsRead", "com.apple.mail.markAsReadButton"},
	{"kMFNotificationIdentifierButtonReply", "com.apple.mail.replyButton"}, {"kMFUserNotificationKeyMailboxID", "mailboxID"},
	{"kMFUserNotificationKeyMessageID", "messageID"}, {"kMFUserNotificationKeyMessageIDHeaderHash", "messageIDHeaderHash"},
};

static const char *const kFunctions[] = {
	"MFAttachmentTypeForUTType", "MFCompareFunctionForSortOrder", "MFGetComparatorFromCompareFunction", "MFMailDropLog",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 81,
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
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/Email.framework/") && ends_with(nm, "/Email")) ++has_ext;
				else if (strstr(nm, "/EmailDaemon.framework/") && ends_with(nm, "/EmailDaemon")) ++has_ext;
				else if (strstr(nm, "/MailCore.framework/") && ends_with(nm, "/MailCore")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 6 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 3 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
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
	{"MFCategorySubsystem_macOS", "EDCategorySubsystem"},
	{"MFDeliveryAccount", "MFAccount"},
	{"MFEWSAccount", "MFRemoteStoreAccount"},
	{"MFEWSDeliveryAccount", "MFDeliveryAccount"},
	{"MFEWSSizeEngine", "MFRemoteStoreSizeEngine"},
	{"MFGmailLabelStore", "MFLibraryStore"},
	{"MFIMAPAccount", "MFRemoteStoreAccount"},
	{"MFIMAPSizeEngine", "MFRemoteStoreSizeEngine"},
	{"MFLibraryIMAPStore", "MFRemoteStore"},
	{"MFLibraryMessage", "MCMessage"},
	{"MFLibraryStore", "MFMessageStore"},
	{"MFLocalAccount", "MFMailAccount"},
	{"MFMailAccount", "MFAccount"},
	{"MFMessageCriterion", "MFCriterion"},
	{"MFMessageRuleCriterion", "MFMessageCriterion"},
	{"MFMessageThread", "MCMessage"},
	{"MFNeXTMailbox", "MFMboxDocument"},
	{"MFPOPAccount", "MFMailAccount"},
	{"MFPOPSizeEngine", "MFSizeEngine"},
	{"MFPostUserNotificationOperation", "NSOperation"},
	{"MFRecoveredMessage", "MCMessage"},
	{"MFRecoveredStore", "MFMessageStore"},
	{"MFRemoteStore", "MFLibraryStore"},
	{"MFRemoteStoreAccount", "MFMailAccount"},
	{"MFRemoteStoreSizeEngine", "MFSizeEngine"},
	{"MFSMTPAccount", "MFDeliveryAccount"},
	{"MFSearchableIndexItem_macOS", "EDSearchableIndexItem"},
	{"MFSearchableIndexManager_macOS", "EDSearchableIndexManager"},
	{"MFSpecialMailbox", "MFMailbox"},
	{"MFSyncedRulesFile", "MFSyncedFile"},
	{"MFSyncedSmartMailboxesFile", "MFSyncedFile"},
	{"MFUserProfileProvider_macOS", "EMUserProfileProvider"},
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
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"mfPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"mfPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"mfPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"mfPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"mfClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"mfClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"mfClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"mfClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

/* Neither can be copied: NSCopying is not implemented. */
static int plainAgentDeallocs;

@interface PlainAgent : NSObject @end
@implementation PlainAgent
- (void)dealloc { ++plainAgentDeallocs; [super dealloc]; }
@end
@interface AgentApplication : NSApplication @end
@implementation AgentApplication @end

/* Mail passes its application object as the user agent. The application case needs a display. */
static int check_user_agent(id framework)
{
	int f = 0;
	plainAgentDeallocs = 0;
	PlainAgent *plain = [PlainAgent new];
	[framework setUserAgent:plain];
	[plain release];
	@autoreleasepool {
		if ([framework userAgent] != plain) { fprintf(stderr, "FAIL userAgent plain object\n"); ++f; }
	}
	if (plainAgentDeallocs != 0) { fprintf(stderr, "FAIL userAgent is not retained\n"); ++f; }
	[framework setUserAgent:nil];
	if (plainAgentDeallocs != 1) { fprintf(stderr, "FAIL userAgent is not released: %d\n", plainAgentDeallocs); ++f; }
	if (getenv("DISPLAY") || getenv("WAYLAND_DISPLAY")) {
		id application = [AgentApplication sharedApplication];
		[framework setUserAgent:application];
		if (![application isKindOfClass:[AgentApplication class]] || [framework userAgent] != application) { fprintf(stderr, "FAIL userAgent application object\n"); ++f; }
		printf("userAgent cases run: plain object, application object\n");
	} else {
		printf("userAgent cases run: plain object (application object skipped: no display)\n");
	}
	return f;
}

static int check_mail_start(void)
{
	int f = 0;
	Class special = NSClassFromString(@"MFSpecialMailbox"), mailbox = NSClassFromString(@"MFMailbox");
	Class persistence = NSClassFromString(@"MFPersistenceManager"), index = NSClassFromString(@"MFSearchableIndexManager_macOS");
	Class account = NSClassFromString(@"MFMailAccount"), vip = NSClassFromString(@"MFVIPSendersController");
	if (![mailbox instancesRespondToSelector:@selector(extendedDisplayName)] ||
	    ![mailbox instancesRespondToSelector:@selector(numberOfSortedChildrenHidingGmail:)] ||
	    ![mailbox instancesRespondToSelector:@selector(copyWithZone:)] ||
	    ![account respondsToSelector:@selector(accountsInitializingMailboxList)] ||
	    ![persistence respondsToSelector:@selector(mailDataSupportDirectoryURL)] ||
	    ![index respondsToSelector:@selector(searchableIndexBundleID)] || ![vip instancesRespondToSelector:@selector(vipManager)]) {
		fprintf(stderr, "FAIL no start methods\n"); return 1;
	}
	MFSpecialMailbox *inbox = [special inboxMailbox];
	MFMailbox *stored = [[mailbox alloc] initWithDictionaryRepresentation:@{MFMailboxKeyName: @"Smart", MFMailboxChildrenKey: @[@{}, @{}]} copyUUID:NO];
	if (![[inbox extendedDisplayName] isEqual:[inbox displayName]] || ![[stored extendedDisplayName] isEqual:@"Smart"] ||
	    [inbox numberOfSortedChildrenHidingGmail:YES] != 0 || [stored numberOfSortedChildrenHidingGmail:YES] != 2) {
		fprintf(stderr, "FAIL mailbox answers at start\n"); ++f;
	}
	[stored release];
	id key = [[inbox copy] autorelease];
	if (![mailbox conformsToProtocol:@protocol(NSCopying)] || key != inbox ||
	    ![[@{inbox: @"Inbox"} objectForKey:inbox] isEqual:@"Inbox"]) {
		fprintf(stderr, "FAIL a mailbox as a dictionary key\n"); ++f;
	}
	MFLocalAccount *localAccount = [NSClassFromString(@"MFLocalAccount") localAccount];
	NSString *alias = @"unset", *aliasAddress = @"unset";
	if (![localAccount respondsToSelector:@selector(getDefaultEmailAliasDisplayName:emailAddress:)] ||
	    ![[localAccount displayName] isEqual:@"On This Computer"] ||
	    [localAccount getDefaultEmailAliasDisplayName:&alias emailAddress:&aliasAddress] || alias != nil || aliasAddress != nil ||
	    [localAccount getDefaultEmailAliasDisplayName:NULL emailAddress:NULL]) {
		fprintf(stderr, "FAIL the local account\n"); ++f;
	}
	// The first argument, the account, is left out, whether it is nil or not.
	NSString *format = [[NSClassFromString(@"MailFramework") bundle] localizedStringForKey:MFStringKeyMailboxDisplayFormat value:nil table:@"MailFramework"];
	if ([format isEqual:MFStringKeyMailboxDisplayFormat] ||
	    ![[NSString stringWithFormat:format, (NSString *)nil, @"Inbox"] isEqual:@"Inbox"] ||
	    ![[NSString stringWithFormat:format, @"Account", @"Inbox"] isEqual:@"Inbox"] ||
	    ![[NSString localizedStringWithFormat:format, (NSString *)nil, @"Inbox"] isEqual:@"Inbox"]) {
		fprintf(stderr, "FAIL mailbox display format\n"); ++f;
	}
	id manager = [[vip sharedInstance] vipManager];
	if (![[[persistence mailDataSupportDirectoryURL] path] hasSuffix:@"/Library/Mail/MailData"] ||
	    ![[index searchableIndexBundleID] isEqual:@"com.apple.mail"] || [[account accountsInitializingMailboxList] count] != 0 ||
	    ![manager isKindOfClass:NSClassFromString(@"EMVIPManager")] ||
	    manager != [[[NSClassFromString(@"EMDaemonInterface") new] autorelease] vipManager]) {
		fprintf(stderr, "FAIL answers at start\n"); ++f;
	}
	NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
	[defaults setBool:YES forKey:@"autosaveWindows"];
	if (![defaults respondsToSelector:@selector(autosaveWindows)] || ![defaults autosaveWindows]) { fprintf(stderr, "FAIL autosaveWindows\n"); ++f; }
	[defaults removeObjectForKey:@"autosaveWindows"];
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
		id made = [NSClassFromString(@"MFMailbox") alloc];
		if ([made performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil] != made || [made performSelector:NSSelectorFromString(@"initialDarlingTest")]) { fprintf(stderr, "FAIL unknown initializer\n"); ++f; }
		[made release];
		id operation = [[NSClassFromString(@"MFPostUserNotificationOperation") alloc] performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil];
		if (![operation isKindOfClass:NSOperation.class] || ![operation isReady]) { fprintf(stderr, "FAIL unknown initializer of an operation\n"); ++f; }
		[operation release];
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		if (MFLibraryLoadConversationFlags != 32 || MFLibraryLoadIncludeConversations != 32768 || MFLibraryLoadIncludeToCCInfo != 262144 || MFLibraryLoadLabels != 16 || MFLibraryLoadMessageGlobalData != 1048576 || MFLibraryLoadSender != 4 || MFLibraryLoadSenderBucketData != 2097152 || MFLibraryLoadSubject != 2 || MFLibraryLoadTo != 8 || MFPOPAccountDeleteMessagesOnServerIntervalDefaultValue != 7) { fprintf(stderr, "FAIL C constants\n"); ++f; }
		for (NSArray *shared in @[@[@"MFLibrary", @"defaultLibrary"], @[@"MFDefaults", @"sharedInstance"], @[@"MFSignatureManager", @"sharedInstance"], @[@"MFLocalAccount", @"localAccount"], @[@"MFSnippetManager", @"sharedInstance"], @[@"MFUserProfileProvider_macOS", @"defaultProvider"], @[@"MFVIPSendersController", @"sharedInstance"]]) {
			Class cls = NSClassFromString(shared[0]); id object = [cls performSelector:NSSelectorFromString(shared[1])];
			if (![object isKindOfClass:cls] || object != [cls performSelector:NSSelectorFromString(shared[1])]) { fprintf(stderr, "FAIL shared %s\n", [shared[0] UTF8String]); ++f; }
		}
		Class special = NSClassFromString(@"MFSpecialMailbox");
		NSMutableSet *mailboxes = [NSMutableSet set];
		NSMutableSet *types = [NSMutableSet setWithObject:@0];
		for (NSString *name in @[@"inboxMailbox", @"outboxMailbox", @"draftsMailbox", @"sentMessagesMailbox", @"junkMailbox", @"trashMailbox", @"archiveMailbox", @"flagsMailbox", @"VIPSendersMailbox", @"readLaterMailbox", @"followUpMailbox", @"sendLaterMailbox"]) {
			id mailbox = [special performSelector:NSSelectorFromString(name)]; NSValue *pointer = [NSValue valueWithNonretainedObject:mailbox];
			if (![mailbox isKindOfClass:special] || [mailboxes containsObject:pointer] || mailbox != [special performSelector:NSSelectorFromString(name)]) { fprintf(stderr, "FAIL special mailbox %s\n", name.UTF8String); ++f; }
			[mailboxes addObject:pointer];
			NSString *title = [mailbox displayName], *identifier = [mailbox persistentUIIdentifier];
			if (!title.length || [mailboxes containsObject:title] || !identifier.length || [mailboxes containsObject:identifier] || ![title isEqual:[mailbox displayNameUsingAccountNameIfSpecial:NO allowOrphanedAlertString:NO]]) { fprintf(stderr, "FAIL name of %s\n", name.UTF8String); ++f; }
			if (title && identifier) [mailboxes addObjectsFromArray:@[title, identifier]];
			if (![mailbox isSpecialMailbox] || [mailbox isDraftsMailbox] != [name isEqual:@"draftsMailbox"] || [mailbox isOutbox] != [name isEqual:@"outboxMailbox"] || [mailbox isSentMailbox] != [name isEqual:@"sentMessagesMailbox"] || [mailbox selfOrOnlyVisibleChildHidingGmail:YES] != mailbox) { fprintf(stderr, "FAIL kind of %s\n", name.UTF8String); ++f; }
			NSNumber *type = @([mailbox mailboxType]);
			if ([types containsObject:type] || [(MFSpecialMailbox *)mailbox type] != [mailbox mailboxType] || ![mailbox isAccountActive]) { fprintf(stderr, "FAIL type or account of %s\n", name.UTF8String); ++f; }
			[types addObject:type];
		}
		NSArray *addrs = [MFMailAccount allEmailAddressesIncludingDisplayName:YES];
		NSArray *allAccs = [MFMailAccount mailAccounts], *actAccs = [MFMailAccount activeAccounts];
		NSArray *trashBoxes = [MFMailAccount trashMailboxes], *junkBoxes = [MFMailAccount junkMailboxes];
		if (![addrs isKindOfClass:[NSArray class]] || [addrs count] != 0 ||
		    ![MFMailAccount respondsToSelector:@selector(mailAccounts)] ||
		    ![MFMailAccount respondsToSelector:@selector(activeAccounts)] ||
		    ![MFMailAccount respondsToSelector:@selector(trashMailboxes)] ||
		    ![MFMailAccount respondsToSelector:@selector(junkMailboxes)] ||
		    ![MFMailAccount respondsToSelector:@selector(haveAccountsBeenConfigured)] ||
		    ![MFMailAccount respondsToSelector:@selector(completeDeferredAccountInitialization)] ||
		    ![allAccs isKindOfClass:[NSArray class]] || [allAccs count] != 0 ||
		    ![actAccs isKindOfClass:[NSArray class]] || [actAccs count] != 0 ||
		    ![trashBoxes isKindOfClass:[NSArray class]] || [trashBoxes count] != 0 ||
		    ![junkBoxes isKindOfClass:[NSArray class]] || [junkBoxes count] != 0 ||
		    [MFMailAccount haveAccountsBeenConfigured] ||
		    ![MFMailAccount respondsToSelector:@selector(accountContainingEmailAddress:)] ||
		    [MFMailAccount accountContainingEmailAddress:@"user@example.com"] != nil ||
		    ![MFMailAccount respondsToSelector:@selector(preferredEmailAddressToReplyToMessage:)] ||
		    [MFMailAccount preferredEmailAddressToReplyToMessage:nil] != nil ||
		    ![MFMailAccount respondsToSelector:@selector(refreshAllEmailAliases)] ||
		    ![MFMailbox respondsToSelector:@selector(mailboxWithIdentifier:)] ||
		    [MFMailbox mailboxWithIdentifier:@"unknown"] != nil) {
			fprintf(stderr, "FAIL compose mail helpers\n"); ++f;
		}
		[MFMailAccount completeDeferredAccountInitialization];
		[MFMailAccount refreshAllEmailAliases];
		if (![MailFramework respondsToSelector:@selector(setUserAgent:)] ||
		    ![MailFramework respondsToSelector:@selector(userAgent)] ||
		    ![MailFramework respondsToSelector:@selector(bundle)]) {
			fprintf(stderr, "FAIL MailFramework selectors missing\n"); ++f;
		} else {
			if ([MailFramework userAgent] != nil) { fprintf(stderr, "FAIL MailFramework initial userAgent\n"); ++f; }
			f += check_user_agent([MailFramework class]);
			[MailFramework setUserAgent:nil];
			if ([MailFramework userAgent] != nil) { fprintf(stderr, "FAIL MailFramework userAgent clear\n"); ++f; }
			NSBundle *b = [MailFramework bundle];
			if (![b isKindOfClass:[NSBundle class]] || b != [NSBundle bundleForClass:[MailFramework class]]) {
				fprintf(stderr, "FAIL MailFramework bundle\n"); ++f;
			}
		}
		MFDefaults *defs = [MFDefaults sharedInstance];
		if (![defs respondsToSelector:@selector(composeMode)] || [defs composeMode] != 1) {
			fprintf(stderr, "FAIL MFDefaults composeMode default\n"); ++f;
		}
		[defs setComposeMode:0];
		if ([defs composeMode] != 0) { fprintf(stderr, "FAIL MFDefaults setComposeMode:\n"); ++f; }
		[defs setComposeMode:1];
		MFSignatureManager *sigMgr = [MFSignatureManager sharedInstance];
		if (![sigMgr respondsToSelector:@selector(numberOfSignatures)] ||
		    ![sigMgr respondsToSelector:@selector(showComposeAccessoryView)] ||
		    ![sigMgr respondsToSelector:@selector(defaultSignatureForAccount:)] ||
		    ![sigMgr respondsToSelector:@selector(configurePopUpButton:forAccount:defaultSignature:selectionMethod:showAccount:)] ||
		    [sigMgr numberOfSignatures] != 0 ||
		    [sigMgr showComposeAccessoryView] ||
		    [sigMgr defaultSignatureForAccount:[MFLocalAccount localAccount]] != nil) {
			fprintf(stderr, "FAIL MFSignatureManager helpers\n"); ++f;
		}
		[sigMgr configurePopUpButton:nil forAccount:nil defaultSignature:nil selectionMethod:0 showAccount:NO];
		MFLocalAccount *local = [MFLocalAccount localAccount];
		MFMailbox *root1 = nil, *root2 = nil;
		@autoreleasepool {
			root1 = [local rootMailbox];
			root2 = [local rootMailbox];
		}
		if (![[local identifier] isEqualToString:@"LocalAccountId"] ||
		    !root1 || root1 != root2 || ![root1 isKindOfClass:[MFMailbox class]] || ![local isAccountActive]) {
			fprintf(stderr, "FAIL MFLocalAccount identifier/rootMailbox\n"); ++f;
		}
		MFSpecialMailbox *inbox = [MFSpecialMailbox inboxMailbox];
		NSMutableArray *mc1 = nil, *mc2 = nil;
		@autoreleasepool {
			mc1 = [inbox mutableCopyOfChildren];
			mc2 = [inbox mutableCopyOfChildrenIncludingHiddenChildren:YES hidingGmail:YES];
		}
		__block int enumCalls = 0;
		[inbox enumerateVisibleChildrenHidingGmail:YES usingBlock:^(__unused id child, __unused NSUInteger idx, __unused BOOL *stop) { ++enumCalls; }];
		if (![inbox respondsToSelector:@selector(account)] ||
		    ![inbox respondsToSelector:@selector(children)] ||
		    ![inbox respondsToSelector:@selector(mutableCopyOfChildren)] ||
		    ![inbox respondsToSelector:@selector(mutableCopyOfChildrenIncludingHiddenChildren:hidingGmail:)] ||
		    ![inbox respondsToSelector:@selector(displayCount)] ||
		    ![inbox respondsToSelector:@selector(hasMessages)] ||
		    ![inbox respondsToSelector:@selector(isPlaceholder)] ||
		    ![inbox respondsToSelector:@selector(isSpotlightMailbox)] ||
		    ![inbox respondsToSelector:@selector(parent)] ||
		    ![inbox respondsToSelector:@selector(accountRelativePath)] ||
		    ![inbox respondsToSelector:@selector(URL)] ||
		    ![inbox respondsToSelector:@selector(userInfoObjectForKey:)] ||
		    ![inbox respondsToSelector:@selector(enumerateVisibleChildrenHidingGmail:usingBlock:)] ||
		    [inbox account] != local ||
		    ![[inbox children] isKindOfClass:[NSArray class]] || [[inbox children] count] != 0 ||
		    ![mc1 isKindOfClass:[NSMutableArray class]] || [mc1 count] != 0 ||
		    ![mc2 isKindOfClass:[NSMutableArray class]] || [mc2 count] != 0 ||
		    mc1 == mc2 ||
		    [inbox displayCount] != 0 || [inbox hasMessages] || [inbox isPlaceholder] ||
		    [inbox isSpotlightMailbox] || [inbox parent] != nil ||
		    ![[inbox accountRelativePath] isEqualToString:@""] || [inbox URL] != nil ||
		    [inbox userInfoObjectForKey:@"k"] != nil || enumCalls != 0) {
			fprintf(stderr, "FAIL MFSpecialMailbox accessors\n"); ++f;
		}
		[mc1 addObject:@"x"];
		[mc2 addObject:@"y"];
		if ([mc1 count] != 1 || [mc2 count] != 1 || [[inbox children] count] != 0) {
			fprintf(stderr, "FAIL MFSpecialMailbox mutableCopy mutability\n"); ++f;
		}
		[mc1 release];
		[mc2 release];
		id plain = [special new];
		if ([plain displayName] || [plain isSpecialMailbox] || [plain isDraftsMailbox] || [plain mailboxType] != 0) { fprintf(stderr, "FAIL mailbox that is not shared\n"); ++f; }
		[plain release];
		NSString *uuid = [[NSClassFromString(@"MFLibrary") defaultLibrary] databaseUUIDString];
		if (!uuid || ![[[[NSUUID alloc] initWithUUIDString:uuid] autorelease].UUIDString isEqual:uuid] || ![uuid isEqual:[[[NSClassFromString(@"MFLibrary") new] autorelease] databaseUUIDString]]) { fprintf(stderr, "FAIL UUID of the database\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		f += check_mail_start();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mail_test: %d\n", f); return 1; }
		printf("PASS: mail_test\n");
		return 0;
	}
}
