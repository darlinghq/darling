/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ACCOUNTSDAEMON_H
#define ACCOUNTSDAEMON_H

#import <Foundation/Foundation.h>
#import <Accounts/ACAccountStore.h>

#ifndef ACCOUNTSDAEMON_EXPORT
#define ACCOUNTSDAEMON_EXPORT __attribute__((visibility("default")))
#endif

ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncClientID;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncDataclassKeychainExtension;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncDevices;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncHostnameKeychainExtension;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncKeychainExtension;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncMailClassKey;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncMailProtocolKey;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncModificationDate;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACAccountSyncQualifiedUsername;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeCredentialProtectionPolicy;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeCredentialType;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeDisplayName;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeSupportedDataclasses;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeSupportsAuthentication;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeSupportsMultipleAccounts;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeSyncableDataclasses;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDPersistentAccountTypeVisibility;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACDisableAccountSync;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACErrorAccountSyncDomain;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACOneTimeMigrateAccountSync;
ACCOUNTSDAEMON_EXPORT extern NSString * const ACOneTimeSMTPFixAccountSync;
ACCOUNTSDAEMON_EXPORT extern NSString * const kACDSyncDataTypeBookmarks;
ACCOUNTSDAEMON_EXPORT extern NSString * const kACDSyncDataTypeCalendars;
ACCOUNTSDAEMON_EXPORT extern NSString * const kACDSyncDataTypeContacts;
ACCOUNTSDAEMON_EXPORT extern NSString * const kACDSyncDataTypeMailAccounts;
ACCOUNTSDAEMON_EXPORT extern NSString * const kACDSyncDataTypeNotes;

/* GUESS: signatures unknown. */
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncAccountIsSyncable(void);
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncDevices(void);
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncEnabled(void);
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncMarkAccountCreated(void);
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncMarkAccountDeleted(void);
ACCOUNTSDAEMON_EXPORT void *ACDAccountSyncRemoveTombstones(void);
ACCOUNTSDAEMON_EXPORT void *ACDLogAccessRequest(void);
ACCOUNTSDAEMON_EXPORT void *ACDStringFromChangeType(void);
ACCOUNTSDAEMON_EXPORT void *CopyAccountNamesEnabledForDataType(void);
ACCOUNTSDAEMON_EXPORT void *CopyExternalSourcesEnabledForDataType(void);
ACCOUNTSDAEMON_EXPORT void *GetTetheredSyncingDisabledForDataType(void);
ACCOUNTSDAEMON_EXPORT void *SetAccountNameEnabledForDataType(void);
ACCOUNTSDAEMON_EXPORT void *SetExternalSourceEnabledForDataType(void);
ACCOUNTSDAEMON_EXPORT void *SetTetheredSyncingDisabledForDatatype(void);
ACCOUNTSDAEMON_EXPORT void *_ACDConnectionLogSystem(void);
ACCOUNTSDAEMON_EXPORT void *_ACDLogSystem(void);
ACCOUNTSDAEMON_EXPORT void *syncDataTypeForDataclass(void);
ACCOUNTSDAEMON_EXPORT void *tetheredSyncSourceTypeForDataType(void);

ACCOUNTSDAEMON_EXPORT @interface ACDAccessPluginManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAccountCache : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAccountNotifier : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAccountSync : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAuthenticationPluginLoader : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAuthenticationPluginManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDClient : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDClientAuthorization : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDClientAuthorizationManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDClientProvider : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDatabase : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDatabaseBackupActivity : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDatabaseInitializer : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDatabasePersistentConfiguration : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDataclassOwnersManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDDataclassOwnersManagerInterface : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDEventLedger : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDKeychain : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDKeychainCache : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDKeychainCleanupActivity : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDKeychainLock : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDKeychainManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDOAuthSigner : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDPreferences : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDQueueDictionary : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDServer : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDTCCUtilities : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDTestManager : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDTransientDatabase : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDUserNotification : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACRemoteDeviceProxy : NSObject @end
ACCOUNTSDAEMON_EXPORT @interface ACDAccountStore : ACAccountStore @end
ACCOUNTSDAEMON_EXPORT @interface ACDLazyArray : NSArray @end
ACCOUNTSDAEMON_EXPORT @interface ACDTimeMachineAccountStore : ACDAccountStore @end

#endif
