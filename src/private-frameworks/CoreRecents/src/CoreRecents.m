/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreRecents/CoreRecents.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreRecents.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* Verified NSString constants (53; names Rung 5, values Rung 4 guest probe). */
CORERECENTS_EXPORT NSString * const CRAcceptedIntroductionsDidChangeNotification = @"com.apple.corerecents.AcceptedIntroductionsChanged";
CORERECENTS_EXPORT NSString * const CRAddressKindEmail = @"email";
CORERECENTS_EXPORT NSString * const CRAddressKindGroup = @"group";
CORERECENTS_EXPORT NSString * const CRAddressKindInstantMessage = @"instantmessage";
CORERECENTS_EXPORT NSString * const CRAddressKindMapLocation = @"map-location";
CORERECENTS_EXPORT NSString * const CRAddressKindPhoneNumber = @"phone";
CORERECENTS_EXPORT NSString * const CRAddressKindURL = @"url";
CORERECENTS_EXPORT NSString * const CRRecentContactKeyAddress = @"address";
CORERECENTS_EXPORT NSString * const CRRecentContactKeyContactID = @"contactID";
CORERECENTS_EXPORT NSString * const CRRecentContactKeyDisplayName = @"displayName";
CORERECENTS_EXPORT NSString * const CRRecentContactKeyKind = @"kind";
CORERECENTS_EXPORT NSString * const CRRecentContactKeyLastSendingAddress = @"sendingAddress";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataCreationTime = @"corerecents:creation-time";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataEventTime = @"corerecents:event-time";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataFrom = @"corerecents:from";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataFromAddress = @"address";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataFromAddressKind = @"kind";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataFromDisplayName = @"displayName";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataReferenceURL = @"corerecents:reference-url";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataSubject = @"corerecents:subject";
CORERECENTS_EXPORT NSString * const CRRecentContactMetadataUpcomingEventIdentifier = @"eventIdentifier";
CORERECENTS_EXPORT NSString * const CRRecentContactsErrorDomain = @"CRRecentContactsErrorDomain";
CORERECENTS_EXPORT NSString * const CRRecentContactsSyncKeyDict = @"synckeydict";
CORERECENTS_EXPORT NSString * const CRRecentContactsSyncKeyDictAddressKey = @"synckeyaddress";
CORERECENTS_EXPORT NSString * const CRRecentContactsSyncKeyDictKindKey = @"synckeykind";
CORERECENTS_EXPORT NSString * const CRRecentContactsSyncKeyDictMembersKey = @"synckeymembers";
CORERECENTS_EXPORT NSString * const CRRecentsAgentMachServiceName = @"com.apple.corerecents.recentsd";
CORERECENTS_EXPORT NSString * const CRRecentsDomainAcceptedIntroductions = @"com.apple.introductions.accepted";
CORERECENTS_EXPORT NSString * const CRRecentsDomainCalendar = @"com.apple.calendar";
CORERECENTS_EXPORT NSString * const CRRecentsDomainEventKitContact = @"com.apple.calendar";
CORERECENTS_EXPORT NSString * const CRRecentsDomainEventKitLocation = @"com.apple.eventkit.osx";
CORERECENTS_EXPORT NSString * const CRRecentsDomainFaceTime = @"com.apple.facetime";
CORERECENTS_EXPORT NSString * const CRRecentsDomainMail = @"com.apple.mail";
CORERECENTS_EXPORT NSString * const CRRecentsDomainMaps = @"com.apple.maps";
CORERECENTS_EXPORT NSString * const CRRecentsDomainMessages = @"com.apple.messages";
CORERECENTS_EXPORT NSString * const CRRecentsDomainPassbook = @"com.apple.passbook";
CORERECENTS_EXPORT NSString * const CRRecentsDomainRemindersLocation = @"com.apple.eventkit.osx";
CORERECENTS_EXPORT NSString * const CRiCloudAccountChangedNotification = @"com.apple.corerecents.iCloudAccountChanged";
CORERECENTS_EXPORT NSString * const _CRAddressArchiveKey = @"address";
CORERECENTS_EXPORT NSString * const _CRContactIDArchiveKey = @"contactID";
CORERECENTS_EXPORT NSString * const _CRDisplayNameArchiveKey = @"displayName";
CORERECENTS_EXPORT NSString * const _CRGroupKindArchiveKey = @"groupKind";
CORERECENTS_EXPORT NSString * const _CRGroupNameArchiveKey = @"groupName";
CORERECENTS_EXPORT NSString * const _CRKindArchiveKey = @"kind";
CORERECENTS_EXPORT NSString * const _CRLastSendingAddressArchiveKey = @"lastSendingAddress";
CORERECENTS_EXPORT NSString * const _CRMembersArchiveKey = @"members";
CORERECENTS_EXPORT NSString * const _CRMetadataArchiveKey = @"metadata";
CORERECENTS_EXPORT NSString * const _CROriginalSourceArchiveKey = @"originalSource";
CORERECENTS_EXPORT NSString * const _CRRawAddressArchiveKey = @"rawAddress";
CORERECENTS_EXPORT NSString * const _CRRecentDatesArchiveKey = @"recentDates";
CORERECENTS_EXPORT NSString * const _CRRecentIDArchiveKey = @"recentID";
CORERECENTS_EXPORT NSString * const _CRRecentsDomainArchiveKey = @"recentsDomain";
CORERECENTS_EXPORT NSString * const _CRWeightArchiveKey = @"weight";

/* GUESS: classified __NSGlobalBlock__ in Rung 4 probe; signatures and behavior unknown. */
CORERECENTS_EXPORT const void * const sCRRecentRecentIdentifier = NULL;
CORERECENTS_EXPORT const void * const sCRRecentSyncKeyDict = NULL;

/* GUESS: presence-only in Rung 4 probe; true types, constness, and values unknown. */
CORERECENTS_EXPORT const void * const CRIsInternalDevice = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMailReceivedAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMailReceivedTrustedAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMailSentAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMailViewedAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMessagesReceivedAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMessagesRespondedAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightMessagesSentAddress = NULL;
CORERECENTS_EXPORT const void * const CRRecentWeightPassbookShippingAddress = NULL;
CORERECENTS_EXPORT const void * const kCRRecentContactMaxDateEvents = NULL;
CORERECENTS_EXPORT const void * const sCRSQLite3MPrintTransform = NULL;

static inline void CoreRecentsForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CORERECENTS_FWD_CLASS(Cls) \
	CORERECENTS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CoreRecentsForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CoreRecentsForwardInvocation(self, inv); } \
	@end

CORERECENTS_FWD_CLASS(CRDRecentContactsLibraryInterface)
CORERECENTS_FWD_CLASS(CRLogging)
CORERECENTS_FWD_CLASS(CRRecentContact)
CORERECENTS_FWD_CLASS(CRRecentContactSorting)
CORERECENTS_FWD_CLASS(CRRecentContactsDomainSupportedAccess)
CORERECENTS_FWD_CLASS(CRRecentContactsLibrary)
CORERECENTS_FWD_CLASS(CRRecentContactsLibraryDiagnosticAccessDecorator)
CORERECENTS_FWD_CLASS(CRRecentContactsLibraryRemoteAccess)
CORERECENTS_FWD_CLASS(CRRecentContactsLibraryUnavailableAccess)
CORERECENTS_FWD_CLASS(CRSQLRow)
CORERECENTS_FWD_CLASS(CRSearchPredicate)
CORERECENTS_FWD_CLASS(CRSearchQuery)
CORERECENTS_FWD_CLASS(_CRAndConjunctionPredicate)
CORERECENTS_FWD_CLASS(_CRMatchTextPredicate)
CORERECENTS_FWD_CLASS(_CROrConjunctionPredicate)
CORERECENTS_FWD_CLASS(_CRSearchCollectionPredicate)

#undef CORERECENTS_FWD_CLASS
