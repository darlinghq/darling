/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAIL_H
#define MAIL_H

#import <Foundation/Foundation.h>
#import <Email/Email.h>
#import <EmailDaemon/EmailDaemon.h>
#import <MailCore/MailCore.h>

#ifndef MAIL_EXPORT
#define MAIL_EXPORT __attribute__((visibility("default")))
#endif

MAIL_EXPORT extern NSString * const MFAccountEmailAliasesDidChangeNotification;
MAIL_EXPORT extern NSString * const MFAccountInfoDidChangeNotification;
MAIL_EXPORT extern NSString * const MFAccountMailboxListingDidChangeNotification;
MAIL_EXPORT extern NSString * const MFAccountOfflineStatusDidChangeNotification;
MAIL_EXPORT extern NSString * const MFAddressManagerDidLoadNotification;
MAIL_EXPORT extern NSString * const MFCalendarBundleIdentifier;
MAIL_EXPORT extern NSString * const MFCategoriesForMessagesChangedNotification;
MAIL_EXPORT extern NSString * const MFCriterionExpressionAllVIPSenders;
MAIL_EXPORT extern NSString * const MFDefaultsKeyAddGmailLabelsToEmlxMinimumID;
MAIL_EXPORT extern NSString * const MFDefaultsKeyConversationsNeedCalculating;
MAIL_EXPORT extern NSString * const MFDefaultsKeyCurrentTransferMailboxURLString;
MAIL_EXPORT extern NSString * const MFDefaultsKeyJunkMailEvaluationAfterRules;
MAIL_EXPORT extern NSString * const MFDefaultsKeyJunkMailTrustHeaders;
MAIL_EXPORT extern NSString * const MFDefaultsKeySQLiteDatabaseIsCorrupted;
MAIL_EXPORT extern NSString * const MFDefaultsKeySignaturePlacedAboveQuotedText;
MAIL_EXPORT extern NSString * const MFDefaultsKeySignatureSelectionFromComposeAccessoryView;
MAIL_EXPORT extern NSString * const MFDeletePOPMessagesCompletedNotification;
MAIL_EXPORT extern NSString * const MFDeletePOPMessagesStartedNotification;
MAIL_EXPORT extern NSString * const MFDeliveryAccountsDidChangeNotification;
MAIL_EXPORT extern NSString * const MFDidRefreshAccountStatusNotification;
MAIL_EXPORT extern NSString * const MFDidUpdateAccountStatusNotification;
MAIL_EXPORT extern NSString * const MFDirectoryNameMailboxData;
MAIL_EXPORT extern NSString * const MFDirectoryNameMessages;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavorites;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxAccountURLString;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxIsContainer;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxIsPreferredSelection;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxName;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxPersistentIdentifier;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesMailboxType;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesSelectedSubmailboxPersistentIdentifier;
MAIL_EXPORT extern NSString * const MFFavoritesKeyFavoritesVersion;
MAIL_EXPORT extern NSString * const MFFileNameEnvelopeIndex;
MAIL_EXPORT extern NSString * const MFFileNameFlagMailboxesProperties;
MAIL_EXPORT extern NSString * const MFFileNameSmartMailboxesLocalProperties;
MAIL_EXPORT extern NSString * const MFFlagMailboxVisibilityChangedNotification;
MAIL_EXPORT extern NSString * const MFFlagMailboxesMailboxesKey;
MAIL_EXPORT extern NSString * const MFFlagMailboxesUnreadCountKey;
MAIL_EXPORT extern NSString * const MFHelpAnchorCouldNotCreateMailbox;
MAIL_EXPORT extern NSString * const MFHelpAnchorRenameNotSupported;
MAIL_EXPORT extern NSString * const MFHelpAnchorTransferFailure;
MAIL_EXPORT extern NSString * const MFKVSKeyPrefixFlagName;
MAIL_EXPORT extern NSString * const MFLibraryConversationsChangedNotification;
MAIL_EXPORT extern NSString * const MFLibraryDeletedMailboxesNotification;
MAIL_EXPORT extern NSString * const MFLibraryGeneratedSummaryUpdatedNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessageBodyTextBecameAvailableNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessageDisplayDateDidChangeNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessageReadLaterDateDidChangeNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessagesAddedNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessagesCompactedNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessagesFlagsChangedNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessagesGmailLabelsChangedNotification;
MAIL_EXPORT extern NSString * const MFLibraryMessagesUpdatedNotification;
MAIL_EXPORT extern NSString * const MFLibraryRemindMeAlarmDidFireNotification;
MAIL_EXPORT extern NSString * const MFMailAccountInitializedMailboxListNotification;
MAIL_EXPORT extern NSString * const MFMailAccountNeedsCheckingNotification;
MAIL_EXPORT extern NSString * const MFMailAccountRemovalFractionCompleteDistributedNotification;
MAIL_EXPORT extern NSString * const MFMailAccountWillBeDeletedNotification;
MAIL_EXPORT extern NSString * const MFMailAccountsWereAddedNotification;
MAIL_EXPORT extern NSString * const MFMailAccountsWereRemovedNotification;
MAIL_EXPORT extern NSString * const MFMailDataclassPropertyCachePolicy;
MAIL_EXPORT extern NSString * const MFMailDataclassPropertyStoreDraftsOnServer;
MAIL_EXPORT extern NSString * const MFMailDataclassPropertyStoreJunkOnServer;
MAIL_EXPORT extern NSString * const MFMailDataclassPropertyStoreSentMessagesOnServer;
MAIL_EXPORT extern NSString * const MFMailDataclassPropertyStoreTrashOnServer;
MAIL_EXPORT extern NSString * const MFMailboxChildrenKey;
MAIL_EXPORT extern NSString * const MFMailboxDidBecomeInvalidNotification;
MAIL_EXPORT extern NSString * const MFMailboxDisplayCountDidChangeNotification;
MAIL_EXPORT extern NSString * const MFMailboxKeyName;
MAIL_EXPORT extern NSString * const MFMailboxPreviousPersistentUIIdentifierKey;
MAIL_EXPORT extern NSString * const MFMailboxPublicStatusDidChangeNotification;
MAIL_EXPORT extern NSString * const MFMailboxUserInfoDidChangeNotification;
MAIL_EXPORT extern NSString * const MFMailboxWasRenamedNotification;
MAIL_EXPORT extern NSString * const MFMailboxWillBecomeInvalidNotification;
MAIL_EXPORT extern NSString * const MFMessageRuleNotificationCenterNotification;
MAIL_EXPORT extern NSString * const MFMessageSecurityExtensionHasChanged;
MAIL_EXPORT extern NSString * const MFMessageStoreDidCloseNotification;
MAIL_EXPORT extern NSString * const MFMessageStoreDidOpenNotification;
MAIL_EXPORT extern NSString * const MFMessageStoreFinishedLoadingNotification;
MAIL_EXPORT extern NSString * const MFMessageStoreMessagesAddedNotification;

MAIL_EXPORT @interface MCMessageToMEMessageTransformer : NSObject @end
MAIL_EXPORT @interface MFAccount : NSObject @end
MAIL_EXPORT @interface MFAccountStatus : NSObject @end
MAIL_EXPORT @interface MFAccountURLMigrator : NSObject @end
MAIL_EXPORT @interface MFAddressManager : NSObject @end
MAIL_EXPORT @interface MFConversationCalculator : NSObject @end
MAIL_EXPORT @interface MFCriterion : NSObject @end
MAIL_EXPORT @interface MFCriterionSearchContext : NSObject @end
MAIL_EXPORT @interface MFDefaults : NSObject @end
MAIL_EXPORT @interface MFEMLXUpgrader : NSObject @end
MAIL_EXPORT @interface MFGlobalBodyFetchContext : NSObject @end
MAIL_EXPORT @interface MFJunkMailFilter : NSObject @end
MAIL_EXPORT @interface MFLegacyAccountStorage : NSObject @end
MAIL_EXPORT @interface MFLibrary : NSObject @end
MAIL_EXPORT @interface MFLibraryMessageWriter : NSObject @end
MAIL_EXPORT @interface MFLibraryUpgrader : NSObject @end
MAIL_EXPORT @interface MFMailDropPreferencesManager : NSObject @end
MAIL_EXPORT @interface MFMailbox : NSObject @end
MAIL_EXPORT @interface MFMailboxCountUpdater : NSObject @end
MAIL_EXPORT @interface MFMailboxDirectoryScanner : NSObject @end
MAIL_EXPORT @interface MFMailboxPredictor : NSObject @end
MAIL_EXPORT @interface MFMboxDocument : NSObject @end
MAIL_EXPORT @interface MFMessageAddressee : NSObject @end
MAIL_EXPORT @interface MFMessageContext : NSObject @end
MAIL_EXPORT @interface MFMessageRouter : NSObject @end
MAIL_EXPORT @interface MFMessageRule : NSObject @end
MAIL_EXPORT @interface MFMessageSortingInformation : NSObject @end
MAIL_EXPORT @interface MFMessageSortingValue : NSObject @end
MAIL_EXPORT @interface MFMessageStore : NSObject @end
MAIL_EXPORT @interface MFMutedMessagesHandler : NSObject @end
MAIL_EXPORT @interface MFPersistenceManager : NSObject @end
MAIL_EXPORT @interface MFPersistenceVersionUpgrader : NSObject @end
MAIL_EXPORT @interface MFRedundantContentMarkup : NSObject @end
MAIL_EXPORT @interface MFRedundantTextIdentifier : NSObject @end
MAIL_EXPORT @interface MFSMIMEConfigurationProvider : NSObject @end
MAIL_EXPORT @interface MFSearchableIndexInstantAnswersResultsCollector : NSObject @end
MAIL_EXPORT @interface MFSearchableIndexQueryFactory_macOS : NSObject @end
MAIL_EXPORT @interface MFSearchableIndexTopHitsResultsCollector : NSObject @end
MAIL_EXPORT @interface MFSignature : NSObject @end
MAIL_EXPORT @interface MFSignatureManager : NSObject @end
MAIL_EXPORT @interface MFSizeEngine : NSObject @end
MAIL_EXPORT @interface MFSmartMailboxUnreadCountManager : NSObject @end
MAIL_EXPORT @interface MFSnippetCalculator : NSObject @end
MAIL_EXPORT @interface MFSnippetManager : NSObject @end
MAIL_EXPORT @interface MFSoundPlayList : NSObject @end
MAIL_EXPORT @interface MFSyncedFile : NSObject @end
MAIL_EXPORT @interface MFUsageCounter : NSObject @end
MAIL_EXPORT @interface MFVIPSendersController : NSObject @end
MAIL_EXPORT @interface MailFramework : NSObject @end
MAIL_EXPORT @interface MFCategorySubsystem_macOS : EDCategorySubsystem @end
MAIL_EXPORT @interface MFDeliveryAccount : MFAccount @end
MAIL_EXPORT @interface MFLibraryMessage : MCMessage @end
MAIL_EXPORT @interface MFLibraryStore : MFMessageStore @end
MAIL_EXPORT @interface MFMailAccount : MFAccount @end
MAIL_EXPORT @interface MFMessageCriterion : MFCriterion @end
MAIL_EXPORT @interface MFMessageThread : MCMessage @end
MAIL_EXPORT @interface MFNeXTMailbox : MFMboxDocument @end
MAIL_EXPORT @interface MFPOPSizeEngine : MFSizeEngine @end
MAIL_EXPORT @interface MFPostUserNotificationOperation : NSOperation @end
MAIL_EXPORT @interface MFRecoveredMessage : MCMessage @end
MAIL_EXPORT @interface MFRecoveredStore : MFMessageStore @end
MAIL_EXPORT @interface MFRemoteStoreSizeEngine : MFSizeEngine @end
MAIL_EXPORT @interface MFSearchableIndexItem_macOS : EDSearchableIndexItem @end
MAIL_EXPORT @interface MFSearchableIndexManager_macOS : EDSearchableIndexManager @end
MAIL_EXPORT @interface MFSpecialMailbox : MFMailbox @end
MAIL_EXPORT @interface MFSyncedRulesFile : MFSyncedFile @end
MAIL_EXPORT @interface MFSyncedSmartMailboxesFile : MFSyncedFile @end
MAIL_EXPORT @interface MFUserProfileProvider_macOS : EMUserProfileProvider @end
MAIL_EXPORT @interface MFEWSDeliveryAccount : MFDeliveryAccount @end
MAIL_EXPORT @interface MFEWSSizeEngine : MFRemoteStoreSizeEngine @end
MAIL_EXPORT @interface MFGmailLabelStore : MFLibraryStore @end
MAIL_EXPORT @interface MFIMAPSizeEngine : MFRemoteStoreSizeEngine @end
MAIL_EXPORT @interface MFLocalAccount : MFMailAccount @end
MAIL_EXPORT @interface MFMessageRuleCriterion : MFMessageCriterion @end
MAIL_EXPORT @interface MFPOPAccount : MFMailAccount @end
MAIL_EXPORT @interface MFRemoteStore : MFLibraryStore @end
MAIL_EXPORT @interface MFRemoteStoreAccount : MFMailAccount @end
MAIL_EXPORT @interface MFSMTPAccount : MFDeliveryAccount @end
MAIL_EXPORT @interface MFEWSAccount : MFRemoteStoreAccount @end
MAIL_EXPORT @interface MFIMAPAccount : MFRemoteStoreAccount @end
MAIL_EXPORT @interface MFLibraryIMAPStore : MFRemoteStore @end

#endif
