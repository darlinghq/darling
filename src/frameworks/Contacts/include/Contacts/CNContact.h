/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef CONTACTS_CNCONTACT_H
#define CONTACTS_CNCONTACT_H

#import <Foundation/Foundation.h>
#import <Contacts/CNContactRelation.h>
#import <Contacts/CNInstantMessageAddress.h>
#import <Contacts/CNKeyDescriptor.h>
#import <Contacts/CNLabeledValue.h>
#import <Contacts/CNPhoneNumber.h>
#import <Contacts/CNPostalAddress.h>
#import <Contacts/CNSocialProfile.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, CNContactType) {
	CNContactTypePerson,
	CNContactTypeOrganization,
} API_AVAILABLE(macos(10.11));

typedef NS_ENUM(NSInteger, CNContactSortOrder) {
	CNContactSortOrderNone,
	CNContactSortOrderUserDefault,
	CNContactSortOrderGivenName,
	CNContactSortOrderFamilyName,
} API_AVAILABLE(macos(10.11));

// A person or an organization. Reading a property that was not fetched raises CNContactPropertyNotFetchedExceptionName.
API_AVAILABLE(macos(10.11))
@interface CNContact : NSObject <NSCopying, NSMutableCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *identifier;
@property (readonly, NS_NONATOMIC_IOSONLY) CNContactType contactType;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *namePrefix;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *givenName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *middleName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *familyName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *previousFamilyName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *nameSuffix;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *nickname;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *organizationName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *departmentName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *jobTitle;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *phoneticGivenName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *phoneticMiddleName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *phoneticFamilyName;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *phoneticOrganizationName API_AVAILABLE(macos(10.12));
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *note;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<CNPhoneNumber *> *> *phoneNumbers;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<NSString *> *> *emailAddresses;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<CNPostalAddress *> *> *postalAddresses;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<NSString *> *> *urlAddresses;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<CNContactRelation *> *> *contactRelations;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<CNSocialProfile *> *> *socialProfiles;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<CNInstantMessageAddress *> *> *instantMessageAddresses;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSArray<CNLabeledValue<NSDateComponents *> *> *dates;
@property (readonly, nullable, copy, NS_NONATOMIC_IOSONLY) NSDateComponents *birthday;
@property (readonly, nullable, copy, NS_NONATOMIC_IOSONLY) NSDateComponents *nonGregorianBirthday;
@property (readonly, nullable, copy, NS_NONATOMIC_IOSONLY) NSData *imageData;
@property (readonly, nullable, copy, NS_NONATOMIC_IOSONLY) NSData *thumbnailImageData;
@property (readonly, NS_NONATOMIC_IOSONLY) BOOL imageDataAvailable API_AVAILABLE(macos(10.12));

- (BOOL)isKeyAvailable:(NSString *)key;
- (BOOL)areKeysAvailable:(NSArray<id<CNKeyDescriptor>> *)keyDescriptors;
+ (NSString *)localizedStringForKey:(NSString *)key;

+ (NSComparator)comparatorForNameSortOrder:(CNContactSortOrder)sortOrder;
+ (id<CNKeyDescriptor>)descriptorForAllComparatorKeys;

- (BOOL)isUnifiedWithContactWithIdentifier:(NSString *)contactIdentifier;

@end

extern NSString * const CNContactPropertyNotFetchedExceptionName API_AVAILABLE(macos(10.11));

extern NSString * const CNContactIdentifierKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactNamePrefixKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactGivenNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactMiddleNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactFamilyNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPreviousFamilyNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactNameSuffixKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactNicknameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactOrganizationNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactDepartmentNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactJobTitleKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPhoneticGivenNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPhoneticMiddleNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPhoneticFamilyNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPhoneticOrganizationNameKey API_AVAILABLE(macos(10.12));
extern NSString * const CNContactBirthdayKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactNonGregorianBirthdayKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactNoteKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactImageDataKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactThumbnailImageDataKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactImageDataAvailableKey API_AVAILABLE(macos(10.12));
extern NSString * const CNContactTypeKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPhoneNumbersKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactEmailAddressesKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactPostalAddressesKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactDatesKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactUrlAddressesKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactRelationsKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactSocialProfilesKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContactInstantMessageAddressesKey API_AVAILABLE(macos(10.11));

extern NSString * const CNContactPropertyAttribute API_AVAILABLE(macos(10.11));
extern NSString * const CNContactCropRectKey;

NS_ASSUME_NONNULL_END

#endif
