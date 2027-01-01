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

#import <Contacts/CNContact.h>
#import <Contacts/CNMutableContact.h>
#import <Contacts/CNContactRelation.h>
#import <Contacts/CNInstantMessageAddress.h>
#import <Contacts/CNPhoneNumber.h>
#import <Contacts/CNPostalAddress.h>
#import <Contacts/CNSocialProfile.h>
#import <darling-stub-forwarding.h>
#import "CNContactInternal.h"

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNContactPropertyAttribute = @"contactProperty";

// 64-bit only, like the value classes: the instance variables are declared in the @implementation. The 32-bit slice keeps the
// forwarding stub.
#if __LP64__

static NSString * const kIdentifierKey = @"_identifier";
static NSString * const kValuesKey = @"_values";
static NSString * const kAvailableKeysKey = @"_availableKeys";

NSArray *CNContactAllKeys(void)
{
	return @[
		CNContactNamePrefixKey,
		CNContactGivenNameKey,
		CNContactMiddleNameKey,
		CNContactFamilyNameKey,
		CNContactPreviousFamilyNameKey,
		CNContactNameSuffixKey,
		CNContactNicknameKey,
		CNContactOrganizationNameKey,
		CNContactDepartmentNameKey,
		CNContactJobTitleKey,
		CNContactPhoneticGivenNameKey,
		CNContactPhoneticMiddleNameKey,
		CNContactPhoneticFamilyNameKey,
		CNContactPhoneticOrganizationNameKey,
		CNContactNoteKey,
		CNContactPhoneNumbersKey,
		CNContactEmailAddressesKey,
		CNContactPostalAddressesKey,
		CNContactUrlAddressesKey,
		CNContactRelationsKey,
		CNContactSocialProfilesKey,
		CNContactInstantMessageAddressesKey,
		CNContactDatesKey,
		CNContactBirthdayKey,
		CNContactNonGregorianBirthdayKey,
		CNContactImageDataKey,
		CNContactThumbnailImageDataKey,
		CNContactImageDataAvailableKey,
		CNContactTypeKey,
	];
}

// The class that a value of the key must have.
static Class classForKey(NSString *key)
{
	if ([key isEqual:CNContactTypeKey] || [key isEqual:CNContactImageDataAvailableKey])
		return [NSNumber class];
	if ([key isEqual:CNContactBirthdayKey] || [key isEqual:CNContactNonGregorianBirthdayKey])
		return [NSDateComponents class];
	if ([key isEqual:CNContactImageDataKey] || [key isEqual:CNContactThumbnailImageDataKey])
		return [NSData class];
	if ([@[CNContactPhoneNumbersKey, CNContactEmailAddressesKey, CNContactPostalAddressesKey, CNContactUrlAddressesKey, CNContactRelationsKey, CNContactSocialProfilesKey, CNContactInstantMessageAddressesKey, CNContactDatesKey] containsObject:key])
		return [NSArray class];
	return [CNContactAllKeys() containsObject:key] ? [NSString class] : Nil;
}

static BOOL isValidValue(NSString *key, id value)
{
	if (![value isKindOfClass:classForKey(key)])
		return NO;
	if ([value isKindOfClass:[NSArray class]])
	{
		Class wanted = [NSString class];
		if ([key isEqual:CNContactPhoneNumbersKey])
			wanted = [CNPhoneNumber class];
		else if ([key isEqual:CNContactPostalAddressesKey])
			wanted = [CNPostalAddress class];
		else if ([key isEqual:CNContactRelationsKey])
			wanted = [CNContactRelation class];
		else if ([key isEqual:CNContactSocialProfilesKey])
			wanted = [CNSocialProfile class];
		else if ([key isEqual:CNContactInstantMessageAddressesKey])
			wanted = [CNInstantMessageAddress class];
		else if ([key isEqual:CNContactDatesKey])
			wanted = [NSDateComponents class];
		for (id item in value)
			if (![item isKindOfClass:[CNLabeledValue class]] || ![[item value] isKindOfClass:wanted])
				return NO;
	}
	return YES;
}

NSString *CNDescribe(id object, id source, NSArray *keys)
{
	NSMutableString *text = [NSMutableString stringWithFormat:@"<%@ %p", [object class], object];
	for (NSString *key in keys)
	{
		id value = [source valueForKey:key];
		if (value != nil && ![value isEqual:@""])
			[text appendFormat:@"; %@: %@", key, value];
	}
	[text appendString:@">"];
	return text;
}

NSString *CNNameFromKey(NSString *key)
{
	NSMutableString *name = [NSMutableString string];
	NSCharacterSet *upper = [NSCharacterSet uppercaseLetterCharacterSet];
	for (NSUInteger i = 0; i < [key length]; i++)
	{
		NSString *letter = [key substringWithRange:NSMakeRange(i, 1)];
		if (i == 0)
			letter = [letter uppercaseString];
		else if ([upper characterIsMember:[key characterAtIndex:i]] && (![upper characterIsMember:[key characterAtIndex:i - 1]]
			|| (i + 1 < [key length] && ![upper characterIsMember:[key characterAtIndex:i + 1]]))) // an acronym stays together
			letter = [@" " stringByAppendingString:[letter lowercaseString]];
		[name appendString:letter];
	}
	return name;
}

static void storeValue(NSMutableDictionary *values, NSString *key, id value)
{
	if ([value isEqual:@""] || [value isEqual:@[]] || ([key isEqual:CNContactTypeKey] && [value integerValue] == CNContactTypePerson))
		value = nil;
	value = [value copy];
	if (value != nil)
		[values setObject:value forKey:key];
	else
		[values removeObjectForKey:key];
	[value release];
}

// Equal sets of keys mean the same: nil for all keys, and the identifier is not among them because it is always available.
static NSSet *normalisedKeys(NSSet *keys)
{
	if (keys == nil || [[NSSet setWithArray:CNContactAllKeys()] isSubsetOfSet:keys])
		return nil;
	NSMutableSet *result = [NSMutableSet setWithSet:keys];
	[result removeObject:CNContactIdentifierKey];
	return result;
}

@implementation CNContact {
	NSString *_identifier;
	NSMutableDictionary *_values; // without empty values, so that contacts compare equal
	NSSet *_availableKeys; // nil: all
}

- (instancetype)initWithIdentifier:(NSString *)identifier values:(NSDictionary *)values availableKeys:(NSSet *)keys
{
	if ((self = [super init]))
	{
		_identifier = [identifier copy];
		// Equal contacts have equal values and keys: no empty values, no default type and nil for all keys.
		_values = [[NSMutableDictionary alloc] init];
		for (NSString *key in values)
			storeValue(_values, key, [values objectForKey:key]);
		_availableKeys = [normalisedKeys(keys) copy];
	}
	return self;
}

// QUIRK: the identifier is a UUID followed by ":ABPerson". Undocumented; black-box observation on macOS 26.7.3 (tier 2).
// Test: tests/src/contacts_contact.m
- (instancetype)init
{
	return [self initWithIdentifier:[[[NSUUID UUID] UUIDString] stringByAppendingString:@":ABPerson"] values:@{} availableKeys:nil];
}

- (void)dealloc
{
	[_identifier release];
	[_values release];
	[_availableKeys release];
	[super dealloc];
}

- (NSDictionary *)_values
{
	return _values;
}

- (NSSet *)_availableKeys
{
	return _availableKeys;
}

- (NSString *)identifier
{
	return _identifier;
}

- (id)_valueForContactKey:(NSString *)key
{
	if (_availableKeys != nil && ![_availableKeys containsObject:key])
		[NSException raise:CNContactPropertyNotFetchedExceptionName format:@"The contact was fetched without the key %@.", key];
	return [[[_values objectForKey:key] retain] autorelease];
}

// QUIRK: a value of another class, or an array of anything but labeled values of the right class, raises
// an exception. macOS uses a name of its own that has no public source.
// Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contacts_contact.m
// GUESS: setting a property that was not fetched makes it available.
- (void)_setValue:(id)value forContactKey:(NSString *)key
{
	if (value != nil && !isValidValue(key, value))
		[NSException raise:NSInvalidArgumentException format:@"The value of %@ has the wrong type: %@", key, [value class]];
	storeValue(_values, key, value);
	if (_availableKeys != nil && ![_availableKeys containsObject:key])
	{
		NSSet *keys = [normalisedKeys([_availableKeys setByAddingObject:key]) copy];
		[_availableKeys release];
		_availableKeys = keys;
	}
}

#pragma mark Properties

#define STRING(name, key) - (NSString *)name { return [self _valueForContactKey:key] ?: @""; }
#define ARRAY(name, key) - (NSArray *)name { return [self _valueForContactKey:key] ?: @[]; }

STRING(namePrefix, CNContactNamePrefixKey)
STRING(givenName, CNContactGivenNameKey)
STRING(middleName, CNContactMiddleNameKey)
STRING(familyName, CNContactFamilyNameKey)
STRING(previousFamilyName, CNContactPreviousFamilyNameKey)
STRING(nameSuffix, CNContactNameSuffixKey)
STRING(nickname, CNContactNicknameKey)
STRING(organizationName, CNContactOrganizationNameKey)
STRING(departmentName, CNContactDepartmentNameKey)
STRING(jobTitle, CNContactJobTitleKey)
STRING(phoneticGivenName, CNContactPhoneticGivenNameKey)
STRING(phoneticMiddleName, CNContactPhoneticMiddleNameKey)
STRING(phoneticFamilyName, CNContactPhoneticFamilyNameKey)
STRING(phoneticOrganizationName, CNContactPhoneticOrganizationNameKey)
STRING(note, CNContactNoteKey)
ARRAY(phoneNumbers, CNContactPhoneNumbersKey)
ARRAY(emailAddresses, CNContactEmailAddressesKey)
ARRAY(postalAddresses, CNContactPostalAddressesKey)
ARRAY(urlAddresses, CNContactUrlAddressesKey)
ARRAY(contactRelations, CNContactRelationsKey)
ARRAY(socialProfiles, CNContactSocialProfilesKey)
ARRAY(instantMessageAddresses, CNContactInstantMessageAddressesKey)
ARRAY(dates, CNContactDatesKey)

// Date components can be changed, the contact's own must not.
- (NSDateComponents *)birthday { return [[[self _valueForContactKey:CNContactBirthdayKey] copy] autorelease]; }
- (NSDateComponents *)nonGregorianBirthday { return [[[self _valueForContactKey:CNContactNonGregorianBirthdayKey] copy] autorelease]; }
- (NSData *)imageData { return [self _valueForContactKey:CNContactImageDataKey]; }
- (NSData *)thumbnailImageData { return [self _valueForContactKey:CNContactThumbnailImageDataKey]; }
- (CNContactType)contactType { return [[self _valueForContactKey:CNContactTypeKey] integerValue]; }

- (BOOL)imageDataAvailable
{
	if ([self isKeyAvailable:CNContactImageDataKey])
		return [self imageData] != nil;
	return [[self _valueForContactKey:CNContactImageDataAvailableKey] boolValue];
}

#pragma mark Keys

- (BOOL)isKeyAvailable:(NSString *)key
{
	if ([key isEqual:CNContactIdentifierKey])
		return YES;
	return _availableKeys != nil ? [_availableKeys containsObject:key] : [CNContactAllKeys() containsObject:key];
}

- (BOOL)areKeysAvailable:(NSArray<id<CNKeyDescriptor>> *)keyDescriptors
{
	for (NSString *key in CNContactKeysOfDescriptors(keyDescriptors))
		if (![self isKeyAvailable:key])
			return NO;
	return YES;
}

// Darling's own names. nil for the identifier, the thumbnail, imageDataAvailable and a key that is not one of a contact, as on
// macOS 26.7.3 (observed).
+ (NSString *)localizedStringForKey:(NSString *)key
{
	if ([@[CNContactIdentifierKey, CNContactThumbnailImageDataKey, CNContactImageDataAvailableKey] containsObject:key] || ![CNContactAllKeys() containsObject:key])
		return nil;
	return CNNameFromKey(key);
}

+ (id<CNKeyDescriptor>)descriptorForAllComparatorKeys
{
	return CNContactDescriptorForKeys(@[CNContactTypeKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactFamilyNameKey, CNContactNicknameKey,
		CNContactOrganizationNameKey, CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey, CNContactPhoneticFamilyNameKey, CNContactPhoneticOrganizationNameKey]);
}

static NSComparisonResult compareNames(NSString *a, NSString *b)
{
	return [a compare:b options:NSCaseInsensitiveSearch | NSWidthInsensitiveSearch | NSNumericSearch range:NSMakeRange(0, [a length]) locale:[NSLocale currentLocale]];
}

// The names to sort by, most important first.
static NSArray *sortingNames(CNContact *contact, BOOL givenNameFirst)
{
	NSString *given = [contact.phoneticGivenName length] > 0 ? contact.phoneticGivenName : contact.givenName;
	NSString *family = [contact.phoneticFamilyName length] > 0 ? contact.phoneticFamilyName : contact.familyName;
	NSArray *person = givenNameFirst ? @[given, family, contact.middleName] : @[family, given, contact.middleName];
	NSString *phoneticOrganization = contact.phoneticOrganizationName;
	NSArray *organization = @[[phoneticOrganization length] > 0 ? phoneticOrganization : contact.organizationName];
	NSArray *choices = contact.contactType == CNContactTypeOrganization ? @[organization, person, @[contact.nickname]] : @[person, @[contact.nickname], organization];
	for (NSArray *names in choices)
	{
		NSMutableArray *result = [NSMutableArray arrayWithArray:names];
		[result removeObject:@""];
		if ([result count] > 0)
			return result;
	}
	return @[];
}

// QUIRK: a phonetic name comes before the name itself, an organization sorts by its name, a person without a name by
// nickname or else organization, a contact without any of them last, and numbers sort by value. No order and the user's order
// are the order by family name. Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contacts_contact.m
+ (NSComparator)comparatorForNameSortOrder:(CNContactSortOrder)sortOrder
{
	BOOL givenNameFirst = sortOrder == CNContactSortOrderGivenName;
	NSComparator comparator = ^NSComparisonResult(CNContact *a, CNContact *b) {
		NSArray *first = sortingNames(a, givenNameFirst), *second = sortingNames(b, givenNameFirst);
		NSUInteger countA = [first count], countB = [second count];
		if (countA == 0 || countB == 0)
			return countA == countB ? NSOrderedSame : (countA == 0 ? NSOrderedDescending : NSOrderedAscending);
		for (NSUInteger i = 0; i < MIN(countA, countB); i++)
		{
			NSComparisonResult result = compareNames([first objectAtIndex:i], [second objectAtIndex:i]);
			if (result != NSOrderedSame)
				return result;
		}
		if (countA != countB)
			return countA < countB ? NSOrderedAscending : NSOrderedDescending;
		// GUESS: only now does upper or lower case matter.
		return [[first componentsJoinedByString:@" "] localizedStandardCompare:[second componentsJoinedByString:@" "]];
	};
	return [[comparator copy] autorelease];
}

// Contacts are not unified here. macOS too answers NO for the contact's own identifier (observed).
- (BOOL)isUnifiedWithContactWithIdentifier:(NSString *)contactIdentifier
{
	return NO;
}

#pragma mark Copying, comparing, coding

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
	return [[CNMutableContact alloc] initWithIdentifier:_identifier values:_values availableKeys:_availableKeys];
}

// QUIRK: the identifier counts, so two new contacts with the same names are not equal; whether a contact is mutable does
// not count. Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contacts_contact.m
- (BOOL)isEqual:(id)object
{
	if (object == self)
		return YES;
	if (![object isKindOfClass:[CNContact class]])
		return NO;
	CNContact *other = object;
	return [_identifier isEqual:other->_identifier] && [_values isEqual:other->_values]
		&& (_availableKeys == other->_availableKeys || [_availableKeys isEqual:other->_availableKeys]);
}

- (NSUInteger)hash
{
	return [_identifier hash];
}

- (NSString *)description
{
	return CNDescribe(self, _values, @[CNContactGivenNameKey, CNContactFamilyNameKey, CNContactOrganizationNameKey]);
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:kIdentifierKey];
	[coder encodeObject:[NSDictionary dictionaryWithDictionary:_values] forKey:kValuesKey];
	[coder encodeObject:_availableKeys forKey:kAvailableKeysKey];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *valueClasses = [NSSet setWithObjects:[NSDictionary class], [NSArray class], [NSString class], [NSNumber class], [NSData class],
		[NSDateComponents class], [CNLabeledValue class], nil];
	NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:kIdentifierKey];
	NSDictionary *values = [coder decodeObjectOfClasses:valueClasses forKey:kValuesKey];
	NSSet *keys = [coder decodeObjectOfClasses:[NSSet setWithObjects:[NSSet class], [NSString class], nil] forKey:kAvailableKeysKey];
	// The decoder does not check the class of every plain value. No keys means all keys, so a wrong object must not pass.
	BOOL valid = [identifier isKindOfClass:[NSString class]] && [values isKindOfClass:[NSDictionary class]] && (keys == nil || [keys isKindOfClass:[NSSet class]]);
	for (NSString *key in valid ? values : nil)
		if (!isValidValue(key, [values objectForKey:key]))
			valid = NO;
	if (!valid)
	{
		[self release];
		return nil;
	}
	return [self initWithIdentifier:identifier values:values availableKeys:keys];
}

// Darling's own, for ContactsUI: one descriptor for several.
+ (id<CNKeyDescriptor>)_darlingDescriptorForDescriptors:(NSArray *)descriptors
{
	return CNContactDescriptorForKeys([CNContactKeysOfDescriptors(descriptors) allObjects]);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNContact

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
