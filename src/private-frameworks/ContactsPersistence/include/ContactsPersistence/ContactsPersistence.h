/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONTACTSPERSISTENCE_H
#define CONTACTSPERSISTENCE_H

#import <Foundation/Foundation.h>
#import <ContactsFoundation/ContactsFoundation.h>
#import <CoreData/CoreData.h>

#ifndef CONTACTSPERSISTENCE_EXPORT
#define CONTACTSPERSISTENCE_EXPORT __attribute__((visibility("default")))
#endif

CONTACTSPERSISTENCE_EXPORT @interface ABCDContainer : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContainerDiff : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContainerPermissions : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContainerUpdate : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDDistributionListConfig : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDLegacyFilesystemImageHelper : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDProviderMetadata : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCustomPropertyDescription : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNACAccountCollection : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNAddPersistentStoreResult : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDCoreDataDeprecations : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabasePreparation : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabasePreparationRequest : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabasePreparationResult : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabaseRemoval : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabaseRemovalRequest : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabaseRemovalResult : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDError : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDFetchRequest : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierRegistrar : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierRegistrarState : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierRegistrationRequest : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierRegistrations : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierSaveDistributor : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDIOSLegacyIdentifierXPCRegistrar : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDInMemoryPersistenceBackend : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDManagedObjectContext : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDManagedObjectContextSaveListener : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDMigrator : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPersistenceContext : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPersistenceMetrics : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPersistenceStack : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPersistentStoreCoordinator : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemoteExchangeSyncPersistentStoreEndpointFactory : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemotePersistence : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemotePersistentStoreDescriptor : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemotePersistentStoreEndpointFactory : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemotePersistentStoreEndpointFetchRequest : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRemotePersistentStoreEndpointFetchResponse : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDTestManagedObjectContextSession : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDTestPersistenceStack : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDURLVerifier : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDVCardSerialization : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNDelegateAccessAccountCollection : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNEmptyAccountCollection : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNOnDiskAccountCollection : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreBuilder : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreCoordinatorCache : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreCoordinatorCacheEntry : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreCoordinatorFactory : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreCoordinatorResult : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreCoordinatorUpdater : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNPersistentStoreDescription : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNTempFileHelper : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface _CNCDURLVerifier : NSObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContactIndex : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDCustomProperty : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDRecordNameFormatter : NSFormatter @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDUnknownProperty : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabaseMarkForRemovalTask : CNTask @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDatabasePreparationTask : CNTask @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDuplicateCustomPropertyMigrator : CNCDMigrator @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDDuplicateInfoCleanupMigrator : CNCDMigrator @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDOwnedObject : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDProviderMetadata : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDRecord : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDService : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDUnifiedContactInfo : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCustomPropertyMigrationTask : CNTask @end
CONTACTSPERSISTENCE_EXPORT @interface CNEWSMapping : NSManagedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDOwnedObject : CNCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDRecord : CNCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDService : CNCDService @end
CONTACTSPERSISTENCE_EXPORT @interface CNEWSContactFolder : CNEWSMapping @end
CONTACTSPERSISTENCE_EXPORT @interface CNEWSItemMapping : CNEWSMapping @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDAddressingGrammar : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDAlertTone : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDCalendarURI : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContactDate : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDCustomPropertyValue : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDDateComponents : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDDeletedRecordLog : ABCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDGroup : ABCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDInfo : ABCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDRelatedName : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDSocialProfile : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDContact : ABCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDContainer : ABCDRecord @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDEmailAddress : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDMessagingAddress : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDNote : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPhoneNumber : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDPostalAddress : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNCDURLAddress : ABCDOwnedObject @end
CONTACTSPERSISTENCE_EXPORT @interface CNEWSContactMapping : CNEWSItemMapping @end
CONTACTSPERSISTENCE_EXPORT @interface CNEWSDistributionListMapping : CNEWSItemMapping @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDContact : CNCDContact @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDEmailAddress : CNCDEmailAddress @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDMessagingAddress : CNCDMessagingAddress @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDNote : CNCDNote @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDPhoneNumber : CNCDPhoneNumber @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDPostalAddress : CNCDPostalAddress @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDSmartGroup : ABCDGroup @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDSubscribedGroup : ABCDGroup @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDURLAddress : CNCDURLAddress @end
CONTACTSPERSISTENCE_EXPORT @interface ABCDSubscribedContact : ABCDContact @end

#endif
