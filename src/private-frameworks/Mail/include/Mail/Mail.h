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
