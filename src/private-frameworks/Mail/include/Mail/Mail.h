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
MAIL_EXPORT extern NSString * const MFMessageStoreMessagesSnippetHintsUpdatedNotification;
MAIL_EXPORT extern NSString * const MFMessageStoreMessagesSnippetsUpdatedNotification;
MAIL_EXPORT extern NSString * const MFMessageStoreStructureChangedNotification;
MAIL_EXPORT extern NSString * const MFMessageThreadPendingTaskID;
MAIL_EXPORT extern NSString * const MFNotificationKeyAccount;
MAIL_EXPORT extern NSString * const MFNotificationKeyAccountStatus;
MAIL_EXPORT extern NSString * const MFNotificationKeyAccountStatusDetails;
MAIL_EXPORT extern NSString * const MFNotificationKeyAccountType;
MAIL_EXPORT extern NSString * const MFNotificationKeyFlags;
MAIL_EXPORT extern NSString * const MFNotificationKeyLibraryConversationsRemoved;
MAIL_EXPORT extern NSString * const MFNotificationKeyLibraryConversationsUpdated;
MAIL_EXPORT extern NSString * const MFNotificationKeyLibraryNewConversationsByMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyLibraryOldConversationsByMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyMailboxes;
MAIL_EXPORT extern NSString * const MFNotificationKeyMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyMessagesAddedDuringOpen;
MAIL_EXPORT extern NSString * const MFNotificationKeyNewMailboxChildren;
MAIL_EXPORT extern NSString * const MFNotificationKeyNotificationCenterActionMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyOldMailboxChildren;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeEndTime;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeError;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeExternalReply;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeInternalReply;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeStartTime;
MAIL_EXPORT extern NSString * const MFNotificationKeyOutOfOfficeState;
MAIL_EXPORT extern NSString * const MFNotificationKeyPOPSizeEngineAddedMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyPOPSizeEngineChangedMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyPOPSizeEngineDeletedMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyQueryIdentifier;
MAIL_EXPORT extern NSString * const MFNotificationKeySelectedMailbox;
MAIL_EXPORT extern NSString * const MFNotificationKeySizeEngineChangedMailbox;
MAIL_EXPORT extern NSString * const MFNotificationKeySizeEngineChangedQuotaName;
MAIL_EXPORT extern NSString * const MFNotificationKeySizeEngineNewActivity;
MAIL_EXPORT extern NSString * const MFNotificationKeySnippetHints;
MAIL_EXPORT extern NSString * const MFNotificationKeySnippetsForMessages;
MAIL_EXPORT extern NSString * const MFNotificationKeyUserInitiated;
MAIL_EXPORT extern NSString * const MFOutOfOfficeSettingsErrorNotification;
MAIL_EXPORT extern NSString * const MFOutOfOfficeSettingsReceivedNotification;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeyDeleted;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeyDownloaded;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeyReceivedDate;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeySender;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeySize;
MAIL_EXPORT extern NSString * const MFPOPSizeInfoKeySubject;
MAIL_EXPORT extern NSString * const MFRuleKeyActive;
MAIL_EXPORT extern NSString * const MFRuleKeyName;
MAIL_EXPORT extern NSString * const MFSMIMEDefaultEncryptOutgoingMessages;
MAIL_EXPORT extern NSString * const MFSMIMEDefaultSignOutgoingMessages;
MAIL_EXPORT extern NSString * const MFSearchedMailboxPreferencesDidChangeNotification;
MAIL_EXPORT extern NSString * const MFShowSignaturePopUpPreferencesChangedNotification;
MAIL_EXPORT extern NSString * const MFSizeEngineDidChangeStatusNotification;
MAIL_EXPORT extern NSString * const MFSizeEngineDidUpdateNotification;
MAIL_EXPORT extern NSString * const MFSizeEngineEveryQuotaName;
MAIL_EXPORT extern NSString * const MFSmartMailboxKeyID;
MAIL_EXPORT extern NSString * const MFSmartMailboxUserCriteriaCriterionName;
MAIL_EXPORT extern NSString * const MFSmartMailboxUserInfoChangedNotification;
MAIL_EXPORT extern NSString * const MFSmartMailboxesDidSaveToDiskNotification;
MAIL_EXPORT extern NSString * const MFSmartMailboxesWillSaveToDiskNotification;
MAIL_EXPORT extern NSString * const MFSnippetManagerCalculatedSnippetNotification;
MAIL_EXPORT extern NSString * const MFSnippetManagerNotificationKeySkippedMessages;
MAIL_EXPORT extern NSString * const MFSnippetManagerNotificationKeySnippetForMessage;
MAIL_EXPORT extern NSString * const MFSortOrderBlocked;
MAIL_EXPORT extern NSString * const MFSortOrderColor;
MAIL_EXPORT extern NSString * const MFSortOrderDateReceived;
MAIL_EXPORT extern NSString * const MFSortOrderDateSent;
MAIL_EXPORT extern NSString * const MFSortOrderDisplayDate;
MAIL_EXPORT extern NSString * const MFSortOrderFlags;
MAIL_EXPORT extern NSString * const MFSortOrderFollowUpDate;
MAIL_EXPORT extern NSString * const MFSortOrderLocation;
MAIL_EXPORT extern NSString * const MFSortOrderMuted;
MAIL_EXPORT extern NSString * const MFSortOrderNumberOfAttachments;
MAIL_EXPORT extern NSString * const MFSortOrderPriority;
MAIL_EXPORT extern NSString * const MFSortOrderReadLaterDate;
MAIL_EXPORT extern NSString * const MFSortOrderReadStatus;
MAIL_EXPORT extern NSString * const MFSortOrderReceiver;
MAIL_EXPORT extern NSString * const MFSortOrderSendLaterDate;
MAIL_EXPORT extern NSString * const MFSortOrderSender;
MAIL_EXPORT extern NSString * const MFSortOrderSize;
MAIL_EXPORT extern NSString * const MFSortOrderSubject;
MAIL_EXPORT extern NSString * const MFSortOrderUniqueID;
MAIL_EXPORT extern NSString * const MFSortOrderVIP;
MAIL_EXPORT extern NSString * const MFStringKeyActivityFetchingNewMailFormat;
MAIL_EXPORT extern NSString * const MFStringKeyAllSignaturesItem;
MAIL_EXPORT extern NSString * const MFStringKeyAppendNotAllowedFormat;
MAIL_EXPORT extern NSString * const MFStringKeyAppleNewsRuleName;
MAIL_EXPORT extern NSString * const MFStringKeyCopyOfFormat;
MAIL_EXPORT extern NSString * const MFStringKeyErrorTitle;
MAIL_EXPORT extern NSString * const MFStringKeyFlagsSpecialMailboxName;
MAIL_EXPORT extern NSString * const MFStringKeyIMAPAddingMessages;
MAIL_EXPORT extern NSString * const MFStringKeyIMAPChangingFlagsTaskName;
MAIL_EXPORT extern NSString * const MFStringKeyInvalidRuleTitle;
MAIL_EXPORT extern NSString * const MFStringKeyMailboxDisplayFormat;
MAIL_EXPORT extern NSString * const MFStringKeyNoOfflineMailboxRenaming;
MAIL_EXPORT extern NSString * const MFStringKeyNoneMenuItem;
MAIL_EXPORT extern NSString * const MFStringKeySaveMessageFailedMessage;
MAIL_EXPORT extern NSString * const MFStringKeySendLaterIdentifier;
MAIL_EXPORT extern NSString * const MFStringKeySignatureNoneMenuItem;
MAIL_EXPORT extern NSString * const MFStringKeyVIPSpecialMailboxName;
MAIL_EXPORT extern NSString * const MFStringKeyWarningTitle;
MAIL_EXPORT extern NSString * const MFStringKeyWritingChangesToDiskFormat;
MAIL_EXPORT extern NSString * const MFSyncedFileDidChangeNotification;
MAIL_EXPORT extern NSString * const MFTopHitsQueryIdentifier;
MAIL_EXPORT extern NSString * const MFURLInfoKeyAccount;
MAIL_EXPORT extern NSString * const MFURLInfoKeyRelativePath;
MAIL_EXPORT extern NSString * const MFVIPSendersDidChangeNotification;
MAIL_EXPORT extern NSString * const MFWillRefreshAccountStatusNotification;
MAIL_EXPORT extern NSString * const StringTableAccessibility;
MAIL_EXPORT extern NSString * const StringTableAccountInfo;
MAIL_EXPORT extern NSString * const StringTableAlerts;
MAIL_EXPORT extern NSString * const StringTableAssistant;
MAIL_EXPORT extern NSString * const StringTableCompose;
MAIL_EXPORT extern NSString * const StringTableEncryption;
MAIL_EXPORT extern NSString * const StringTableIOErrorWindow;
MAIL_EXPORT extern NSString * const StringTableLockStealing;
MAIL_EXPORT extern NSString * const StringTableMenuItems;
MAIL_EXPORT extern NSString * const StringTablePreferences;
MAIL_EXPORT extern NSString * const StringTableReadOnlyError;
MAIL_EXPORT extern NSString * const StringTableStartup;
MAIL_EXPORT extern NSString * const SwipeActionDefaultsKey;
MAIL_EXPORT extern NSString * const kMFNotificationIdentifierButtonArchive;
MAIL_EXPORT extern NSString * const kMFNotificationIdentifierButtonDelete;
MAIL_EXPORT extern NSString * const kMFNotificationIdentifierButtonMarkAsRead;
MAIL_EXPORT extern NSString * const kMFNotificationIdentifierButtonReply;
MAIL_EXPORT extern NSString * const kMFUserNotificationKeyMailboxID;
MAIL_EXPORT extern NSString * const kMFUserNotificationKeyMessageID;
MAIL_EXPORT extern NSString * const kMFUserNotificationKeyMessageIDHeaderHash;

/* GUESS: signatures unknown. */
MAIL_EXPORT void *MFAttachmentTypeForUTType(void);
MAIL_EXPORT void *MFCompareFunctionForSortOrder(void);
MAIL_EXPORT void *MFGetComparatorFromCompareFunction(void);
MAIL_EXPORT void *MFMailDropLog(void);

/* Rung 4: the first four bytes, from a guest probe (see PROVENANCE.md). GUESS: const, the type, and zero in the upper half. */
MAIL_EXPORT extern const long MFLibraryLoadConversationFlags;
MAIL_EXPORT extern const long MFLibraryLoadIncludeConversations;
MAIL_EXPORT extern const long MFLibraryLoadIncludeToCCInfo;
MAIL_EXPORT extern const long MFLibraryLoadLabels;
MAIL_EXPORT extern const long MFLibraryLoadMessageGlobalData;
MAIL_EXPORT extern const long MFLibraryLoadSender;
MAIL_EXPORT extern const long MFLibraryLoadSenderBucketData;
MAIL_EXPORT extern const long MFLibraryLoadSubject;
MAIL_EXPORT extern const long MFLibraryLoadTo;
MAIL_EXPORT extern const long MFPOPAccountDeleteMessagesOnServerIntervalDefaultValue;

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
MAIL_EXPORT @interface MFMailbox : NSObject <NSCopying> @end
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

@interface MFLibrary (Shared)
+ (MFLibrary *)defaultLibrary;
- (NSString *)databaseUUIDString;
@end

@interface MFSpecialMailbox (Shared)
+ (MFSpecialMailbox *)inboxMailbox;
+ (MFSpecialMailbox *)outboxMailbox;
+ (MFSpecialMailbox *)draftsMailbox;
+ (MFSpecialMailbox *)sentMessagesMailbox;
+ (MFSpecialMailbox *)junkMailbox;
+ (MFSpecialMailbox *)trashMailbox;
+ (MFSpecialMailbox *)archiveMailbox;
+ (MFSpecialMailbox *)flagsMailbox;
+ (MFSpecialMailbox *)VIPSendersMailbox;
+ (MFSpecialMailbox *)readLaterMailbox;
+ (MFSpecialMailbox *)followUpMailbox;
+ (MFSpecialMailbox *)sendLaterMailbox;
- (NSString *)displayName;
- (NSString *)displayNameUsingAccountNameIfSpecial:(BOOL)useAccountName allowOrphanedAlertString:(BOOL)allowAlert;
- (NSString *)persistentUIIdentifier;
- (BOOL)isSpecialMailbox;
- (BOOL)isDraftsMailbox;
- (BOOL)isOutbox;
- (BOOL)isSentMailbox;
- (MFMailbox *)selfOrOnlyVisibleChildHidingGmail:(BOOL)hidingGmail;
- (id)account;
- (NSArray *)children;
- (NSMutableArray *)mutableCopyOfChildren;
- (NSMutableArray *)mutableCopyOfChildrenIncludingHiddenChildren:(BOOL)includeHidden hidingGmail:(BOOL)hidingGmail;
- (NSUInteger)displayCount;
- (BOOL)hasMessages;
- (BOOL)isPlaceholder;
- (BOOL)isSpotlightMailbox;
- (MFMailbox *)parent;
- (NSString *)accountRelativePath;
- (NSURL *)URL;
- (id)userInfoObjectForKey:(id)key;
- (void)enumerateVisibleChildrenHidingGmail:(BOOL)hidingGmail usingBlock:(void (^)(id child, NSUInteger idx, BOOL *stop))block;
@end

@interface MailFramework (Framework)
+ (void)setUserAgent:(id)userAgent;
+ (id)userAgent;
+ (NSBundle *)bundle;
@end

@interface MFDefaults (Shared)
+ (MFDefaults *)sharedInstance;
- (NSInteger)composeMode;
- (void)setComposeMode:(NSInteger)mode;
@end

@interface MFSignatureManager (Shared)
+ (MFSignatureManager *)sharedInstance;
- (NSUInteger)numberOfSignatures;
- (BOOL)showComposeAccessoryView;
- (id)defaultSignatureForAccount:(id)account;
- (void)configurePopUpButton:(id)popUpButton forAccount:(id)account defaultSignature:(id)signature selectionMethod:(NSInteger)method showAccount:(BOOL)showAccount;
@end

@interface MFLocalAccount (Shared)
+ (MFLocalAccount *)localAccount;
- (NSString *)identifier;
- (MFMailbox *)rootMailbox;
@end

@interface MFMailAccount (Compose)
+ (NSArray *)mailAccounts;
+ (NSArray *)activeAccounts;
+ (NSArray *)trashMailboxes;
+ (NSArray *)junkMailboxes;
+ (BOOL)haveAccountsBeenConfigured;
+ (void)completeDeferredAccountInitialization;
+ (NSArray *)allEmailAddressesIncludingDisplayName:(BOOL)includeDisplayName;
+ (MFMailAccount *)accountContainingEmailAddress:(NSString *)address;
+ (NSString *)preferredEmailAddressToReplyToMessage:(id)message;
+ (void)refreshAllEmailAliases;
@end

@interface MFMailbox (Compose)
+ (MFMailbox *)mailboxWithIdentifier:(NSString *)identifier;
@end

@interface MFSnippetManager (Shared)
+ (MFSnippetManager *)sharedInstance;
@end

@interface MFUserProfileProvider_macOS (Shared)
+ (MFUserProfileProvider_macOS *)defaultProvider;
@end

@interface MFVIPSendersController (Shared)
+ (MFVIPSendersController *)sharedInstance;
@end

// GUESS: the types of these (see PROVENANCE.md).
@interface MFMailbox (Start)
- (NSString *)extendedDisplayName;
- (NSUInteger)numberOfSortedChildrenHidingGmail:(BOOL)hidingGmail;
@end

@interface MFMailAccount (Start)
+ (NSArray *)accountsInitializingMailboxList;
@end

@interface MFLocalAccount (Start)
- (NSString *)displayName;
- (NSString *)username;
- (NSString *)hostname;
- (BOOL)getDefaultEmailAliasDisplayName:(NSString **)displayName emailAddress:(NSString **)emailAddress;
@end

@interface MFPersistenceManager (Start)
+ (NSURL *)mailDataSupportDirectoryURL;
@end

@interface MFSearchableIndexManager_macOS (Start)
+ (NSString *)searchableIndexBundleID;
@end

@interface MFVIPSendersController (Start)
- (id)vipManager;
@end

@interface NSUserDefaults (MailStart)
- (BOOL)autosaveWindows;
@end

@interface MFLibrary (Library)
+ (BOOL)isInitialized;
- (void)setInitialized:(BOOL)initialized;
+ (id)log;
+ (NSInteger)libraryStatusAsWriter:(BOOL)writer;
- (id)persistence;
- (void)upgradeMessageDirectoriesIfNeeded;
- (void)updateDatabaseValuesIfNeeded;
- (NSArray *)messagesMatchingCriterion:(id)criterion options:(NSUInteger)options searchType:(NSInteger)searchType;
@end

@interface MFLibraryStore (Library)
+ (NSUInteger)defaultLoadOptions;
@end

@interface MFMailbox (Library)
+ (NSArray *)smartMailboxes;
+ (void)setSmartMailboxes:(NSArray *)mailboxes;
+ (NSDictionary *)_switchMailboxTypesFromPersistedTypesForMailboxDictionary:(NSDictionary *)dictionary;
- (id)initWithDictionaryRepresentation:(NSDictionary *)dictionary copyUUID:(BOOL)copyUUID;
- (NSString *)displayName;
- (NSString *)persistentUIIdentifier;
- (NSArray *)children;
- (NSString *)displayNameUsingAccountNameIfSpecial:(BOOL)useAccountName allowOrphanedAlertString:(BOOL)allowAlert;
- (BOOL)isSpecialMailbox;
- (BOOL)isDraftsMailbox;
- (BOOL)isOutbox;
- (BOOL)isSentMailbox;
- (MFMailbox *)selfOrOnlyVisibleChildHidingGmail:(BOOL)hidingGmail;
- (id)account;
- (NSMutableArray *)mutableCopyOfChildren;
- (NSMutableArray *)mutableCopyOfChildrenIncludingHiddenChildren:(BOOL)includeHidden hidingGmail:(BOOL)hidingGmail;
- (NSUInteger)displayCount;
- (BOOL)hasMessages;
- (BOOL)isPlaceholder;
- (BOOL)isSpotlightMailbox;
- (MFMailbox *)parent;
- (NSString *)accountRelativePath;
- (NSURL *)URL;
- (id)userInfoObjectForKey:(id)key;
- (void)enumerateVisibleChildrenHidingGmail:(BOOL)hidingGmail usingBlock:(void (^)(id child, NSUInteger idx, BOOL *stop))block;
@end

@interface MFSpecialMailbox (Library)
- (MFMessageCriterion *)criterion;
@end

@interface MFSyncedSmartMailboxesFile (Library)
+ (MFSyncedSmartMailboxesFile *)syncedSmartMailboxesFile;
@end

@interface MFVIPSendersController (Library)
- (NSArray *)VIPSendersMailboxes;
@end

@interface MFMessageCriterion (Library)
- (NSInteger)criterionType;
- (void)setCriterionType:(NSInteger)type;
- (NSInteger)qualifier;
- (void)setQualifier:(NSInteger)qualifier;
- (NSInteger)specialMailboxTypeCode;
- (void)setSpecialMailboxTypeCode:(NSInteger)code;
@end

@interface MFMessageSortingInformation (Library)
- (id)sortValues;
- (void)setSortValues:(id)values;
- (BOOL)skipAutomaticSecondarySort;
- (void)setSkipAutomaticSecondarySort:(BOOL)skip;
@end

@interface MFMessageSortingValue (Library)
+ (id)copySortDataForMessages:(id)messages sortOrders:(id)sortOrders includeDataForAutomaticSecondarySort:(BOOL)include withDelegate:(id)delegate;
@end

@interface MFMessageThread (Library)
+ (NSArray *)messagesByExpandingThreads:(id<NSFastEnumeration>)messages;
@end

#endif
