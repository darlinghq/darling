/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Mail/Mail.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Mail.m must be compiled with MRC (-fno-objc-arc)"
#endif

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
