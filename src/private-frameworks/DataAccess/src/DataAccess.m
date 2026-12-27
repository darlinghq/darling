/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DataAccess/DataAccess.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "DataAccess.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void DataAccessForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define DATAACCESS_FWD_CLASS(Cls) \
	DATAACCESS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { DataAccessForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { DataAccessForwardInvocation(self, inv); } \
	@end

DATAACCESS_FWD_CLASS(DAAccount)
DATAACCESS_FWD_CLASS(DAAccountChangeHandler)
DATAACCESS_FWD_CLASS(DAAccountChangeUpdaterAccountStoreWrapper)
DATAACCESS_FWD_CLASS(DAAccountClassNames)
DATAACCESS_FWD_CLASS(DAAccountLoader)
DATAACCESS_FWD_CLASS(DAAccountMonitor)
DATAACCESS_FWD_CLASS(DAAccountUpgrader)
DATAACCESS_FWD_CLASS(DAAction)
DATAACCESS_FWD_CLASS(DAActivity)
DATAACCESS_FWD_CLASS(DAAggDReporter)
DATAACCESS_FWD_CLASS(DAAnalyticsReporter)
DATAACCESS_FWD_CLASS(DABabysitter)
DATAACCESS_FWD_CLASS(DACalDBHelper)
DATAACCESS_FWD_CLASS(DADataHandler)
DATAACCESS_FWD_CLASS(DAFolder)
DATAACCESS_FWD_CLASS(DAKeychain)
DATAACCESS_FWD_CLASS(DALocalDBGateKeeper)
DATAACCESS_FWD_CLASS(DALocalDBHelper)
DATAACCESS_FWD_CLASS(DALocalDBWatcher)
DATAACCESS_FWD_CLASS(DALocalDBWatcherCalConcernedParty)
DATAACCESS_FWD_CLASS(DALocalDBWatcherDBInfo)
DATAACCESS_FWD_CLASS(DAMailMessage)
DATAACCESS_FWD_CLASS(DAMailboxFetchSearchResultRequest)
DATAACCESS_FWD_CLASS(DAMailboxRequest)
DATAACCESS_FWD_CLASS(DAMessageFetchAttachmentRequest)
DATAACCESS_FWD_CLASS(DAMessageMoveRequest)
DATAACCESS_FWD_CLASS(DAMoveResponse)
DATAACCESS_FWD_CLASS(DAPowerAssertionManager)
DATAACCESS_FWD_CLASS(DAPriorityManager)
DATAACCESS_FWD_CLASS(DAPriorityRequest)
DATAACCESS_FWD_CLASS(DAResolveRecipientsRequest)
DATAACCESS_FWD_CLASS(DAResolvedRecipient)
DATAACCESS_FWD_CLASS(DARunLoopRegistry)
DATAACCESS_FWD_CLASS(DAStoreSyncStatusUpdater)
DATAACCESS_FWD_CLASS(DATaskManager)
DATAACCESS_FWD_CLASS(DATrafficLogger)
DATAACCESS_FWD_CLASS(DATransaction)
DATAACCESS_FWD_CLASS(DATransactionMonitor)
DATAACCESS_FWD_CLASS(DATrustHandler)
DATAACCESS_FWD_CLASS(DAUserNotificationInfo)
DATAACCESS_FWD_CLASS(DAUserNotificationUtilities)
DATAACCESS_FWD_CLASS(DAWaiterWrapper)
DATAACCESS_FWD_CLASS(DAiCalendarLogger)
DATAACCESS_FWD_CLASS(EventsFolderItemsSyncContext)
DATAACCESS_FWD_CLASS(ASAccountActor)
DATAACCESS_FWD_CLASS(DADraftMessageRequest)
DATAACCESS_FWD_CLASS(DAEditPropertyAction)
DATAACCESS_FWD_CLASS(DAMailboxDeleteMessageRequest)
DATAACCESS_FWD_CLASS(DAMailboxFetchMessageRequest)
DATAACCESS_FWD_CLASS(DAMailboxGetUpdatesRequest)
DATAACCESS_FWD_CLASS(DAMailboxSetFlagsRequest)
DATAACCESS_FWD_CLASS(DAMoveAction)
DATAACCESS_FWD_CLASS(DAResponse)

#undef DATAACCESS_FWD_CLASS
