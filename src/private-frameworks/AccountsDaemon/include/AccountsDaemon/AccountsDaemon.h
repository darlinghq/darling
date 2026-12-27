/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ACCOUNTSDAEMON_H
#define ACCOUNTSDAEMON_H

#import <Foundation/Foundation.h>
#import <Accounts/ACAccountStore.h>

#ifndef ACCOUNTSDAEMON_EXPORT
#define ACCOUNTSDAEMON_EXPORT __attribute__((visibility("default")))
#endif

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
