/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DataAccess/DataAccess.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "DataAccess.m must be compiled with MRC (-fno-objc-arc)"
#endif

DATAACCESS_EXPORT NSString * const DAAccountFolderContentsChangedNotification = @"DAAccountFolderContentsChangedNotification";
DATAACCESS_EXPORT NSString * const DAAccountFolderHierarchyChangedNotification = @" DAAccountFolderHierarchyChangedNotification";
DATAACCESS_EXPORT NSString * const DAAccountFolderHierarchyNeedsUpdateNotification = @"DAAccountFolderHierarchyNeedsUpdateNotification";
DATAACCESS_EXPORT NSString * const DAAccountFolderHierarchyNeedsUpdateRequireChangedFoldersNotification = @"DAAccountFolderHierarchyNeedsUpdateRequireChangedFoldersNotification";
DATAACCESS_EXPORT NSString * const DAAccountFolderUpdatedWithNoChangesNotification = @"DAAccountFolderUpdatedWithNoChangesNotification";
DATAACCESS_EXPORT NSString * const DAAccountPushedFolderPreferencesChangedNotification = @"DAAccountPushedFolderPreferencesChangedNotification";
DATAACCESS_EXPORT NSString * const DAAccountValidationDomain = @"DAAccountValidationDomain";
DATAACCESS_EXPORT NSString * const DAContactsBundleIdentifier = @"com.apple.MobileAddressBook";
DATAACCESS_EXPORT NSString * const DAPhoneBundleIdentifier = @"com.apple.mobilephone";
DATAACCESS_EXPORT NSString * const DAReListenForAccounts = @"DAReListenForAccounts";
DATAACCESS_EXPORT NSString * const kDAAccountEmailAddress = @"DAAccountEmailAddress";
DATAACCESS_EXPORT NSString * const kDAAccountHost = @"DAAccountHost";
DATAACCESS_EXPORT NSString * const kDAAccountOldKeychainURLs = @"DAOldKeychainURLs";
DATAACCESS_EXPORT NSString * const kDAAccountPersistentUUID = @"DAAccountPersistentUUID";
DATAACCESS_EXPORT NSString * const kDAAccountPersistentUUIDOldKey = @"DAAccountConfigurationTag";
DATAACCESS_EXPORT NSString * const kDAAccountPort = @"DAAccountPort";
DATAACCESS_EXPORT NSString * const kDAAccountStolenDisplayUsername = @"ACUIDisplayUsername";
DATAACCESS_EXPORT NSString * const kDAAccountUseSSL = @"DAAccountUseSSL";
DATAACCESS_EXPORT NSString * const kDAAccountUseTrustedSSLCertificate = @"DAAccountUseTrustedSSLCertificate";
DATAACCESS_EXPORT NSString * const kDAAccountVersion2Key = @"DAAccountVersion2";
DATAACCESS_EXPORT NSString * const kDAAccountWasUpgradedFromLegacyAccount = @"DAAcountWasUpgradedFromLegacyAccount";
DATAACCESS_EXPORT NSString * const kDAClientNameForChangeInsertion = @"com.apple.dataaccessd.changeinserter";
DATAACCESS_EXPORT NSString * const kDADidAutodiscoverKey = @"DAAccountDidAutodiscover";
DATAACCESS_EXPORT NSString * const kDAEASEndPointFQDN = @"DAEASEndPointFQDN";
DATAACCESS_EXPORT NSString * const kDAEncryptionIdentityPersistentReference = @"DAEncryptionIdentityPersistentReference";
DATAACCESS_EXPORT NSString * const kDAExchangeOAuthSupportedKey = @"DAExchangeOAuthSupportedKey";
DATAACCESS_EXPORT NSString * const kDAExchangeOAuthURI = @"DAExchangeOAuthURI";
DATAACCESS_EXPORT NSString * const kDAExchangeTokenRequestURI = @"DAExchangeOAuthTokenRequestURI";
DATAACCESS_EXPORT NSString * const kDAIdentityPersist = @"DAIdentityPersist";
DATAACCESS_EXPORT NSString * const kDAIdentityPersistIsManagedByProfile = @"DAIdentityPersistIsManagedByProfile";
DATAACCESS_EXPORT NSString * const kDAPowerLogCalendarItemsDownloadedEventName = @"DACalendarItemsDownloaded";
DATAACCESS_EXPORT NSString * const kDAPowerLogCalendarItemsUploadedEventName = @"DACalendarItemsUploaded";
DATAACCESS_EXPORT NSString * const kDAPowerLogContainerID = @"ContainerID";
DATAACCESS_EXPORT NSString * const kDAPowerLogNumberOfItemsChanged = @"NumberOfItemsChanged";
DATAACCESS_EXPORT NSString * const kDAPowerLogSyncAccountClass = @"AccountClass";
DATAACCESS_EXPORT NSString * const kDAPowerLogSyncAccountID = @"AccountID";
DATAACCESS_EXPORT NSString * const kDAPowerLogSyncAccountName = @"AccountName";
DATAACCESS_EXPORT NSString * const kDAPowerLogSyncEndEventName = @"DASyncEnd";
DATAACCESS_EXPORT NSString * const kDAPowerLogSyncStartEventName = @"DASyncStart";
DATAACCESS_EXPORT NSString * const kDASigningIdentityPersistentReference = @"DASigningIdentityPersistentReference";
DATAACCESS_EXPORT NSString * const kDATrustSettingsExceptions = @"DATrustSettingsExceptions";
DATAACCESS_EXPORT NSString * const kGenericDAAccountType = @"GenericDataAccessAccount";
DATAACCESS_EXPORT NSString * const kGenericDAAccountWithLoggingType = @"GenericDataAccessAccountWithLogging";
DATAACCESS_EXPORT NSString * const kSubCalCalendarStoreExternalId = @"Subscribed Calendars";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define DATAACCESS_STUB_FN(fn) DATAACCESS_EXPORT void *fn(void) { return NULL; }
DATAACCESS_STUB_FN(DAIsRunningInDataAccessD)
DATAACCESS_STUB_FN(DAMigrationIsNeeded)
DATAACCESS_STUB_FN(DAModelString)
DATAACCESS_STUB_FN(DAPerformMigrationOnMacOS)
DATAACCESS_STUB_FN(DAProductString)
DATAACCESS_STUB_FN(DAStringFromCalEntityType)
DATAACCESS_STUB_FN(DAUpdateMigrationVersion)
DATAACCESS_STUB_FN(DAUserAgent)
DATAACCESS_STUB_FN(DAWeakLinkClass)
DATAACCESS_STUB_FN(DAWeakLinkSymbol)
DATAACCESS_STUB_FN(_DASecCopyIdentityFromPersist)
DATAACCESS_STUB_FN(_DASecDeleteIdentityByPersistentRef)
DATAACCESS_STUB_FN(_DASecIdentityCopySSLClientAuthenticationChain)
DATAACCESS_STUB_FN(acDataclassForDADataclass)
DATAACCESS_STUB_FN(acDataclassesForDADataclasses)
DATAACCESS_STUB_FN(addNullRunLoopSourceForRunLoopAndModes)
DATAACCESS_STUB_FN(appBundleIDsForDADataclasses)
DATAACCESS_STUB_FN(areDADiagnosticsEnabled)
DATAACCESS_STUB_FN(daDataclassForACDataclass)
DATAACCESS_STUB_FN(daDataclassesForACDataclasses)
DATAACCESS_STUB_FN(daDeviceID)
DATAACCESS_STUB_FN(dataaccess_get_global_queue)
DATAACCESS_STUB_FN(runLoopModesToPerformDelayedSelectorsIn)
DATAACCESS_STUB_FN(setDAIsRunningInDataAccessD)
DATAACCESS_STUB_FN(sharedDAAccountStore)
DATAACCESS_STUB_FN(statusAndErrorIndicatePersistentFolderSyncFailure)
DATAACCESS_STUB_FN(statusAndErrorIndicateWeShouldTurnOnReachability)
DATAACCESS_STUB_FN(walkUpDAErrorChain)
#undef DATAACCESS_STUB_FN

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
