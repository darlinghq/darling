/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ContactsPersistence/ContactsPersistence.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "ContactsPersistence.m must be compiled with MRC (-fno-objc-arc)"
#endif

CONTACTSPERSISTENCE_EXPORT NSString * const ABCDAccountContainerSuffix = @":ABAccount";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDActivityAlertRingtoneKey = @"com.apple.activityalert.call";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDActivityAlertTextToneKey = @"com.apple.activityalert.text";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDContainerGuardianRestrictedKey = @"guardianRestricted";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDContainerLastSyncDateKey = @"lastSyncDate";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDContainerNameKey = @"name";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDContainerTypeKey = @"type";
CONTACTSPERSISTENCE_EXPORT NSString * const ABCDUnifiedContactInfoEntityName = @"CNCDUnifiedContactInfo";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDActivityAlertKeyRingtone = @"com.apple.activityalert.call";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDActivityAlertKeyTextTone = @"com.apple.activityalert.text";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDActivityAlertKeyToneDictionary = @"toneDictionary";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDAddressingGrammarKeyAddressingGrammar = @"addressingGrammar";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCalendarURIKeyURL = @"url";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalCollectionPath = @"com.apple.collectionpath";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalFilename = @"com.apple.carddavvcf";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalGroupBehavior = @"com.apple.addlInfo";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalHash = @"com.apple.vcardhash";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalModificationTag = @"com.apple.etag";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertyExternalUUID = @"com.apple.uuid";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyCustomPropertySyncStatus = @"com.apple.synced";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyGroupBehaviorAlternateCollection = @"type:AlternateAB";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyGroupBehaviorSharedCollection = @"type:SharedAB";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyGroupBehaviorUserCollection = @"type:UsersAB";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCardDAVLegacyGroupBehaviorUserData = @"type:ServerGroup";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactIOSLegacyIdentifier = @"iOSLegacyIdentifier";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyAddressingGrammar = @"addressingGrammars";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyAlertTone = @"alertTones";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyAvatarRecipeData = @"avatarRecipeData";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyBirthday = @"birthday";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyBirthdayComponents = @"birthdayComponents";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyBirthdayYear = @"birthdayYear";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyBirthdayYearless = @"birthdayYearless";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyCalenderURIs = @"calendarURIs";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyContactIndex = @"contactIndex";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyContainer = @"container";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyContainerWhereContactIsMe = @"containerWhereContactIsMe";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyCropRect = @"cropRect";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyCropRectHash = @"cropRectHash";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyCropRectID = @"cropRectID";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyDates = @"dates";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyDepartment = @"department";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyDistributionListConfigs = @"distributionListConfigs";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyDowntimeWhitelist = @"downtimeWhitelist";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyEmailAddresses = @"emailAddresses";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyFirstName = @"firstName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyIdentitityUniqueId = @"identityUniqueId";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyImageData = @"imageData";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyImageHash = @"imageHash";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyImageReference = @"imageReference";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyImageSyncFailedTime = @"imageSyncFailedTime";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyImageType = @"imageType";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyIndexStringForIndexing = @"stringForIndexing";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyIsCompany = @"isCompany";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyJobTitle = @"jobTitle";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyLastName = @"lastName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyLinkID = @"linkId";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyLunarBirthdayComponents = @"lunarBirthdayComponents";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyMaidenName = @"maidenName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyMemojiMetadata = @"memojiMetadata";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyMessagingAddresses = @"messagingAddresses";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyMiddleName = @"middleName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyNickname = @"nickname";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyNote = @"note";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyOrganization = @"organization";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyParentGroups = @"parentGroups";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhoneNumbers = @"phoneNumbers";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhonemeData = @"phonemeData";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhoneticFirstName = @"phoneticFirstName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhoneticLastName = @"phoneticLastName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhoneticMiddleName = @"phoneticMiddleName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPhoneticOrganization = @"phoneticOrganization";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPostalAddresses = @"postalAddresses";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPreferredApplePersonaIdentifier = @"preferredApplePersonaIdentifier";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPreferredForLinkName = @"preferredForLinkName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPreferredForLinkPhoto = @"preferredForLinkPhoto";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPreferredLikenessSource = @"preferredLikenessSource";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyPrivacyFlags = @"privacyFlags";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyRelatedNames = @"relatedNames";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySensitiveContentConfiguration = @"sensitiveContentConfiguration";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySharedPhotoDisplayPreference = @"sharedPhotoDisplayPreference";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySocialProfile = @"socialProfiles";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySortingFirstName = @"sortingFirstName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySortingLastName = @"sortingLastName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeySuffix = @"suffix";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyThumbnailImageData = @"thumbnailImageData";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyTitle = @"title";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyTmpHomePage = @"tmpHomePage";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyTmpIdentities = @"tmpIdentities";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyURLAddresses = @"urlAddresses";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyWallpaper = @"wallpaper";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyWallpaperSyncFailedTime = @"wallpaperSyncFailedTime";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactKeyWallpaperURI = @"wallpaperURI";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContactStoreDidChangeNotification = @"CNContactStoreDidChangeNotification";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyContacts = @"contacts";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyDeletedRecords = @"deletedRecords";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyExternalIdentifier = @"externalIdentifier";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyGroups = @"groups";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyMe = @"me";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyName = @"name";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyProviderIdentifier = @"providerIdentifier";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyProviderMetadata = @"providerMetadata";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyRemoteLocation = @"remoteLocation";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerKeyType = @"type";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerLocalLocation = @"local";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerRelationshipName = @"container";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDContainerRemoteLocationKey = @"remoteLocation";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCustomPropertyNameKey = @"propertyName";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCustomPropertyRecordTypeKey = @"recordType";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCustomPropertyValueCustomPropertyRelationshipKey = @"customProperty";
CONTACTSPERSISTENCE_EXPORT NSString * const CNCDCustomPropertyValueStringValueKey = @"stringValue";

static inline void ContactsPersistenceForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CONTACTSPERSISTENCE_FWD_CLASS(Cls) \
	CONTACTSPERSISTENCE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { ContactsPersistenceForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { ContactsPersistenceForwardInvocation(self, inv); } \
	@end

CONTACTSPERSISTENCE_FWD_CLASS(ABCDContainer)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContainerDiff)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContainerPermissions)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContainerUpdate)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDDistributionListConfig)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDLegacyFilesystemImageHelper)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDProviderMetadata)
CONTACTSPERSISTENCE_FWD_CLASS(ABCustomPropertyDescription)
CONTACTSPERSISTENCE_FWD_CLASS(CNACAccountCollection)
CONTACTSPERSISTENCE_FWD_CLASS(CNAddPersistentStoreResult)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDCoreDataDeprecations)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabasePreparation)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabasePreparationRequest)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabasePreparationResult)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabaseRemoval)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabaseRemovalRequest)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabaseRemovalResult)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDError)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDFetchRequest)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierRegistrar)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierRegistrarState)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierRegistrationRequest)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierRegistrations)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierSaveDistributor)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDIOSLegacyIdentifierXPCRegistrar)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDInMemoryPersistenceBackend)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDManagedObjectContext)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDManagedObjectContextSaveListener)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDMigrator)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPersistenceContext)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPersistenceMetrics)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPersistenceStack)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPersistentStoreCoordinator)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemoteExchangeSyncPersistentStoreEndpointFactory)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemotePersistence)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemotePersistentStoreDescriptor)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemotePersistentStoreEndpointFactory)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemotePersistentStoreEndpointFetchRequest)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRemotePersistentStoreEndpointFetchResponse)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDTestManagedObjectContextSession)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDTestPersistenceStack)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDURLVerifier)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDVCardSerialization)
CONTACTSPERSISTENCE_FWD_CLASS(CNDelegateAccessAccountCollection)
CONTACTSPERSISTENCE_FWD_CLASS(CNEmptyAccountCollection)
CONTACTSPERSISTENCE_FWD_CLASS(CNOnDiskAccountCollection)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreBuilder)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreCoordinatorCache)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreCoordinatorCacheEntry)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreCoordinatorFactory)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreCoordinatorResult)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreCoordinatorUpdater)
CONTACTSPERSISTENCE_FWD_CLASS(CNPersistentStoreDescription)
CONTACTSPERSISTENCE_FWD_CLASS(CNTempFileHelper)
CONTACTSPERSISTENCE_FWD_CLASS(_CNCDURLVerifier)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContactIndex)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDCustomProperty)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDRecordNameFormatter)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDUnknownProperty)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabaseMarkForRemovalTask)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDatabasePreparationTask)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDuplicateCustomPropertyMigrator)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDDuplicateInfoCleanupMigrator)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDOwnedObject)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDProviderMetadata)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDRecord)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDService)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDUnifiedContactInfo)
CONTACTSPERSISTENCE_FWD_CLASS(CNCustomPropertyMigrationTask)
CONTACTSPERSISTENCE_FWD_CLASS(CNEWSMapping)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDOwnedObject)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDRecord)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDService)
CONTACTSPERSISTENCE_FWD_CLASS(CNEWSContactFolder)
CONTACTSPERSISTENCE_FWD_CLASS(CNEWSItemMapping)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDAddressingGrammar)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDAlertTone)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDCalendarURI)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContactDate)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDCustomPropertyValue)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDDateComponents)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDDeletedRecordLog)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDGroup)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDInfo)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDRelatedName)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDSocialProfile)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDContact)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDContainer)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDEmailAddress)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDMessagingAddress)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDNote)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPhoneNumber)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDPostalAddress)
CONTACTSPERSISTENCE_FWD_CLASS(CNCDURLAddress)
CONTACTSPERSISTENCE_FWD_CLASS(CNEWSContactMapping)
CONTACTSPERSISTENCE_FWD_CLASS(CNEWSDistributionListMapping)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDContact)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDEmailAddress)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDMessagingAddress)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDNote)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDPhoneNumber)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDPostalAddress)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDSmartGroup)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDSubscribedGroup)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDURLAddress)
CONTACTSPERSISTENCE_FWD_CLASS(ABCDSubscribedContact)

#undef CONTACTSPERSISTENCE_FWD_CLASS
