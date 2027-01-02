#import <Foundation/Foundation.h>

NSString * const CNContactPropertyNotFetchedExceptionName = @"CNPropertyNotFetchedException";
NSString * const CNContactNamePrefixKey = @"namePrefix";
NSString * const CNContactGivenNameKey = @"givenName";
NSString * const CNContactMiddleNameKey = @"middleName";
NSString * const CNContactFamilyNameKey = @"familyName";
NSString * const CNContactPreviousFamilyNameKey = @"previousFamilyName";
NSString * const CNContactNameSuffixKey = @"nameSuffix";
NSString * const CNContactNicknameKey = @"nickname";
NSString * const CNContactOrganizationNameKey = @"organizationName";
NSString * const CNContactDepartmentNameKey = @"departmentName";
NSString * const CNContactJobTitleKey = @"jobTitle";
NSString * const CNContactPhoneticGivenNameKey = @"phoneticGivenName";
NSString * const CNContactPhoneticMiddleNameKey = @"phoneticMiddleName";
NSString * const CNContactPhoneticFamilyNameKey = @"phoneticFamilyName";
NSString * const CNContactPhoneticOrganizationNameKey = @"phoneticOrganizationName";
NSString * const CNContactBirthdayKey = @"birthday";
NSString * const CNContactNonGregorianBirthdayKey = @"nonGregorianBirthday";
NSString * const CNContactNoteKey = @"note";
NSString * const CNContactImageDataKey = @"imageData";
NSString * const CNContactThumbnailImageDataKey = @"thumbnailImageData";
NSString * const CNContactImageDataAvailableKey = @"imageDataAvailable";
NSString * const CNContactTypeKey = @"contactType";
NSString * const CNContactPhoneNumbersKey = @"phoneNumbers";
NSString * const CNContactEmailAddressesKey = @"emailAddresses";
NSString * const CNContactPostalAddressesKey = @"postalAddresses";
NSString * const CNContactDatesKey = @"dates";
NSString * const CNContactUrlAddressesKey = @"urlAddresses";
NSString * const CNContactRelationsKey = @"contactRelations";
NSString * const CNContactSocialProfilesKey = @"socialProfiles";
NSString * const CNContactInstantMessageAddressesKey = @"instantMessageAddresses";

// Imported by Mac apps. The values were read by calling dlsym on each constant of
// macOS; nothing here posts the notification yet.
// Test: tests/src/contacts_constants.m
NSString * const CNContactIdentifierKey = @"identifier";
NSString * const CNContactCropRectKey = @"cropRect";
NSString * const CNContactStoreDidChangeNotification = @"CNContactStoreDidChangeNotification";

// Private names that Mac apps import. Test: tests/src/contacts_private_symbols.m
NSString * const CNActionTypeAudioCall = @"AudioCallActionType";
NSString * const CNActionTypeMail = @"MailActionType";
NSString * const CNActionTypeMessage = @"MessageActionType";
NSString * const CNActionTypeTTYCall = @"TTYCallActionType";
NSString * const CNActionTypeTTYRelayCall = @"TTYRelayCallActionType";
NSString * const CNActionTypeVideoCall = @"VideoCallActionType";
NSString * const CNContactMapsDataKey = @"mapsData";
NSString * const CNContactStoreMeContactDidChangeNotification = @"CNContactStoreMeContactDidChangeNotification";
const int32_t CNContactIOSLegacyIdentifierInvalid = -1;
