// CFLAGS: -Isrc/private-frameworks/ContactsPersistence/include -Isrc/private-frameworks/ContactsFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework ContactsPersistence -framework ContactsFoundation -framework CoreData -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for ContactsPersistence.framework (MRC). */

#if !defined(__LP64__)
#error "contactspersistence.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <ContactsPersistence/ContactsPersistence.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "contactspersistence.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/ContactsPersistence.framework/Versions/A/ContactsPersistence";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_ABCDAccountContainerSuffix", "_ABCDActivityAlertRingtoneKey", "_ABCDActivityAlertTextToneKey", "_ABCDCompareByOrderingIndex",
	"_ABCDCompareByOrderingIndexWithPrimaryFirst", "_ABCDContainerGuardianRestrictedKey", "_ABCDContainerLastSyncDateKey", "_ABCDContainerNameKey",
	"_ABCDContainerTypeKey", "_ABCDRecordPersistentStoreURLTransform", "_ABCDRecordToUniqueIdTransform", "_ABCDSocialProfileEquivalentValues",
	"_ABCDUnifiedContactInfoEntityName", "_ABCustomPropertyDescriptionToPropertyAndTypeReduction", "_ABIsABCDContact", "_ABIsABCDRecord",
	"_CNAccountDescriptionBaseURL", "_CNAccountDescriptionContainerRepresentation", "_CNAccountDescriptionIdentifier",
	"_CNAccountDescriptionIsAccountMine", "_CNAccountDescriptionIsEnabled", "_CNAccountDescriptionIsPersistent", "_CNAccountDescriptionIsServerAccount",
	"_CNAccountDescriptionPersistentStoreURL", "_CNCDActivityAlertKeyRingtone", "_CNCDActivityAlertKeyTextTone", "_CNCDActivityAlertKeyToneDictionary",
	"_CNCDAddressingGrammarKeyAddressingGrammar", "_CNCDCalendarURIKeyURL", "_CNCDCardDAVLegacyCustomPropertyExternalCollectionPath",
	"_CNCDCardDAVLegacyCustomPropertyExternalFilename", "_CNCDCardDAVLegacyCustomPropertyExternalGroupBehavior",
	"_CNCDCardDAVLegacyCustomPropertyExternalHash", "_CNCDCardDAVLegacyCustomPropertyExternalModificationTag",
	"_CNCDCardDAVLegacyCustomPropertyExternalUUID", "_CNCDCardDAVLegacyCustomPropertySyncStatus", "_CNCDCardDAVLegacyGroupBehaviorAlternateCollection",
	"_CNCDCardDAVLegacyGroupBehaviorSharedCollection", "_CNCDCardDAVLegacyGroupBehaviorUserCollection", "_CNCDCardDAVLegacyGroupBehaviorUserData",
	"_CNCDContactIOSLegacyIdentifier", "_CNCDContactKeyAddressingGrammar", "_CNCDContactKeyAlertTone", "_CNCDContactKeyAvatarRecipeData",
	"_CNCDContactKeyBirthday", "_CNCDContactKeyBirthdayComponents", "_CNCDContactKeyBirthdayYear", "_CNCDContactKeyBirthdayYearless",
	"_CNCDContactKeyCalenderURIs", "_CNCDContactKeyContactIndex", "_CNCDContactKeyContainer", "_CNCDContactKeyContainerWhereContactIsMe",
	"_CNCDContactKeyCropRect", "_CNCDContactKeyCropRectHash", "_CNCDContactKeyCropRectID", "_CNCDContactKeyDates", "_CNCDContactKeyDepartment",
	"_CNCDContactKeyDistributionListConfigs", "_CNCDContactKeyDowntimeWhitelist", "_CNCDContactKeyEmailAddresses", "_CNCDContactKeyFirstName",
	"_CNCDContactKeyIdentitityUniqueId", "_CNCDContactKeyImageData", "_CNCDContactKeyImageHash", "_CNCDContactKeyImageReference",
	"_CNCDContactKeyImageSyncFailedTime", "_CNCDContactKeyImageType", "_CNCDContactKeyIndexStringForIndexing", "_CNCDContactKeyIsCompany",
	"_CNCDContactKeyJobTitle", "_CNCDContactKeyLastName", "_CNCDContactKeyLinkID", "_CNCDContactKeyLunarBirthdayComponents", "_CNCDContactKeyMaidenName",
	"_CNCDContactKeyMemojiMetadata", "_CNCDContactKeyMessagingAddresses", "_CNCDContactKeyMiddleName", "_CNCDContactKeyNickname", "_CNCDContactKeyNote",
	"_CNCDContactKeyOrganization", "_CNCDContactKeyParentGroups", "_CNCDContactKeyPhoneNumbers", "_CNCDContactKeyPhonemeData",
	"_CNCDContactKeyPhoneticFirstName", "_CNCDContactKeyPhoneticLastName", "_CNCDContactKeyPhoneticMiddleName", "_CNCDContactKeyPhoneticOrganization",
	"_CNCDContactKeyPostalAddresses", "_CNCDContactKeyPreferredApplePersonaIdentifier", "_CNCDContactKeyPreferredForLinkName",
	"_CNCDContactKeyPreferredForLinkPhoto", "_CNCDContactKeyPreferredLikenessSource", "_CNCDContactKeyPrivacyFlags", "_CNCDContactKeyRelatedNames",
	"_CNCDContactKeySensitiveContentConfiguration", "_CNCDContactKeySharedPhotoDisplayPreference", "_CNCDContactKeySocialProfile",
	"_CNCDContactKeySortingFirstName", "_CNCDContactKeySortingLastName", "_CNCDContactKeySuffix", "_CNCDContactKeyThumbnailImageData",
	"_CNCDContactKeyTitle", "_CNCDContactKeyTmpHomePage", "_CNCDContactKeyTmpIdentities", "_CNCDContactKeyURLAddresses", "_CNCDContactKeyWallpaper",
	"_CNCDContactKeyWallpaperSyncFailedTime", "_CNCDContactKeyWallpaperURI", "_CNCDContactStoreDidChangeNotification", "_CNCDContainerKeyContacts",
	"_CNCDContainerKeyDeletedRecords", "_CNCDContainerKeyExternalIdentifier", "_CNCDContainerKeyGroups", "_CNCDContainerKeyMe", "_CNCDContainerKeyName",
	"_CNCDContainerKeyProviderIdentifier", "_CNCDContainerKeyProviderMetadata", "_CNCDContainerKeyRemoteLocation", "_CNCDContainerKeyType",
	"_CNCDContainerLocalLocation", "_CNCDContainerRelationshipName", "_CNCDContainerRemoteLocationKey", "_CNCDCustomPropertyNameKey",
	"_CNCDCustomPropertyRecordTypeKey", "_CNCDCustomPropertyValueCustomPropertyRelationshipKey", "_CNCDCustomPropertyValueStringValueKey",
	"_CNCDCustomPropertyValueTypeKey", "_CNCDDatabaseRemovalMarkedForRemovalFileAttribute", "_CNCDDateComponentsKeyCalendarIdentifier",
	"_CNCDDateComponentsKeyComponents", "_CNCDDateComponentsKeyDay", "_CNCDDateComponentsKeyEra", "_CNCDDateComponentsKeyIsLeapMonth",
	"_CNCDDateComponentsKeyMonth", "_CNCDDateComponentsKeyYear", "_CNCDDisplayFlagsKey", "_CNCDEmailAddressKeyAddress", "_CNCDEntityNameAbstractGroup",
	"_CNCDEntityNameAccount", "_CNCDEntityNameAddressingGrammar", "_CNCDEntityNameAlertTone", "_CNCDEntityNameCalendarURI", "_CNCDEntityNameContact",
	"_CNCDEntityNameContactDateComponents", "_CNCDEntityNameContactIndex", "_CNCDEntityNameContainer", "_CNCDEntityNameCountry",
	"_CNCDEntityNameCustomProperty", "_CNCDEntityNameCustomPropertyValue", "_CNCDEntityNameDate", "_CNCDEntityNameDateComponents",
	"_CNCDEntityNameDeletedRecordLog", "_CNCDEntityNameDistributionListConfig", "_CNCDEntityNameEmailAddress", "_CNCDEntityNameGroup",
	"_CNCDEntityNameInfo", "_CNCDEntityNameMessagingAddress", "_CNCDEntityNameNote", "_CNCDEntityNamePhoneNumber", "_CNCDEntityNamePostalAddress",
	"_CNCDEntityNamePropertyValue", "_CNCDEntityNameProviderMetadata", "_CNCDEntityNameRecord", "_CNCDEntityNameRelatedName",
	"_CNCDEntityNameRemoteLocation", "_CNCDEntityNameService", "_CNCDEntityNameSmartGroup", "_CNCDEntityNameSocialProfile",
	"_CNCDEntityNameSubscribedContact", "_CNCDEntityNameSubscribedGroup", "_CNCDEntityNameURLAddress", "_CNCDEntityNameUnifiedContactInfo",
	"_CNCDEntityNameUnknownProperty", "_CNCDErrorDomain", "_CNCDErrorUserInfoKeyAffectedPersistentStoreURL",
	"_CNCDErrorUserInfoKeyAffectedRecordIdentifiers", "_CNCDExternalCollectionPathCardDAVLegacyCustomProperty", "_CNCDExternalCollectionPathKey",
	"_CNCDExternalFilenameCardDAVLegacyCustomProperty", "_CNCDExternalFilenameKey", "_CNCDExternalGroupBehaviorCardDAVLegacyCustomProperty",
	"_CNCDExternalGroupBehaviorKey", "_CNCDExternalHashCardDAVLegacyCustomProperty", "_CNCDExternalHashKey", "_CNCDExternalImageURIKey",
	"_CNCDExternalModificationTagCardDAVLegacyCustomProperty", "_CNCDExternalModificationTagKey", "_CNCDExternalRepresentationKey", "_CNCDExternalURIKey",
	"_CNCDExternalUUIDCardDAVLegacyCustomProperty", "_CNCDExternalUUIDKey", "_CNCDGroupKeyChildGroups", "_CNCDGroupKeyContacts", "_CNCDGroupKeyName",
	"_CNCDGroupKeyParentGroups", "_CNCDIOSLegacyIdentifierKey", "_CNCDLocalContainerLocation", "_CNCDMessagingAddressKeyAddress",
	"_CNCDMessagingAddressKeyBundleIdentifiers", "_CNCDMessagingAddressKeyBundleIdentifiersString", "_CNCDMessagingAddressKeyService",
	"_CNCDMessagingAddressKeyTeamIdentifier", "_CNCDMessagingAddressKeyUserIdentifier", "_CNCDNoteKeyContact", "_CNCDNoteKeyText",
	"_CNCDOwnedObjectKeyIOSLegacyIdentifier", "_CNCDOwnedObjectKeyIsPrimary", "_CNCDOwnedObjectKeyLabel", "_CNCDOwnedObjectKeyOrderingIndex",
	"_CNCDOwnedObjectKeyOwner", "_CNCDOwnedObjectKeyUniqueID", "_CNCDOwnedObjectLabelHome", "_CNCDOwnedObjectLabelOther", "_CNCDOwnedObjectLabelWork",
	"_CNCDPersistenceContextIgnoresGuardianRestrictionsKey", "_CNCDPhoneNumberFullNumberKey", "_CNCDPhoneNumberLastFourDigitsKey",
	"_CNCDPostalAddressCityKey", "_CNCDPostalAddressCountryKey", "_CNCDPostalAddressISOCountryCodeKey", "_CNCDPostalAddressKeyCity",
	"_CNCDPostalAddressKeyCountry", "_CNCDPostalAddressKeyISOCountryCode", "_CNCDPostalAddressKeyPostalCode", "_CNCDPostalAddressKeyRegion",
	"_CNCDPostalAddressKeySama", "_CNCDPostalAddressKeyState", "_CNCDPostalAddressKeyStreet", "_CNCDPostalAddressKeySubAdministrativeArea",
	"_CNCDPostalAddressKeySubLocality", "_CNCDPostalAddressPostalCodeKey", "_CNCDPostalAddressStateKey", "_CNCDPostalAddressStreetKey",
	"_CNCDPostalAddressSubAdministrativeAreaKey", "_CNCDPostalAddressSubLocalityKey", "_CNCDRecordKeyContainer", "_CNCDRecordKeyCreationDate",
	"_CNCDRecordKeyCreationDateYear", "_CNCDRecordKeyCreationDateYearless", "_CNCDRecordKeyDisplayFlags", "_CNCDRecordKeyExternalCollectionPath",
	"_CNCDRecordKeyExternalFilename", "_CNCDRecordKeyExternalGroupBehavior", "_CNCDRecordKeyExternalHash", "_CNCDRecordKeyExternalImageURI",
	"_CNCDRecordKeyExternalModificationTag", "_CNCDRecordKeyExternalRepresentation", "_CNCDRecordKeyExternalURI", "_CNCDRecordKeyExternalUUID",
	"_CNCDRecordKeyIOSLegacyIdentifier", "_CNCDRecordKeySyncStatus", "_CNCDRecordKeyUniqueIdentifier", "_CNCDRecordKeyUnknownProperties",
	"_CNCDRelatedNameKeyName", "_CNCDRemotePersistenceServiceName", "_CNCDServiceKeyName", "_CNCDSocialProfileKeyBundleIdentifiers",
	"_CNCDSocialProfileKeyBundleIdentifiersString", "_CNCDSocialProfileKeyCustomValueData", "_CNCDSocialProfileKeyCustomValues",
	"_CNCDSocialProfileKeyCustomValuesData", "_CNCDSocialProfileKeyDisplayName", "_CNCDSocialProfileKeyDisplayValue", "_CNCDSocialProfileKeyServiceName",
	"_CNCDSocialProfileKeyTeamIdentifier", "_CNCDSocialProfileKeyURLString", "_CNCDSocialProfileKeyUserIdentifier", "_CNCDSocialProfileKeyUsername",
	"_CNCDSyncStatusCardDAVLegacyCustomProperty", "_CNCDSyncStatusKey", "_CNCDURLAddressKeyURL", "_CNCDUniqueIdentifierKey",
	"_CNCoreDataImportCompletedKey", "_CNCoreDataMetaDataIOSLegacyIdentifierNamespaceKey", "_CNCoreDataMetaDataVersionKey",
	"_CNEWSContactFolderKeyFolderName", "_CNEWSContactFolderKeySyncFolderItemsSyncState", "_CNEWSContactMappingKeyContactPictureAttachmentId",
	"_CNEWSEntityNameContactFolder", "_CNEWSEntityNameContactMapping", "_CNEWSEntityNameDistributionListMapping", "_CNEWSEntityNameItemMapping",
	"_CNEWSEntityNameMapping", "_CNEWSMappingKeyChangeKey", "_CNEWSMappingKeyContactsIdentifier", "_CNEWSMappingKeyFlags", "_CNEWSMappingKeyItemId",
	"_CNFilenameContactsDatabase", "_CNFilenameExchangeSyncDatabase", "_CNLocalAccountIdentifier", "_CNPathComponentSources",
	"_CNPersistentStoreURLForBaseURLAndIdentifier", "_OBJC_CLASS_$_ABCDAddressingGrammar", "_OBJC_CLASS_$_ABCDAlertTone", "_OBJC_CLASS_$_ABCDCalendarURI",
	"_OBJC_CLASS_$_ABCDContact", "_OBJC_CLASS_$_ABCDContactDate", "_OBJC_CLASS_$_ABCDContactIndex", "_OBJC_CLASS_$_ABCDContainer",
	"_OBJC_CLASS_$_ABCDContainerDiff", "_OBJC_CLASS_$_ABCDContainerPermissions", "_OBJC_CLASS_$_ABCDContainerUpdate", "_OBJC_CLASS_$_ABCDCustomProperty",
	"_OBJC_CLASS_$_ABCDCustomPropertyValue", "_OBJC_CLASS_$_ABCDDateComponents", "_OBJC_CLASS_$_ABCDDeletedRecordLog",
	"_OBJC_CLASS_$_ABCDDistributionListConfig", "_OBJC_CLASS_$_ABCDEmailAddress", "_OBJC_CLASS_$_ABCDGroup", "_OBJC_CLASS_$_ABCDInfo",
	"_OBJC_CLASS_$_ABCDLegacyFilesystemImageHelper", "_OBJC_CLASS_$_ABCDMessagingAddress", "_OBJC_CLASS_$_ABCDNote", "_OBJC_CLASS_$_ABCDOwnedObject",
	"_OBJC_CLASS_$_ABCDPhoneNumber", "_OBJC_CLASS_$_ABCDPostalAddress", "_OBJC_CLASS_$_ABCDProviderMetadata", "_OBJC_CLASS_$_ABCDRecord",
	"_OBJC_CLASS_$_ABCDRecordNameFormatter", "_OBJC_CLASS_$_ABCDRelatedName", "_OBJC_CLASS_$_ABCDService", "_OBJC_CLASS_$_ABCDSmartGroup",
	"_OBJC_CLASS_$_ABCDSocialProfile", "_OBJC_CLASS_$_ABCDSubscribedContact", "_OBJC_CLASS_$_ABCDSubscribedGroup", "_OBJC_CLASS_$_ABCDURLAddress",
	"_OBJC_CLASS_$_ABCDUnknownProperty", "_OBJC_CLASS_$_ABCustomPropertyDescription", "_OBJC_CLASS_$_CNACAccountCollection",
	"_OBJC_CLASS_$_CNAddPersistentStoreResult", "_OBJC_CLASS_$_CNCDContact", "_OBJC_CLASS_$_CNCDContainer", "_OBJC_CLASS_$_CNCDCoreDataDeprecations",
	"_OBJC_CLASS_$_CNCDDatabaseMarkForRemovalTask", "_OBJC_CLASS_$_CNCDDatabasePreparation", "_OBJC_CLASS_$_CNCDDatabasePreparationRequest",
	"_OBJC_CLASS_$_CNCDDatabasePreparationResult", "_OBJC_CLASS_$_CNCDDatabasePreparationTask", "_OBJC_CLASS_$_CNCDDatabaseRemoval",
	"_OBJC_CLASS_$_CNCDDatabaseRemovalRequest", "_OBJC_CLASS_$_CNCDDatabaseRemovalResult", "_OBJC_CLASS_$_CNCDDuplicateCustomPropertyMigrator",
	"_OBJC_CLASS_$_CNCDDuplicateInfoCleanupMigrator", "_OBJC_CLASS_$_CNCDEmailAddress", "_OBJC_CLASS_$_CNCDError", "_OBJC_CLASS_$_CNCDFetchRequest",
	"_OBJC_CLASS_$_CNCDIOSLegacyIdentifierRegistrar", "_OBJC_CLASS_$_CNCDIOSLegacyIdentifierRegistrarState",
	"_OBJC_CLASS_$_CNCDIOSLegacyIdentifierRegistrationRequest", "_OBJC_CLASS_$_CNCDIOSLegacyIdentifierRegistrations",
	"_OBJC_CLASS_$_CNCDIOSLegacyIdentifierSaveDistributor", "_OBJC_CLASS_$_CNCDIOSLegacyIdentifierXPCRegistrar",
	"_OBJC_CLASS_$_CNCDInMemoryPersistenceBackend", "_OBJC_CLASS_$_CNCDManagedObjectContext", "_OBJC_CLASS_$_CNCDManagedObjectContextSaveListener",
	"_OBJC_CLASS_$_CNCDMessagingAddress", "_OBJC_CLASS_$_CNCDMigrator", "_OBJC_CLASS_$_CNCDNote", "_OBJC_CLASS_$_CNCDOwnedObject",
	"_OBJC_CLASS_$_CNCDPersistenceContext", "_OBJC_CLASS_$_CNCDPersistenceMetrics", "_OBJC_CLASS_$_CNCDPersistenceStack",
	"_OBJC_CLASS_$_CNCDPersistentStoreCoordinator", "_OBJC_CLASS_$_CNCDPhoneNumber", "_OBJC_CLASS_$_CNCDPostalAddress",
	"_OBJC_CLASS_$_CNCDProviderMetadata", "_OBJC_CLASS_$_CNCDRecord", "_OBJC_CLASS_$_CNCDRemoteExchangeSyncPersistentStoreEndpointFactory",
	"_OBJC_CLASS_$_CNCDRemotePersistence", "_OBJC_CLASS_$_CNCDRemotePersistentStoreDescriptor", "_OBJC_CLASS_$_CNCDRemotePersistentStoreEndpointFactory",
	"_OBJC_CLASS_$_CNCDRemotePersistentStoreEndpointFetchRequest", "_OBJC_CLASS_$_CNCDRemotePersistentStoreEndpointFetchResponse",
	"_OBJC_CLASS_$_CNCDService", "_OBJC_CLASS_$_CNCDTestManagedObjectContextSession", "_OBJC_CLASS_$_CNCDTestPersistenceStack",
	"_OBJC_CLASS_$_CNCDURLAddress", "_OBJC_CLASS_$_CNCDURLVerifier", "_OBJC_CLASS_$_CNCDUnifiedContactInfo", "_OBJC_CLASS_$_CNCDVCardSerialization",
	"_OBJC_CLASS_$_CNCustomPropertyMigrationTask", "_OBJC_CLASS_$_CNDelegateAccessAccountCollection", "_OBJC_CLASS_$_CNEWSContactFolder",
	"_OBJC_CLASS_$_CNEWSContactMapping", "_OBJC_CLASS_$_CNEWSDistributionListMapping", "_OBJC_CLASS_$_CNEWSItemMapping", "_OBJC_CLASS_$_CNEWSMapping",
	"_OBJC_CLASS_$_CNEmptyAccountCollection", "_OBJC_CLASS_$_CNOnDiskAccountCollection", "_OBJC_CLASS_$_CNPersistentStoreBuilder",
	"_OBJC_CLASS_$_CNPersistentStoreCoordinatorCache", "_OBJC_CLASS_$_CNPersistentStoreCoordinatorCacheEntry",
	"_OBJC_CLASS_$_CNPersistentStoreCoordinatorFactory", "_OBJC_CLASS_$_CNPersistentStoreCoordinatorResult",
	"_OBJC_CLASS_$_CNPersistentStoreCoordinatorUpdater", "_OBJC_CLASS_$_CNPersistentStoreDescription", "_OBJC_CLASS_$_CNTempFileHelper",
	"_OBJC_CLASS_$__CNCDURLVerifier", "_OBJC_METACLASS_$_ABCDAddressingGrammar", "_OBJC_METACLASS_$_ABCDAlertTone", "_OBJC_METACLASS_$_ABCDCalendarURI",
	"_OBJC_METACLASS_$_ABCDContact", "_OBJC_METACLASS_$_ABCDContactDate", "_OBJC_METACLASS_$_ABCDContactIndex", "_OBJC_METACLASS_$_ABCDContainer",
	"_OBJC_METACLASS_$_ABCDContainerDiff", "_OBJC_METACLASS_$_ABCDContainerPermissions", "_OBJC_METACLASS_$_ABCDContainerUpdate",
	"_OBJC_METACLASS_$_ABCDCustomProperty", "_OBJC_METACLASS_$_ABCDCustomPropertyValue", "_OBJC_METACLASS_$_ABCDDateComponents",
	"_OBJC_METACLASS_$_ABCDDeletedRecordLog", "_OBJC_METACLASS_$_ABCDDistributionListConfig", "_OBJC_METACLASS_$_ABCDEmailAddress",
	"_OBJC_METACLASS_$_ABCDGroup", "_OBJC_METACLASS_$_ABCDInfo", "_OBJC_METACLASS_$_ABCDLegacyFilesystemImageHelper",
	"_OBJC_METACLASS_$_ABCDMessagingAddress", "_OBJC_METACLASS_$_ABCDNote", "_OBJC_METACLASS_$_ABCDOwnedObject", "_OBJC_METACLASS_$_ABCDPhoneNumber",
	"_OBJC_METACLASS_$_ABCDPostalAddress", "_OBJC_METACLASS_$_ABCDProviderMetadata", "_OBJC_METACLASS_$_ABCDRecord",
	"_OBJC_METACLASS_$_ABCDRecordNameFormatter", "_OBJC_METACLASS_$_ABCDRelatedName", "_OBJC_METACLASS_$_ABCDService", "_OBJC_METACLASS_$_ABCDSmartGroup",
	"_OBJC_METACLASS_$_ABCDSocialProfile", "_OBJC_METACLASS_$_ABCDSubscribedContact", "_OBJC_METACLASS_$_ABCDSubscribedGroup",
	"_OBJC_METACLASS_$_ABCDURLAddress", "_OBJC_METACLASS_$_ABCDUnknownProperty", "_OBJC_METACLASS_$_ABCustomPropertyDescription",
	"_OBJC_METACLASS_$_CNACAccountCollection", "_OBJC_METACLASS_$_CNAddPersistentStoreResult", "_OBJC_METACLASS_$_CNCDContact",
	"_OBJC_METACLASS_$_CNCDContainer", "_OBJC_METACLASS_$_CNCDCoreDataDeprecations", "_OBJC_METACLASS_$_CNCDDatabaseMarkForRemovalTask",
	"_OBJC_METACLASS_$_CNCDDatabasePreparation", "_OBJC_METACLASS_$_CNCDDatabasePreparationRequest", "_OBJC_METACLASS_$_CNCDDatabasePreparationResult",
	"_OBJC_METACLASS_$_CNCDDatabasePreparationTask", "_OBJC_METACLASS_$_CNCDDatabaseRemoval", "_OBJC_METACLASS_$_CNCDDatabaseRemovalRequest",
	"_OBJC_METACLASS_$_CNCDDatabaseRemovalResult", "_OBJC_METACLASS_$_CNCDDuplicateCustomPropertyMigrator",
	"_OBJC_METACLASS_$_CNCDDuplicateInfoCleanupMigrator", "_OBJC_METACLASS_$_CNCDEmailAddress", "_OBJC_METACLASS_$_CNCDError",
	"_OBJC_METACLASS_$_CNCDFetchRequest", "_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierRegistrar", "_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierRegistrarState",
	"_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierRegistrationRequest", "_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierRegistrations",
	"_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierSaveDistributor", "_OBJC_METACLASS_$_CNCDIOSLegacyIdentifierXPCRegistrar",
	"_OBJC_METACLASS_$_CNCDInMemoryPersistenceBackend", "_OBJC_METACLASS_$_CNCDManagedObjectContext",
	"_OBJC_METACLASS_$_CNCDManagedObjectContextSaveListener", "_OBJC_METACLASS_$_CNCDMessagingAddress", "_OBJC_METACLASS_$_CNCDMigrator",
	"_OBJC_METACLASS_$_CNCDNote", "_OBJC_METACLASS_$_CNCDOwnedObject", "_OBJC_METACLASS_$_CNCDPersistenceContext",
	"_OBJC_METACLASS_$_CNCDPersistenceMetrics", "_OBJC_METACLASS_$_CNCDPersistenceStack", "_OBJC_METACLASS_$_CNCDPersistentStoreCoordinator",
	"_OBJC_METACLASS_$_CNCDPhoneNumber", "_OBJC_METACLASS_$_CNCDPostalAddress", "_OBJC_METACLASS_$_CNCDProviderMetadata", "_OBJC_METACLASS_$_CNCDRecord",
	"_OBJC_METACLASS_$_CNCDRemoteExchangeSyncPersistentStoreEndpointFactory", "_OBJC_METACLASS_$_CNCDRemotePersistence",
	"_OBJC_METACLASS_$_CNCDRemotePersistentStoreDescriptor", "_OBJC_METACLASS_$_CNCDRemotePersistentStoreEndpointFactory",
	"_OBJC_METACLASS_$_CNCDRemotePersistentStoreEndpointFetchRequest", "_OBJC_METACLASS_$_CNCDRemotePersistentStoreEndpointFetchResponse",
	"_OBJC_METACLASS_$_CNCDService", "_OBJC_METACLASS_$_CNCDTestManagedObjectContextSession", "_OBJC_METACLASS_$_CNCDTestPersistenceStack",
	"_OBJC_METACLASS_$_CNCDURLAddress", "_OBJC_METACLASS_$_CNCDURLVerifier", "_OBJC_METACLASS_$_CNCDUnifiedContactInfo",
	"_OBJC_METACLASS_$_CNCDVCardSerialization", "_OBJC_METACLASS_$_CNCustomPropertyMigrationTask", "_OBJC_METACLASS_$_CNDelegateAccessAccountCollection",
	"_OBJC_METACLASS_$_CNEWSContactFolder", "_OBJC_METACLASS_$_CNEWSContactMapping", "_OBJC_METACLASS_$_CNEWSDistributionListMapping",
	"_OBJC_METACLASS_$_CNEWSItemMapping", "_OBJC_METACLASS_$_CNEWSMapping", "_OBJC_METACLASS_$_CNEmptyAccountCollection",
	"_OBJC_METACLASS_$_CNOnDiskAccountCollection", "_OBJC_METACLASS_$_CNPersistentStoreBuilder", "_OBJC_METACLASS_$_CNPersistentStoreCoordinatorCache",
	"_OBJC_METACLASS_$_CNPersistentStoreCoordinatorCacheEntry", "_OBJC_METACLASS_$_CNPersistentStoreCoordinatorFactory",
	"_OBJC_METACLASS_$_CNPersistentStoreCoordinatorResult", "_OBJC_METACLASS_$_CNPersistentStoreCoordinatorUpdater",
	"_OBJC_METACLASS_$_CNPersistentStoreDescription", "_OBJC_METACLASS_$_CNTempFileHelper", "_OBJC_METACLASS_$__CNCDURLVerifier",
	"_kABAddressingGrammarsRelationshipName", "_kABAlertToneRelationshipName", "_kABAlternateBirthdayRelationshipName",
	"_kABCDContactBirthdayComponentsKey", "_kABCDContactBirthdayKey", "_kABCDContactBirthdayYearKey", "_kABCDContactBirthdayYearlessKey",
	"_kABCDContactCropRectHashKey", "_kABCDContactCropRectIDKey", "_kABCDContactCropRectKey", "_kABCDContactDepartmentKey", "_kABCDContactFirstNameKey",
	"_kABCDContactIOSLegacyIdentifier", "_kABCDContactIdentitityUniqueIdKey", "_kABCDContactImageDataKey", "_kABCDContactImageReferenceKey",
	"_kABCDContactJobTitleKey", "_kABCDContactLastNameKey", "_kABCDContactLinkIDKey", "_kABCDContactMaidenNameKey", "_kABCDContactMiddleNameKey",
	"_kABCDContactNicknameKey", "_kABCDContactOrganizationKey", "_kABCDContactPhonemeDataKey", "_kABCDContactPhoneticFirstNameKey",
	"_kABCDContactPhoneticLastNameKey", "_kABCDContactPhoneticMiddleNameKey", "_kABCDContactPhoneticOrganizationKey",
	"_kABCDContactPreferredApplePersonaIdentifierKey", "_kABCDContactPreferredForLinkNameKey", "_kABCDContactPreferredForLinkPhotoKey",
	"_kABCDContactPreferredLikenessSourceKey", "_kABCDContactPrivacyFlagsKey", "_kABCDContactSortingFirstNameKey", "_kABCDContactSortingLastNameKey",
	"_kABCDContactSuffixKey", "_kABCDContactThumbnailImageDataKey", "_kABCDContactTitleKey", "_kABCDContactTmpHomePageKey",
	"_kABCDContactTmpIdentitiesKey", "_kABCDInstantMessagingAddressAddressKey", "_kABCDInstantMessagingAddressBundleIdentifiersKey",
	"_kABCDInstantMessagingAddressBundleIdentifiersStringKey", "_kABCDInstantMessagingAddressTeamIdentifierKey",
	"_kABCDInstantMessagingAddressUserIdentifierKey", "_kABCDSocialProfileBundleIdentifiersKey", "_kABCDSocialProfileCustomValueDataKey",
	"_kABCDSocialProfileCustomValuesDataKey", "_kABCDSocialProfileCustomValuesKey", "_kABCDSocialProfileDisplayNameKey",
	"_kABCDSocialProfileDisplayValueKey", "_kABCDSocialProfileServiceNameKey", "_kABCDSocialProfileTeamIdentifierKey", "_kABCDSocialProfileURLStringKey",
	"_kABCDSocialProfileUserIdentifierKey", "_kABCDSocialProfileUsernameKey", "_kABCDURLAddressURLKey", "_kABCalenderURIsRelationshipName",
	"_kABContactIndexRelationshipName", "_kABContainerRecordType", "_kABContainerRelationshipName", "_kABContainerWhereContactIsMeRelationshipName",
	"_kABCoreDataAbstractGroupEntityName", "_kABCoreDataAccountEntityName", "_kABCoreDataAddressingGrammarEntityName", "_kABCoreDataAlertToneEntityName",
	"_kABCoreDataCalendarURIEntityName", "_kABCoreDataContactDateComponentsEntityName", "_kABCoreDataContactEntityName",
	"_kABCoreDataContactIndexEntityName", "_kABCoreDataContainerEntityName", "_kABCoreDataCountryEntityName", "_kABCoreDataCustomPropertyEntityName",
	"_kABCoreDataCustomPropertyValueEntityName", "_kABCoreDataDateComponentsEntityName", "_kABCoreDataDateEntityName",
	"_kABCoreDataDeletedRecordLogEntityName", "_kABCoreDataDistributionListConfigEntityName", "_kABCoreDataEmailAddressEntityName",
	"_kABCoreDataGroupEntityName", "_kABCoreDataInfoEntityName", "_kABCoreDataMessagingAddressEntityName", "_kABCoreDataNoteEntityName",
	"_kABCoreDataPhoneNumberEntityName", "_kABCoreDataPostalAddressEntityName", "_kABCoreDataPropertyValueEntityName", "_kABCoreDataRecordEntityName",
	"_kABCoreDataRelatedNameEntityName", "_kABCoreDataRemoteLocationEntityName", "_kABCoreDataServiceEntityName", "_kABCoreDataSmartGroupEntityName",
	"_kABCoreDataSocialProfileEntityName", "_kABCoreDataSubscribedContactEntityName", "_kABCoreDataSubscribedGroupEntityName",
	"_kABCoreDataURLAddressEntityName", "_kABCoreDataUnknownPropertyEntityName", "_kABDatesRelationshipName",
	"_kABDistributionListConfigsRelationshipName", "_kABEmailAddressesRelationshipName", "_kABGroupRecordType", "_kABInfoRecordType", "_kABLogRecordType",
	"_kABMessagingAddressesRelationshipName", "_kABNoteRelationshipName", "_kABParentGroupsRelationshipName", "_kABPersonRecordType",
	"_kABPhoneNumbersRelationshipName", "_kABPostalAddressesRelationshipName", "_kABRelatedNamesRelationshipName", "_kABSmartGroupRecordType",
	"_kABSocialProfileRelationshipName", "_kABSubscribedGroupRecordType", "_kABSubscribedPersonRecordType", "_kABSubscriptionRecordType",
	"_kABUrlAddresses",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"ABCDAccountContainerSuffix", ":ABAccount"}, {"ABCDActivityAlertRingtoneKey", "com.apple.activityalert.call"},
	{"ABCDActivityAlertTextToneKey", "com.apple.activityalert.text"}, {"ABCDContainerGuardianRestrictedKey", "guardianRestricted"},
	{"ABCDContainerLastSyncDateKey", "lastSyncDate"}, {"ABCDContainerNameKey", "name"}, {"ABCDContainerTypeKey", "type"},
	{"ABCDUnifiedContactInfoEntityName", "CNCDUnifiedContactInfo"}, {"CNCDActivityAlertKeyRingtone", "com.apple.activityalert.call"},
	{"CNCDActivityAlertKeyTextTone", "com.apple.activityalert.text"}, {"CNCDActivityAlertKeyToneDictionary", "toneDictionary"},
	{"CNCDAddressingGrammarKeyAddressingGrammar", "addressingGrammar"}, {"CNCDCalendarURIKeyURL", "url"},
	{"CNCDCardDAVLegacyCustomPropertyExternalCollectionPath", "com.apple.collectionpath"},
	{"CNCDCardDAVLegacyCustomPropertyExternalFilename", "com.apple.carddavvcf"},
	{"CNCDCardDAVLegacyCustomPropertyExternalGroupBehavior", "com.apple.addlInfo"}, {"CNCDCardDAVLegacyCustomPropertyExternalHash", "com.apple.vcardhash"},
	{"CNCDCardDAVLegacyCustomPropertyExternalModificationTag", "com.apple.etag"}, {"CNCDCardDAVLegacyCustomPropertyExternalUUID", "com.apple.uuid"},
	{"CNCDCardDAVLegacyCustomPropertySyncStatus", "com.apple.synced"}, {"CNCDCardDAVLegacyGroupBehaviorAlternateCollection", "type:AlternateAB"},
	{"CNCDCardDAVLegacyGroupBehaviorSharedCollection", "type:SharedAB"}, {"CNCDCardDAVLegacyGroupBehaviorUserCollection", "type:UsersAB"},
	{"CNCDCardDAVLegacyGroupBehaviorUserData", "type:ServerGroup"}, {"CNCDContactIOSLegacyIdentifier", "iOSLegacyIdentifier"},
	{"CNCDContactKeyAddressingGrammar", "addressingGrammars"}, {"CNCDContactKeyAlertTone", "alertTones"},
	{"CNCDContactKeyAvatarRecipeData", "avatarRecipeData"}, {"CNCDContactKeyBirthday", "birthday"},
	{"CNCDContactKeyBirthdayComponents", "birthdayComponents"}, {"CNCDContactKeyBirthdayYear", "birthdayYear"},
	{"CNCDContactKeyBirthdayYearless", "birthdayYearless"}, {"CNCDContactKeyCalenderURIs", "calendarURIs"}, {"CNCDContactKeyContactIndex", "contactIndex"},
	{"CNCDContactKeyContainer", "container"}, {"CNCDContactKeyContainerWhereContactIsMe", "containerWhereContactIsMe"},
	{"CNCDContactKeyCropRect", "cropRect"}, {"CNCDContactKeyCropRectHash", "cropRectHash"}, {"CNCDContactKeyCropRectID", "cropRectID"},
	{"CNCDContactKeyDates", "dates"}, {"CNCDContactKeyDepartment", "department"}, {"CNCDContactKeyDistributionListConfigs", "distributionListConfigs"},
	{"CNCDContactKeyDowntimeWhitelist", "downtimeWhitelist"}, {"CNCDContactKeyEmailAddresses", "emailAddresses"}, {"CNCDContactKeyFirstName", "firstName"},
	{"CNCDContactKeyIdentitityUniqueId", "identityUniqueId"}, {"CNCDContactKeyImageData", "imageData"}, {"CNCDContactKeyImageHash", "imageHash"},
	{"CNCDContactKeyImageReference", "imageReference"}, {"CNCDContactKeyImageSyncFailedTime", "imageSyncFailedTime"},
	{"CNCDContactKeyImageType", "imageType"}, {"CNCDContactKeyIndexStringForIndexing", "stringForIndexing"}, {"CNCDContactKeyIsCompany", "isCompany"},
	{"CNCDContactKeyJobTitle", "jobTitle"}, {"CNCDContactKeyLastName", "lastName"}, {"CNCDContactKeyLinkID", "linkId"},
	{"CNCDContactKeyLunarBirthdayComponents", "lunarBirthdayComponents"}, {"CNCDContactKeyMaidenName", "maidenName"},
	{"CNCDContactKeyMemojiMetadata", "memojiMetadata"}, {"CNCDContactKeyMessagingAddresses", "messagingAddresses"},
	{"CNCDContactKeyMiddleName", "middleName"}, {"CNCDContactKeyNickname", "nickname"}, {"CNCDContactKeyNote", "note"},
	{"CNCDContactKeyOrganization", "organization"}, {"CNCDContactKeyParentGroups", "parentGroups"}, {"CNCDContactKeyPhoneNumbers", "phoneNumbers"},
	{"CNCDContactKeyPhonemeData", "phonemeData"}, {"CNCDContactKeyPhoneticFirstName", "phoneticFirstName"},
	{"CNCDContactKeyPhoneticLastName", "phoneticLastName"}, {"CNCDContactKeyPhoneticMiddleName", "phoneticMiddleName"},
	{"CNCDContactKeyPhoneticOrganization", "phoneticOrganization"}, {"CNCDContactKeyPostalAddresses", "postalAddresses"},
	{"CNCDContactKeyPreferredApplePersonaIdentifier", "preferredApplePersonaIdentifier"}, {"CNCDContactKeyPreferredForLinkName", "preferredForLinkName"},
	{"CNCDContactKeyPreferredForLinkPhoto", "preferredForLinkPhoto"}, {"CNCDContactKeyPreferredLikenessSource", "preferredLikenessSource"},
	{"CNCDContactKeyPrivacyFlags", "privacyFlags"}, {"CNCDContactKeyRelatedNames", "relatedNames"},
	{"CNCDContactKeySensitiveContentConfiguration", "sensitiveContentConfiguration"},
	{"CNCDContactKeySharedPhotoDisplayPreference", "sharedPhotoDisplayPreference"}, {"CNCDContactKeySocialProfile", "socialProfiles"},
	{"CNCDContactKeySortingFirstName", "sortingFirstName"}, {"CNCDContactKeySortingLastName", "sortingLastName"}, {"CNCDContactKeySuffix", "suffix"},
	{"CNCDContactKeyThumbnailImageData", "thumbnailImageData"}, {"CNCDContactKeyTitle", "title"}, {"CNCDContactKeyTmpHomePage", "tmpHomePage"},
	{"CNCDContactKeyTmpIdentities", "tmpIdentities"}, {"CNCDContactKeyURLAddresses", "urlAddresses"}, {"CNCDContactKeyWallpaper", "wallpaper"},
	{"CNCDContactKeyWallpaperSyncFailedTime", "wallpaperSyncFailedTime"}, {"CNCDContactKeyWallpaperURI", "wallpaperURI"},
	{"CNCDContactStoreDidChangeNotification", "CNContactStoreDidChangeNotification"}, {"CNCDContainerKeyContacts", "contacts"},
	{"CNCDContainerKeyDeletedRecords", "deletedRecords"}, {"CNCDContainerKeyExternalIdentifier", "externalIdentifier"},
	{"CNCDContainerKeyGroups", "groups"}, {"CNCDContainerKeyMe", "me"}, {"CNCDContainerKeyName", "name"},
	{"CNCDContainerKeyProviderIdentifier", "providerIdentifier"}, {"CNCDContainerKeyProviderMetadata", "providerMetadata"},
	{"CNCDContainerKeyRemoteLocation", "remoteLocation"}, {"CNCDContainerKeyType", "type"}, {"CNCDContainerLocalLocation", "local"},
	{"CNCDContainerRelationshipName", "container"}, {"CNCDContainerRemoteLocationKey", "remoteLocation"}, {"CNCDCustomPropertyNameKey", "propertyName"},
	{"CNCDCustomPropertyRecordTypeKey", "recordType"}, {"CNCDCustomPropertyValueCustomPropertyRelationshipKey", "customProperty"},
	{"CNCDCustomPropertyValueStringValueKey", "stringValue"}, {"CNCDCustomPropertyValueTypeKey", "valueType"},
	{"CNCDDatabaseRemovalMarkedForRemovalFileAttribute", "com.apple.contacts.marked-for-deletion"},
	{"CNCDDateComponentsKeyCalendarIdentifier", "calendarIdentifier"}, {"CNCDDateComponentsKeyComponents", "components"},
	{"CNCDDateComponentsKeyDay", "day"}, {"CNCDDateComponentsKeyEra", "era"}, {"CNCDDateComponentsKeyIsLeapMonth", "isLeapMonth"},
	{"CNCDDateComponentsKeyMonth", "month"}, {"CNCDDateComponentsKeyYear", "year"}, {"CNCDDisplayFlagsKey", "displayFlags"},
	{"CNCDEmailAddressKeyAddress", "address"}, {"CNCDEntityNameAbstractGroup", "ABCDAbstractGroup"}, {"CNCDEntityNameAccount", "CNCDAccount"},
	{"CNCDEntityNameAddressingGrammar", "ABCDAddressingGrammar"}, {"CNCDEntityNameAlertTone", "ABCDAlertTone"},
	{"CNCDEntityNameCalendarURI", "ABCDCalendarURI"}, {"CNCDEntityNameContact", "ABCDContact"},
	{"CNCDEntityNameContactDateComponents", "ABCDContactDateComponents"}, {"CNCDEntityNameContactIndex", "ABCDContactIndex"},
	{"CNCDEntityNameContainer", "CNCDContainer"}, {"CNCDEntityNameCountry", "ABCDCountry"}, {"CNCDEntityNameCustomProperty", "ABCDCustomProperty"},
	{"CNCDEntityNameCustomPropertyValue", "ABCDCustomPropertyValue"}, {"CNCDEntityNameDate", "ABCDContactDate"},
	{"CNCDEntityNameDateComponents", "ABCDDateComponents"}, {"CNCDEntityNameDeletedRecordLog", "ABCDDeletedRecordLog"},
	{"CNCDEntityNameDistributionListConfig", "ABCDDistributionListConfig"}, {"CNCDEntityNameEmailAddress", "ABCDEmailAddress"},
	{"CNCDEntityNameGroup", "ABCDGroup"}, {"CNCDEntityNameInfo", "ABCDInfo"}, {"CNCDEntityNameMessagingAddress", "ABCDMessagingAddress"},
	{"CNCDEntityNameNote", "ABCDNote"}, {"CNCDEntityNamePhoneNumber", "ABCDPhoneNumber"}, {"CNCDEntityNamePostalAddress", "ABCDPostalAddress"},
	{"CNCDEntityNamePropertyValue", "ABCDPropertyValue"}, {"CNCDEntityNameProviderMetadata", "CNCDProviderMetadata"},
	{"CNCDEntityNameRecord", "ABCDRecord"}, {"CNCDEntityNameRelatedName", "ABCDRelatedName"}, {"CNCDEntityNameRemoteLocation", "ABCDRemoteLocation"},
	{"CNCDEntityNameService", "ABCDService"}, {"CNCDEntityNameSmartGroup", "ABCDSmartGroup"}, {"CNCDEntityNameSocialProfile", "ABCDSocialProfile"},
	{"CNCDEntityNameSubscribedContact", "ABCDSubscribedContact"}, {"CNCDEntityNameSubscribedGroup", "ABCDSubscribedGroup"},
	{"CNCDEntityNameURLAddress", "ABCDURLAddress"}, {"CNCDEntityNameUnifiedContactInfo", "CNCDUnifiedContactInfo"},
	{"CNCDEntityNameUnknownProperty", "ABCDUnknownProperty"}, {"CNCDErrorDomain", "com.apple.contacts.persistence"},
	{"CNCDErrorUserInfoKeyAffectedPersistentStoreURL", "AffectedPersistentStoreURL"},
	{"CNCDErrorUserInfoKeyAffectedRecordIdentifiers", "AffectedRecordIdentifiers"},
	{"CNCDExternalCollectionPathCardDAVLegacyCustomProperty", "com.apple.collectionpath"}, {"CNCDExternalCollectionPathKey", "externalCollectionPath"},
	{"CNCDExternalFilenameCardDAVLegacyCustomProperty", "com.apple.carddavvcf"}, {"CNCDExternalFilenameKey", "externalFilename"},
	{"CNCDExternalGroupBehaviorCardDAVLegacyCustomProperty", "com.apple.addlInfo"}, {"CNCDExternalGroupBehaviorKey", "externalGroupBehavior"},
	{"CNCDExternalHashCardDAVLegacyCustomProperty", "com.apple.vcardhash"}, {"CNCDExternalHashKey", "externalHash"},
	{"CNCDExternalImageURIKey", "externalImageURI"}, {"CNCDExternalModificationTagCardDAVLegacyCustomProperty", "com.apple.etag"},
	{"CNCDExternalModificationTagKey", "externalModificationTag"}, {"CNCDExternalRepresentationKey", "externalRepresentation"},
	{"CNCDExternalURIKey", "externalURI"}, {"CNCDExternalUUIDCardDAVLegacyCustomProperty", "com.apple.uuid"}, {"CNCDExternalUUIDKey", "externalUUID"},
	{"CNCDGroupKeyChildGroups", "childGroups"}, {"CNCDGroupKeyContacts", "contacts"}, {"CNCDGroupKeyName", "name"},
	{"CNCDGroupKeyParentGroups", "parentGroups"}, {"CNCDIOSLegacyIdentifierKey", "iOSLegacyIdentifier"}, {"CNCDLocalContainerLocation", "local"},
	{"CNCDMessagingAddressKeyAddress", "address"}, {"CNCDMessagingAddressKeyBundleIdentifiers", "bundleIdentifiers"},
	{"CNCDMessagingAddressKeyBundleIdentifiersString", "bundleIdentifiersString"}, {"CNCDMessagingAddressKeyService", "service"},
	{"CNCDMessagingAddressKeyTeamIdentifier", "teamIdentifier"}, {"CNCDMessagingAddressKeyUserIdentifier", "userIdentifier"},
	{"CNCDNoteKeyContact", "contact"}, {"CNCDNoteKeyText", "text"}, {"CNCDOwnedObjectKeyIOSLegacyIdentifier", "iOSLegacyIdentifier"},
	{"CNCDOwnedObjectKeyIsPrimary", "isPrimary"}, {"CNCDOwnedObjectKeyLabel", "label"}, {"CNCDOwnedObjectKeyOrderingIndex", "orderingIndex"},
	{"CNCDOwnedObjectKeyOwner", "owner"}, {"CNCDOwnedObjectKeyUniqueID", "uniqueId"}, {"CNCDOwnedObjectLabelHome", "_$!<Home>!$_"},
	{"CNCDOwnedObjectLabelOther", "_$!<Other>!$_"}, {"CNCDOwnedObjectLabelWork", "_$!<Work>!$_"},
	{"CNCDPersistenceContextIgnoresGuardianRestrictionsKey", "IgnoreGuardianRestrictions"}, {"CNCDPhoneNumberFullNumberKey", "fullNumber"},
	{"CNCDPhoneNumberLastFourDigitsKey", "lastFourDigits"}, {"CNCDPostalAddressCityKey", "city"}, {"CNCDPostalAddressCountryKey", "countryName"},
	{"CNCDPostalAddressISOCountryCodeKey", "countryCode"}, {"CNCDPostalAddressKeyCity", "city"}, {"CNCDPostalAddressKeyCountry", "countryName"},
	{"CNCDPostalAddressKeyISOCountryCode", "countryCode"}, {"CNCDPostalAddressKeyPostalCode", "zipCode"}, {"CNCDPostalAddressKeyRegion", "region"},
	{"CNCDPostalAddressKeySama", "sama"}, {"CNCDPostalAddressKeyState", "state"}, {"CNCDPostalAddressKeyStreet", "street"},
	{"CNCDPostalAddressKeySubAdministrativeArea", "region"}, {"CNCDPostalAddressKeySubLocality", "subLocality"},
	{"CNCDPostalAddressPostalCodeKey", "zipCode"}, {"CNCDPostalAddressStateKey", "state"}, {"CNCDPostalAddressStreetKey", "street"},
	{"CNCDPostalAddressSubAdministrativeAreaKey", "region"}, {"CNCDPostalAddressSubLocalityKey", "subLocality"}, {"CNCDRecordKeyContainer", "container"},
	{"CNCDRecordKeyCreationDate", "creationDate"}, {"CNCDRecordKeyCreationDateYear", "creationDateYear"},
	{"CNCDRecordKeyCreationDateYearless", "creationDateYearless"}, {"CNCDRecordKeyDisplayFlags", "displayFlags"},
	{"CNCDRecordKeyExternalCollectionPath", "externalCollectionPath"}, {"CNCDRecordKeyExternalFilename", "externalFilename"},
	{"CNCDRecordKeyExternalGroupBehavior", "externalGroupBehavior"}, {"CNCDRecordKeyExternalHash", "externalHash"},
	{"CNCDRecordKeyExternalImageURI", "externalImageURI"}, {"CNCDRecordKeyExternalModificationTag", "externalModificationTag"},
	{"CNCDRecordKeyExternalRepresentation", "externalRepresentation"}, {"CNCDRecordKeyExternalURI", "externalURI"},
	{"CNCDRecordKeyExternalUUID", "externalUUID"}, {"CNCDRecordKeyIOSLegacyIdentifier", "iOSLegacyIdentifier"}, {"CNCDRecordKeySyncStatus", "syncStatus"},
	{"CNCDRecordKeyUniqueIdentifier", "uniqueId"}, {"CNCDRecordKeyUnknownProperties", "unknownProperties"}, {"CNCDRelatedNameKeyName", "name"},
	{"CNCDRemotePersistenceServiceName", "com.apple.contactsd.persistence"}, {"CNCDServiceKeyName", "serviceName"},
	{"CNCDSocialProfileKeyBundleIdentifiers", "bundleIdentifiers"}, {"CNCDSocialProfileKeyBundleIdentifiersString", "bundleIdentifiersString"},
	{"CNCDSocialProfileKeyCustomValueData", "customValuesData"}, {"CNCDSocialProfileKeyCustomValues", "customValues"},
	{"CNCDSocialProfileKeyCustomValuesData", "customValuesData"}, {"CNCDSocialProfileKeyDisplayName", "displayname"},
	{"CNCDSocialProfileKeyDisplayValue", "displayValue"}, {"CNCDSocialProfileKeyServiceName", "serviceName"},
	{"CNCDSocialProfileKeyTeamIdentifier", "teamIdentifier"}, {"CNCDSocialProfileKeyURLString", "urlString"},
	{"CNCDSocialProfileKeyUserIdentifier", "userIdentifier"}, {"CNCDSocialProfileKeyUsername", "username"},
	{"CNCDSyncStatusCardDAVLegacyCustomProperty", "com.apple.synced"}, {"CNCDSyncStatusKey", "syncStatus"}, {"CNCDURLAddressKeyURL", "url"},
	{"CNCDUniqueIdentifierKey", "uniqueId"}, {"CNCoreDataImportCompletedKey", "ABCoreDataImportCompleted"},
	{"CNCoreDataMetaDataIOSLegacyIdentifierNamespaceKey", "CNIOSLegacyIdentifierNamespace"}, {"CNCoreDataMetaDataVersionKey", "ABDatabaseVersion"},
	{"CNEWSContactFolderKeyFolderName", "folderName"}, {"CNEWSContactFolderKeySyncFolderItemsSyncState", "syncFolderItemsSyncState"},
	{"CNEWSContactMappingKeyContactPictureAttachmentId", "contactPictureAttachmentId"}, {"CNEWSEntityNameContactFolder", "ContactFolder"},
	{"CNEWSEntityNameContactMapping", "ContactMapping"}, {"CNEWSEntityNameDistributionListMapping", "DistributionListMapping"},
	{"CNEWSEntityNameItemMapping", "ItemMapping"}, {"CNEWSEntityNameMapping", "Mapping"}, {"CNEWSMappingKeyChangeKey", "changeKey"},
	{"CNEWSMappingKeyContactsIdentifier", "addressBookUniqueId"}, {"CNEWSMappingKeyFlags", "flags"}, {"CNEWSMappingKeyItemId", "itemId"},
	{"CNFilenameContactsDatabase", "AddressBook-v22.abcddb"}, {"CNFilenameExchangeSyncDatabase", "ExchangeSync"}, {"CNLocalAccountIdentifier", "_local"},
	{"CNPathComponentSources", "Sources"}, {"kABAddressingGrammarsRelationshipName", "addressingGrammar"}, {"kABAlertToneRelationshipName", "alertTones"},
	{"kABAlternateBirthdayRelationshipName", "lunarBirthdayComponents"}, {"kABCDContactBirthdayComponentsKey", "birthdayComponents"},
	{"kABCDContactBirthdayKey", "birthday"}, {"kABCDContactBirthdayYearKey", "birthdayYear"}, {"kABCDContactBirthdayYearlessKey", "birthdayYearless"},
	{"kABCDContactCropRectHashKey", "cropRectHash"}, {"kABCDContactCropRectIDKey", "cropRectID"}, {"kABCDContactCropRectKey", "cropRect"},
	{"kABCDContactDepartmentKey", "department"}, {"kABCDContactFirstNameKey", "firstName"}, {"kABCDContactIOSLegacyIdentifier", "iOSLegacyIdentifier"},
	{"kABCDContactIdentitityUniqueIdKey", "identityUniqueId"}, {"kABCDContactImageDataKey", "imageData"},
	{"kABCDContactImageReferenceKey", "imageReference"}, {"kABCDContactJobTitleKey", "jobTitle"}, {"kABCDContactLastNameKey", "lastName"},
	{"kABCDContactLinkIDKey", "linkId"}, {"kABCDContactMaidenNameKey", "maidenName"}, {"kABCDContactMiddleNameKey", "middleName"},
	{"kABCDContactNicknameKey", "nickname"}, {"kABCDContactOrganizationKey", "organization"}, {"kABCDContactPhonemeDataKey", "phonemeData"},
	{"kABCDContactPhoneticFirstNameKey", "phoneticFirstName"}, {"kABCDContactPhoneticLastNameKey", "phoneticLastName"},
	{"kABCDContactPhoneticMiddleNameKey", "phoneticMiddleName"}, {"kABCDContactPhoneticOrganizationKey", "phoneticOrganization"},
	{"kABCDContactPreferredApplePersonaIdentifierKey", "preferredApplePersonaIdentifier"}, {"kABCDContactPreferredForLinkNameKey", "preferredForLinkName"},
	{"kABCDContactPreferredForLinkPhotoKey", "preferredForLinkPhoto"}, {"kABCDContactPreferredLikenessSourceKey", "preferredLikenessSource"},
	{"kABCDContactPrivacyFlagsKey", "privacyFlags"}, {"kABCDContactSortingFirstNameKey", "sortingFirstName"},
	{"kABCDContactSortingLastNameKey", "sortingLastName"}, {"kABCDContactSuffixKey", "suffix"},
	{"kABCDContactThumbnailImageDataKey", "thumbnailImageData"}, {"kABCDContactTitleKey", "title"}, {"kABCDContactTmpHomePageKey", "tmpHomePage"},
	{"kABCDContactTmpIdentitiesKey", "tmpIdentities"}, {"kABCDInstantMessagingAddressAddressKey", "address"},
	{"kABCDInstantMessagingAddressBundleIdentifiersKey", "bundleIdentifiers"},
	{"kABCDInstantMessagingAddressBundleIdentifiersStringKey", "bundleIdentifiersString"},
	{"kABCDInstantMessagingAddressTeamIdentifierKey", "teamIdentifier"}, {"kABCDInstantMessagingAddressUserIdentifierKey", "userIdentifier"},
	{"kABCDSocialProfileBundleIdentifiersKey", "bundleIdentifiers"}, {"kABCDSocialProfileCustomValueDataKey", "customValuesData"},
	{"kABCDSocialProfileCustomValuesDataKey", "customValuesData"}, {"kABCDSocialProfileCustomValuesKey", "customValues"},
	{"kABCDSocialProfileDisplayNameKey", "displayname"}, {"kABCDSocialProfileDisplayValueKey", "displayValue"},
	{"kABCDSocialProfileServiceNameKey", "serviceName"}, {"kABCDSocialProfileTeamIdentifierKey", "teamIdentifier"},
	{"kABCDSocialProfileURLStringKey", "urlString"}, {"kABCDSocialProfileUserIdentifierKey", "userIdentifier"},
	{"kABCDSocialProfileUsernameKey", "username"}, {"kABCDURLAddressURLKey", "url"}, {"kABCalenderURIsRelationshipName", "calendarURIs"},
	{"kABContactIndexRelationshipName", "contactIndex"}, {"kABContainerRecordType", "ABContainer"}, {"kABContainerRelationshipName", "container"},
	{"kABContainerWhereContactIsMeRelationshipName", "containerWhereContactIsMe"}, {"kABCoreDataAbstractGroupEntityName", "ABCDAbstractGroup"},
	{"kABCoreDataAccountEntityName", "CNCDAccount"}, {"kABCoreDataAddressingGrammarEntityName", "ABCDAddressingGrammar"},
	{"kABCoreDataAlertToneEntityName", "ABCDAlertTone"}, {"kABCoreDataCalendarURIEntityName", "ABCDCalendarURI"},
	{"kABCoreDataContactDateComponentsEntityName", "ABCDContactDateComponents"}, {"kABCoreDataContactEntityName", "ABCDContact"},
	{"kABCoreDataContactIndexEntityName", "ABCDContactIndex"}, {"kABCoreDataContainerEntityName", "CNCDContainer"},
	{"kABCoreDataCountryEntityName", "ABCDCountry"}, {"kABCoreDataCustomPropertyEntityName", "ABCDCustomProperty"},
	{"kABCoreDataCustomPropertyValueEntityName", "ABCDCustomPropertyValue"}, {"kABCoreDataDateComponentsEntityName", "ABCDDateComponents"},
	{"kABCoreDataDateEntityName", "ABCDContactDate"}, {"kABCoreDataDeletedRecordLogEntityName", "ABCDDeletedRecordLog"},
	{"kABCoreDataDistributionListConfigEntityName", "ABCDDistributionListConfig"}, {"kABCoreDataEmailAddressEntityName", "ABCDEmailAddress"},
	{"kABCoreDataGroupEntityName", "ABCDGroup"}, {"kABCoreDataInfoEntityName", "ABCDInfo"},
	{"kABCoreDataMessagingAddressEntityName", "ABCDMessagingAddress"}, {"kABCoreDataNoteEntityName", "ABCDNote"},
	{"kABCoreDataPhoneNumberEntityName", "ABCDPhoneNumber"}, {"kABCoreDataPostalAddressEntityName", "ABCDPostalAddress"},
	{"kABCoreDataPropertyValueEntityName", "ABCDPropertyValue"}, {"kABCoreDataRecordEntityName", "ABCDRecord"},
	{"kABCoreDataRelatedNameEntityName", "ABCDRelatedName"}, {"kABCoreDataRemoteLocationEntityName", "ABCDRemoteLocation"},
	{"kABCoreDataServiceEntityName", "ABCDService"}, {"kABCoreDataSmartGroupEntityName", "ABCDSmartGroup"},
	{"kABCoreDataSocialProfileEntityName", "ABCDSocialProfile"}, {"kABCoreDataSubscribedContactEntityName", "ABCDSubscribedContact"},
	{"kABCoreDataSubscribedGroupEntityName", "ABCDSubscribedGroup"}, {"kABCoreDataURLAddressEntityName", "ABCDURLAddress"},
	{"kABCoreDataUnknownPropertyEntityName", "ABCDUnknownProperty"}, {"kABDatesRelationshipName", "dates"},
	{"kABDistributionListConfigsRelationshipName", "distributionListConfigs"}, {"kABEmailAddressesRelationshipName", "emailAddresses"},
	{"kABGroupRecordType", "ABGroup"}, {"kABInfoRecordType", "ABInfo"}, {"kABLogRecordType", "ABLog"},
	{"kABMessagingAddressesRelationshipName", "messagingAddresses"}, {"kABNoteRelationshipName", "note"},
	{"kABParentGroupsRelationshipName", "parentGroups"}, {"kABPersonRecordType", "ABPerson"}, {"kABPhoneNumbersRelationshipName", "phoneNumbers"},
	{"kABPostalAddressesRelationshipName", "postalAddresses"}, {"kABRelatedNamesRelationshipName", "relatedNames"},
	{"kABSmartGroupRecordType", "ABSmartGroup"}, {"kABSocialProfileRelationshipName", "socialProfiles"},
	{"kABSubscribedGroupRecordType", "ABSubscribedGroup"}, {"kABSubscribedPersonRecordType", "ABSubscribedPerson"},
	{"kABSubscriptionRecordType", "ABSubscriptionRecord"}, {"kABUrlAddresses", "urlAddresses"},
};

static const char *const kFunctions[] = {
	"ABCDSocialProfileEquivalentValues", "CNPersistentStoreURLForBaseURLAndIdentifier",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 106,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/ContactsFoundation.framework/") && ends_with(nm, "/ContactsFoundation")) ++has_ext;
				else if (strstr(nm, "/CoreData.framework/") && ends_with(nm, "/CoreData")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"ABCDAddressingGrammar", "ABCDOwnedObject"},
	{"ABCDAlertTone", "ABCDOwnedObject"},
	{"ABCDCalendarURI", "ABCDOwnedObject"},
	{"ABCDContact", "CNCDContact"},
	{"ABCDContactDate", "ABCDOwnedObject"},
	{"ABCDContactIndex", "NSManagedObject"},
	{"ABCDCustomProperty", "NSManagedObject"},
	{"ABCDCustomPropertyValue", "ABCDOwnedObject"},
	{"ABCDDateComponents", "ABCDOwnedObject"},
	{"ABCDDeletedRecordLog", "ABCDRecord"},
	{"ABCDEmailAddress", "CNCDEmailAddress"},
	{"ABCDGroup", "ABCDRecord"},
	{"ABCDInfo", "ABCDRecord"},
	{"ABCDMessagingAddress", "CNCDMessagingAddress"},
	{"ABCDNote", "CNCDNote"},
	{"ABCDOwnedObject", "CNCDOwnedObject"},
	{"ABCDPhoneNumber", "CNCDPhoneNumber"},
	{"ABCDPostalAddress", "CNCDPostalAddress"},
	{"ABCDRecord", "CNCDRecord"},
	{"ABCDRecordNameFormatter", "NSFormatter"},
	{"ABCDRelatedName", "ABCDOwnedObject"},
	{"ABCDService", "CNCDService"},
	{"ABCDSmartGroup", "ABCDGroup"},
	{"ABCDSocialProfile", "ABCDOwnedObject"},
	{"ABCDSubscribedContact", "ABCDContact"},
	{"ABCDSubscribedGroup", "ABCDGroup"},
	{"ABCDURLAddress", "CNCDURLAddress"},
	{"ABCDUnknownProperty", "NSManagedObject"},
	{"CNCDContact", "ABCDRecord"},
	{"CNCDContainer", "ABCDRecord"},
	{"CNCDDatabaseMarkForRemovalTask", "CNTask"},
	{"CNCDDatabasePreparationTask", "CNTask"},
	{"CNCDDuplicateCustomPropertyMigrator", "CNCDMigrator"},
	{"CNCDDuplicateInfoCleanupMigrator", "CNCDMigrator"},
	{"CNCDEmailAddress", "ABCDOwnedObject"},
	{"CNCDMessagingAddress", "ABCDOwnedObject"},
	{"CNCDNote", "ABCDOwnedObject"},
	{"CNCDOwnedObject", "NSManagedObject"},
	{"CNCDPhoneNumber", "ABCDOwnedObject"},
	{"CNCDPostalAddress", "ABCDOwnedObject"},
	{"CNCDProviderMetadata", "NSManagedObject"},
	{"CNCDRecord", "NSManagedObject"},
	{"CNCDService", "NSManagedObject"},
	{"CNCDURLAddress", "ABCDOwnedObject"},
	{"CNCDUnifiedContactInfo", "NSManagedObject"},
	{"CNCustomPropertyMigrationTask", "CNTask"},
	{"CNEWSContactFolder", "CNEWSMapping"},
	{"CNEWSContactMapping", "CNEWSItemMapping"},
	{"CNEWSDistributionListMapping", "CNEWSItemMapping"},
	{"CNEWSItemMapping", "CNEWSMapping"},
	{"CNEWSMapping", "NSManagedObject"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	if ([cls isSubclassOfClass:[NSManagedObject class]]) // -init of a managed object without an entity gives nil
		return f + check_fwd_pipe((id)cls, NSSelectorFromString(@"cncdPipeClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cncdClosedClsDirSel"), 1, name);
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cncdPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cncdPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cncdPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cncdPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cncdClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cncdClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cncdClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cncdClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL contactspersistence_test: %d\n", f); return 1; }
		printf("PASS: contactspersistence_test\n");
		return 0;
	}
}
