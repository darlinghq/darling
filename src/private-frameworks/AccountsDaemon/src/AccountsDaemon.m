/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AccountsDaemon/AccountsDaemon.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AccountsDaemon.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void AccountsDaemonForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define ACCOUNTSDAEMON_FWD_CLASS(Cls) \
	ACCOUNTSDAEMON_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { AccountsDaemonForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { AccountsDaemonForwardInvocation(self, inv); } \
	@end

ACCOUNTSDAEMON_FWD_CLASS(ACDAccessPluginManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDAccountCache)
ACCOUNTSDAEMON_FWD_CLASS(ACDAccountNotifier)
ACCOUNTSDAEMON_FWD_CLASS(ACDAccountSync)
ACCOUNTSDAEMON_FWD_CLASS(ACDAuthenticationPluginLoader)
ACCOUNTSDAEMON_FWD_CLASS(ACDAuthenticationPluginManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDClient)
ACCOUNTSDAEMON_FWD_CLASS(ACDClientAuthorization)
ACCOUNTSDAEMON_FWD_CLASS(ACDClientAuthorizationManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDClientProvider)
ACCOUNTSDAEMON_FWD_CLASS(ACDDatabase)
ACCOUNTSDAEMON_FWD_CLASS(ACDDatabaseBackupActivity)
ACCOUNTSDAEMON_FWD_CLASS(ACDDatabaseInitializer)
ACCOUNTSDAEMON_FWD_CLASS(ACDDatabasePersistentConfiguration)
ACCOUNTSDAEMON_FWD_CLASS(ACDDataclassOwnersManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDDataclassOwnersManagerInterface)
ACCOUNTSDAEMON_FWD_CLASS(ACDEventLedger)
ACCOUNTSDAEMON_FWD_CLASS(ACDKeychain)
ACCOUNTSDAEMON_FWD_CLASS(ACDKeychainCache)
ACCOUNTSDAEMON_FWD_CLASS(ACDKeychainCleanupActivity)
ACCOUNTSDAEMON_FWD_CLASS(ACDKeychainLock)
ACCOUNTSDAEMON_FWD_CLASS(ACDKeychainManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDOAuthSigner)
ACCOUNTSDAEMON_FWD_CLASS(ACDPreferences)
ACCOUNTSDAEMON_FWD_CLASS(ACDQueueDictionary)
ACCOUNTSDAEMON_FWD_CLASS(ACDServer)
ACCOUNTSDAEMON_FWD_CLASS(ACDTCCUtilities)
ACCOUNTSDAEMON_FWD_CLASS(ACDTestManager)
ACCOUNTSDAEMON_FWD_CLASS(ACDTransientDatabase)
ACCOUNTSDAEMON_FWD_CLASS(ACDUserNotification)
ACCOUNTSDAEMON_FWD_CLASS(ACRemoteDeviceProxy)
ACCOUNTSDAEMON_FWD_CLASS(ACDAccountStore)
ACCOUNTSDAEMON_FWD_CLASS(ACDLazyArray)
ACCOUNTSDAEMON_FWD_CLASS(ACDTimeMachineAccountStore)

#undef ACCOUNTSDAEMON_FWD_CLASS
