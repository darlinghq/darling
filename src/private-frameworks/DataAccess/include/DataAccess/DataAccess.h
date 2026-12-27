/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DATAACCESS_H
#define DATAACCESS_H

#import <Foundation/Foundation.h>
#import <DataAccessExpress/DataAccessExpress.h>

#ifndef DATAACCESS_EXPORT
#define DATAACCESS_EXPORT __attribute__((visibility("default")))
#endif

DATAACCESS_EXPORT extern NSString * const DAAccountFolderContentsChangedNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountFolderHierarchyChangedNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountFolderHierarchyNeedsUpdateNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountFolderHierarchyNeedsUpdateRequireChangedFoldersNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountFolderUpdatedWithNoChangesNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountPushedFolderPreferencesChangedNotification;
DATAACCESS_EXPORT extern NSString * const DAAccountValidationDomain;
DATAACCESS_EXPORT extern NSString * const DAContactsBundleIdentifier;
DATAACCESS_EXPORT extern NSString * const DAPhoneBundleIdentifier;
DATAACCESS_EXPORT extern NSString * const DAReListenForAccounts;
DATAACCESS_EXPORT extern NSString * const kDAAccountEmailAddress;
DATAACCESS_EXPORT extern NSString * const kDAAccountHost;
DATAACCESS_EXPORT extern NSString * const kDAAccountOldKeychainURLs;
DATAACCESS_EXPORT extern NSString * const kDAAccountPersistentUUID;
DATAACCESS_EXPORT extern NSString * const kDAAccountPersistentUUIDOldKey;
DATAACCESS_EXPORT extern NSString * const kDAAccountPort;
DATAACCESS_EXPORT extern NSString * const kDAAccountStolenDisplayUsername;
DATAACCESS_EXPORT extern NSString * const kDAAccountUseSSL;
DATAACCESS_EXPORT extern NSString * const kDAAccountUseTrustedSSLCertificate;
DATAACCESS_EXPORT extern NSString * const kDAAccountVersion2Key;
DATAACCESS_EXPORT extern NSString * const kDAAccountWasUpgradedFromLegacyAccount;
DATAACCESS_EXPORT extern NSString * const kDAClientNameForChangeInsertion;
DATAACCESS_EXPORT extern NSString * const kDADidAutodiscoverKey;
DATAACCESS_EXPORT extern NSString * const kDAEASEndPointFQDN;
DATAACCESS_EXPORT extern NSString * const kDAEncryptionIdentityPersistentReference;
DATAACCESS_EXPORT extern NSString * const kDAExchangeOAuthSupportedKey;
DATAACCESS_EXPORT extern NSString * const kDAExchangeOAuthURI;
DATAACCESS_EXPORT extern NSString * const kDAExchangeTokenRequestURI;
DATAACCESS_EXPORT extern NSString * const kDAIdentityPersist;
DATAACCESS_EXPORT extern NSString * const kDAIdentityPersistIsManagedByProfile;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogCalendarItemsDownloadedEventName;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogCalendarItemsUploadedEventName;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogContainerID;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogNumberOfItemsChanged;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogSyncAccountClass;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogSyncAccountID;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogSyncAccountName;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogSyncEndEventName;
DATAACCESS_EXPORT extern NSString * const kDAPowerLogSyncStartEventName;
DATAACCESS_EXPORT extern NSString * const kDASigningIdentityPersistentReference;
DATAACCESS_EXPORT extern NSString * const kDATrustSettingsExceptions;
DATAACCESS_EXPORT extern NSString * const kGenericDAAccountType;
DATAACCESS_EXPORT extern NSString * const kGenericDAAccountWithLoggingType;
DATAACCESS_EXPORT extern NSString * const kSubCalCalendarStoreExternalId;

/* GUESS: signatures unknown. */
DATAACCESS_EXPORT void *DAIsRunningInDataAccessD(void);
DATAACCESS_EXPORT void *DAMigrationIsNeeded(void);
DATAACCESS_EXPORT void *DAModelString(void);
DATAACCESS_EXPORT void *DAPerformMigrationOnMacOS(void);
DATAACCESS_EXPORT void *DAProductString(void);
DATAACCESS_EXPORT void *DAStringFromCalEntityType(void);
DATAACCESS_EXPORT void *DAUpdateMigrationVersion(void);
DATAACCESS_EXPORT void *DAUserAgent(void);
DATAACCESS_EXPORT void *DAWeakLinkClass(void);
DATAACCESS_EXPORT void *DAWeakLinkSymbol(void);
DATAACCESS_EXPORT void *_DASecCopyIdentityFromPersist(void);
DATAACCESS_EXPORT void *_DASecDeleteIdentityByPersistentRef(void);
DATAACCESS_EXPORT void *_DASecIdentityCopySSLClientAuthenticationChain(void);
DATAACCESS_EXPORT void *acDataclassForDADataclass(void);
DATAACCESS_EXPORT void *acDataclassesForDADataclasses(void);
DATAACCESS_EXPORT void *addNullRunLoopSourceForRunLoopAndModes(void);
DATAACCESS_EXPORT void *appBundleIDsForDADataclasses(void);
DATAACCESS_EXPORT void *areDADiagnosticsEnabled(void);
DATAACCESS_EXPORT void *daDataclassForACDataclass(void);
DATAACCESS_EXPORT void *daDataclassesForACDataclasses(void);
DATAACCESS_EXPORT void *daDeviceID(void);
DATAACCESS_EXPORT void *dataaccess_get_global_queue(void);
DATAACCESS_EXPORT void *runLoopModesToPerformDelayedSelectorsIn(void);
DATAACCESS_EXPORT void *setDAIsRunningInDataAccessD(void);
DATAACCESS_EXPORT void *sharedDAAccountStore(void);
DATAACCESS_EXPORT void *statusAndErrorIndicatePersistentFolderSyncFailure(void);
DATAACCESS_EXPORT void *statusAndErrorIndicateWeShouldTurnOnReachability(void);
DATAACCESS_EXPORT void *walkUpDAErrorChain(void);

DATAACCESS_EXPORT @interface DAAccount : NSObject @end
DATAACCESS_EXPORT @interface DAAccountChangeHandler : NSObject @end
DATAACCESS_EXPORT @interface DAAccountChangeUpdaterAccountStoreWrapper : NSObject @end
DATAACCESS_EXPORT @interface DAAccountClassNames : NSObject @end
DATAACCESS_EXPORT @interface DAAccountLoader : NSObject @end
DATAACCESS_EXPORT @interface DAAccountMonitor : NSObject @end
DATAACCESS_EXPORT @interface DAAccountUpgrader : NSObject @end
DATAACCESS_EXPORT @interface DAAction : NSObject @end
DATAACCESS_EXPORT @interface DAActivity : NSObject @end
DATAACCESS_EXPORT @interface DAAggDReporter : NSObject @end
DATAACCESS_EXPORT @interface DAAnalyticsReporter : NSObject @end
DATAACCESS_EXPORT @interface DABabysitter : NSObject @end
DATAACCESS_EXPORT @interface DACalDBHelper : NSObject @end
DATAACCESS_EXPORT @interface DADataHandler : NSObject @end
DATAACCESS_EXPORT @interface DAFolder : NSObject @end
DATAACCESS_EXPORT @interface DAKeychain : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBGateKeeper : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBHelper : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcher : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcherCalConcernedParty : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcherDBInfo : NSObject @end
DATAACCESS_EXPORT @interface DAMailMessage : NSObject @end
DATAACCESS_EXPORT @interface DAMailboxFetchSearchResultRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMailboxRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMessageFetchAttachmentRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMessageMoveRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMoveResponse : NSObject @end
DATAACCESS_EXPORT @interface DAPowerAssertionManager : NSObject @end
DATAACCESS_EXPORT @interface DAPriorityManager : NSObject @end
DATAACCESS_EXPORT @interface DAPriorityRequest : NSObject @end
DATAACCESS_EXPORT @interface DAResolveRecipientsRequest : NSObject @end
DATAACCESS_EXPORT @interface DAResolvedRecipient : NSObject @end
DATAACCESS_EXPORT @interface DARunLoopRegistry : NSObject @end
DATAACCESS_EXPORT @interface DAStoreSyncStatusUpdater : NSObject @end
DATAACCESS_EXPORT @interface DATaskManager : NSObject @end
DATAACCESS_EXPORT @interface DATrafficLogger : NSObject @end
DATAACCESS_EXPORT @interface DATransaction : NSObject @end
DATAACCESS_EXPORT @interface DATransactionMonitor : NSObject @end
DATAACCESS_EXPORT @interface DATrustHandler : NSObject @end
DATAACCESS_EXPORT @interface DAUserNotificationInfo : NSObject @end
DATAACCESS_EXPORT @interface DAUserNotificationUtilities : NSObject @end
DATAACCESS_EXPORT @interface DAWaiterWrapper : NSObject @end
DATAACCESS_EXPORT @interface DAiCalendarLogger : NSObject @end
DATAACCESS_EXPORT @interface EventsFolderItemsSyncContext : NSObject @end
DATAACCESS_EXPORT @interface ASAccountActor : DADisableableObject @end
DATAACCESS_EXPORT @interface DADraftMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAEditPropertyAction : DAAction @end
DATAACCESS_EXPORT @interface DAMailboxDeleteMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxFetchMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxGetUpdatesRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxSetFlagsRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMoveAction : DAAction @end
DATAACCESS_EXPORT @interface DAResponse : DAAction @end

#endif
