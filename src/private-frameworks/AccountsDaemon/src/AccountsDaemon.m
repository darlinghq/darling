/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AccountsDaemon/AccountsDaemon.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AccountsDaemon.m must be compiled with MRC (-fno-objc-arc)"
#endif

ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncClientID = @"AccountSync";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncDataclassKeychainExtension = @".dasync";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncDevices = @"devices";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncHostnameKeychainExtension = @".asynchost";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncKeychainExtension = @".accountsync";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncMailClassKey = @"Class";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncMailProtocolKey = @"Protocol";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncModificationDate = @"modificationDate";
ACCOUNTSDAEMON_EXPORT NSString * const ACAccountSyncQualifiedUsername = @"qualifiedUsername";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeCredentialProtectionPolicy = @"ACDAccountTypeCredentialProtectionPolicy";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeCredentialType = @"ACDAccountTypeCredentialType";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeDisplayName = @"ACDAccountTypeDisplayName";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeSupportedDataclasses = @"ACDAccountTypeSupportedDataclasses";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeSupportsAuthentication = @"ACDAccountTypeSupportsAuthentication";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeSupportsMultipleAccounts = @"ACDAccountTypeSupportsMultipleAccounts";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeSyncableDataclasses = @"ACDAccountTypeSyncableDataclasses";
ACCOUNTSDAEMON_EXPORT NSString * const ACDPersistentAccountTypeVisibility = @"ACDAccountTypeVisibility";
ACCOUNTSDAEMON_EXPORT NSString * const ACDisableAccountSync = @"ACDisableAccountSync";
ACCOUNTSDAEMON_EXPORT NSString * const ACErrorAccountSyncDomain = @"com.apple.accounts.accountsync";
ACCOUNTSDAEMON_EXPORT NSString * const ACOneTimeMigrateAccountSync = @"ACOneTimeMigrateAccountSync";
ACCOUNTSDAEMON_EXPORT NSString * const ACOneTimeSMTPFixAccountSync = @"ACOneTimeSMTPFixAccountSync";
ACCOUNTSDAEMON_EXPORT NSString * const kACDSyncDataTypeBookmarks = @"Bookmarks";
ACCOUNTSDAEMON_EXPORT NSString * const kACDSyncDataTypeCalendars = @"Calendars";
ACCOUNTSDAEMON_EXPORT NSString * const kACDSyncDataTypeContacts = @"Contacts";
ACCOUNTSDAEMON_EXPORT NSString * const kACDSyncDataTypeMailAccounts = @"Mail Accounts";
ACCOUNTSDAEMON_EXPORT NSString * const kACDSyncDataTypeNotes = @"Notes";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define ACCOUNTSDAEMON_STUB_FN(fn) ACCOUNTSDAEMON_EXPORT void *fn(void) { return NULL; }
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncAccountIsSyncable)
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncDevices)
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncEnabled)
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncMarkAccountCreated)
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncMarkAccountDeleted)
ACCOUNTSDAEMON_STUB_FN(ACDAccountSyncRemoveTombstones)
ACCOUNTSDAEMON_STUB_FN(ACDLogAccessRequest)
ACCOUNTSDAEMON_STUB_FN(ACDStringFromChangeType)
ACCOUNTSDAEMON_STUB_FN(CopyAccountNamesEnabledForDataType)
ACCOUNTSDAEMON_STUB_FN(CopyExternalSourcesEnabledForDataType)
ACCOUNTSDAEMON_STUB_FN(GetTetheredSyncingDisabledForDataType)
ACCOUNTSDAEMON_STUB_FN(SetAccountNameEnabledForDataType)
ACCOUNTSDAEMON_STUB_FN(SetExternalSourceEnabledForDataType)
ACCOUNTSDAEMON_STUB_FN(SetTetheredSyncingDisabledForDatatype)
ACCOUNTSDAEMON_STUB_FN(_ACDConnectionLogSystem)
ACCOUNTSDAEMON_STUB_FN(_ACDLogSystem)
ACCOUNTSDAEMON_STUB_FN(syncDataTypeForDataclass)
ACCOUNTSDAEMON_STUB_FN(tetheredSyncSourceTypeForDataType)
#undef ACCOUNTSDAEMON_STUB_FN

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
