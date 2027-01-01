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

#import <Contacts/CNMutableContact.h>
#import "CNContactInternal.h"

#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation CNMutableContact

#if __LP64__

// The getters are those of CNContact.
@dynamic contactType, namePrefix, givenName, middleName, familyName, previousFamilyName, nameSuffix, nickname, organizationName, departmentName, jobTitle, phoneticGivenName, phoneticMiddleName, phoneticFamilyName, phoneticOrganizationName, note;
@dynamic phoneNumbers, emailAddresses, postalAddresses, urlAddresses, contactRelations, socialProfiles, instantMessageAddresses, dates, birthday, nonGregorianBirthday, imageData;

#define SETTER(type, name, key) - (void)name:(type)value { [self _setValue:value forContactKey:key]; }

SETTER(NSString *, setNamePrefix, CNContactNamePrefixKey)
SETTER(NSString *, setGivenName, CNContactGivenNameKey)
SETTER(NSString *, setMiddleName, CNContactMiddleNameKey)
SETTER(NSString *, setFamilyName, CNContactFamilyNameKey)
SETTER(NSString *, setPreviousFamilyName, CNContactPreviousFamilyNameKey)
SETTER(NSString *, setNameSuffix, CNContactNameSuffixKey)
SETTER(NSString *, setNickname, CNContactNicknameKey)
SETTER(NSString *, setOrganizationName, CNContactOrganizationNameKey)
SETTER(NSString *, setDepartmentName, CNContactDepartmentNameKey)
SETTER(NSString *, setJobTitle, CNContactJobTitleKey)
SETTER(NSString *, setPhoneticGivenName, CNContactPhoneticGivenNameKey)
SETTER(NSString *, setPhoneticMiddleName, CNContactPhoneticMiddleNameKey)
SETTER(NSString *, setPhoneticFamilyName, CNContactPhoneticFamilyNameKey)
SETTER(NSString *, setPhoneticOrganizationName, CNContactPhoneticOrganizationNameKey)
SETTER(NSString *, setNote, CNContactNoteKey)
SETTER(NSArray *, setPhoneNumbers, CNContactPhoneNumbersKey)
SETTER(NSArray *, setEmailAddresses, CNContactEmailAddressesKey)
SETTER(NSArray *, setPostalAddresses, CNContactPostalAddressesKey)
SETTER(NSArray *, setUrlAddresses, CNContactUrlAddressesKey)
SETTER(NSArray *, setContactRelations, CNContactRelationsKey)
SETTER(NSArray *, setSocialProfiles, CNContactSocialProfilesKey)
SETTER(NSArray *, setInstantMessageAddresses, CNContactInstantMessageAddressesKey)
SETTER(NSArray *, setDates, CNContactDatesKey)
SETTER(NSDateComponents *, setBirthday, CNContactBirthdayKey)
SETTER(NSDateComponents *, setNonGregorianBirthday, CNContactNonGregorianBirthdayKey)
SETTER(NSData *, setImageData, CNContactImageDataKey)

- (void)setContactType:(CNContactType)type
{
	[self _setValue:@(type) forContactKey:CNContactTypeKey];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[CNContact alloc] initWithIdentifier:[self identifier] values:[self _values] availableKeys:[self _availableKeys]];
}

#endif

@end
