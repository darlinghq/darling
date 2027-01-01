/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CORERECENTS_H
#define CORERECENTS_H

#import <Foundation/Foundation.h>

#ifndef CORERECENTS_EXPORT
#define CORERECENTS_EXPORT __attribute__((visibility("default")))
#endif

/* Verified NSString constants (53; names Rung 5, values Rung 4 guest probe). */
CORERECENTS_EXPORT extern NSString * const CRAcceptedIntroductionsDidChangeNotification;
CORERECENTS_EXPORT extern NSString * const CRAddressKindEmail;
CORERECENTS_EXPORT extern NSString * const CRAddressKindGroup;
CORERECENTS_EXPORT extern NSString * const CRAddressKindInstantMessage;
CORERECENTS_EXPORT extern NSString * const CRAddressKindMapLocation;
CORERECENTS_EXPORT extern NSString * const CRAddressKindPhoneNumber;
CORERECENTS_EXPORT extern NSString * const CRAddressKindURL;
CORERECENTS_EXPORT extern NSString * const CRRecentContactKeyAddress;
CORERECENTS_EXPORT extern NSString * const CRRecentContactKeyContactID;
CORERECENTS_EXPORT extern NSString * const CRRecentContactKeyDisplayName;
CORERECENTS_EXPORT extern NSString * const CRRecentContactKeyKind;
CORERECENTS_EXPORT extern NSString * const CRRecentContactKeyLastSendingAddress;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataCreationTime;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataEventTime;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataFrom;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataFromAddress;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataFromAddressKind;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataFromDisplayName;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataReferenceURL;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataSubject;
CORERECENTS_EXPORT extern NSString * const CRRecentContactMetadataUpcomingEventIdentifier;
CORERECENTS_EXPORT extern NSString * const CRRecentContactsErrorDomain;
CORERECENTS_EXPORT extern NSString * const CRRecentContactsSyncKeyDict;
CORERECENTS_EXPORT extern NSString * const CRRecentContactsSyncKeyDictAddressKey;
CORERECENTS_EXPORT extern NSString * const CRRecentContactsSyncKeyDictKindKey;
CORERECENTS_EXPORT extern NSString * const CRRecentContactsSyncKeyDictMembersKey;
CORERECENTS_EXPORT extern NSString * const CRRecentsAgentMachServiceName;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainAcceptedIntroductions;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainCalendar;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainEventKitContact;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainEventKitLocation;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainFaceTime;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainMail;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainMaps;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainMessages;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainPassbook;
CORERECENTS_EXPORT extern NSString * const CRRecentsDomainRemindersLocation;
CORERECENTS_EXPORT extern NSString * const CRiCloudAccountChangedNotification;
CORERECENTS_EXPORT extern NSString * const _CRAddressArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRContactIDArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRDisplayNameArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRGroupKindArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRGroupNameArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRKindArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRLastSendingAddressArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRMembersArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRMetadataArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CROriginalSourceArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRRawAddressArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRRecentDatesArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRRecentIDArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRRecentsDomainArchiveKey;
CORERECENTS_EXPORT extern NSString * const _CRWeightArchiveKey;

/* GUESS: classified __NSGlobalBlock__ in Rung 4 probe; signatures and behavior unknown. */
CORERECENTS_EXPORT extern const void * const sCRRecentRecentIdentifier;
CORERECENTS_EXPORT extern const void * const sCRRecentSyncKeyDict;

/* GUESS: presence-only in Rung 4 probe; true types, constness, and values unknown. */
CORERECENTS_EXPORT extern const void * const CRIsInternalDevice;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMailReceivedAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMailReceivedTrustedAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMailSentAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMailViewedAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMessagesReceivedAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMessagesRespondedAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightMessagesSentAddress;
CORERECENTS_EXPORT extern const void * const CRRecentWeightPassbookShippingAddress;
CORERECENTS_EXPORT extern const void * const kCRRecentContactMaxDateEvents;
CORERECENTS_EXPORT extern const void * const sCRSQLite3MPrintTransform;

/* Exported classes (16; names Rung 5, superclasses Rung 4 guest probe). */
CORERECENTS_EXPORT @interface CRDRecentContactsLibraryInterface : NSObject @end
CORERECENTS_EXPORT @interface CRLogging : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContact : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactSorting : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactsDomainSupportedAccess : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactsLibrary : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactsLibraryDiagnosticAccessDecorator : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactsLibraryRemoteAccess : NSObject @end
CORERECENTS_EXPORT @interface CRRecentContactsLibraryUnavailableAccess : NSObject @end
CORERECENTS_EXPORT @interface CRSQLRow : NSObject @end
CORERECENTS_EXPORT @interface CRSearchPredicate : NSObject @end
CORERECENTS_EXPORT @interface CRSearchQuery : NSObject @end
CORERECENTS_EXPORT @interface _CRAndConjunctionPredicate : CRSearchPredicate @end
CORERECENTS_EXPORT @interface _CRMatchTextPredicate : CRSearchPredicate @end
CORERECENTS_EXPORT @interface _CROrConjunctionPredicate : CRSearchPredicate @end
CORERECENTS_EXPORT @interface _CRSearchCollectionPredicate : CRSearchPredicate @end

#endif
