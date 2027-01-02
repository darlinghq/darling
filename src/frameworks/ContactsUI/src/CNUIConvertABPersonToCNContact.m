// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AddressBook/ABGlobals.h>
#import <AddressBook/ABMultiValue.h>
#import <AddressBook/ABPerson.h>
#import <Contacts/Contacts.h>

static NSArray *labeledValues(ABMultiValue *values, id (^convert)(NSString *))
{
	NSMutableArray *result = [NSMutableArray array];
	for (NSUInteger i = 0; i < [values count]; i++) {
		CNLabeledValue *value = [CNLabeledValue labeledValueWithLabel:[values labelAtIndex:i]
			value:convert([values valueAtIndex:i])];
		// nil on i386, where the Contacts classes are stubs
		if (value != nil)
			[result addObject:value];
	}
	return result;
}

// On macOS the symbol is a constant that holds a global block, and the block answers nil with nil (PROVENANCE.md).
// GUESS: that it takes a person and returns its contact, autoreleased and mutable, and that it carries over the fields
// below. kABTitleProperty is taken for the name prefix (the job has kABJobTitleProperty), the maiden name for the
// previous family name.
// Lost: postal addresses, URLs and home page, other dates, the non-Gregorian birthday, instant messages, related names,
// social profiles, calendar URIs, phonetic names, creation and modification dates, the uniqueId of the person and of each
// value, and the company flag (Darling has kABPersonFlags but no kABShowAsCompany to test it with).
CNContact *(^const sCNUIConvertABPersonToCNContact)(ABPerson *) = ^CNContact *(ABPerson *person) {
	if (person == nil)
		return nil;

	CNMutableContact *contact = [[[CNMutableContact alloc] init] autorelease];
	contact.givenName = [person valueForProperty:kABFirstNameProperty] ?: @"";
	contact.middleName = [person valueForProperty:kABMiddleNameProperty] ?: @"";
	contact.familyName = [person valueForProperty:kABLastNameProperty] ?: @"";
	contact.organizationName = [person valueForProperty:kABOrganizationProperty] ?: @"";
	contact.namePrefix = [person valueForProperty:kABTitleProperty] ?: @"";
	contact.nameSuffix = [person valueForProperty:kABSuffixProperty] ?: @"";
	contact.nickname = [person valueForProperty:kABNicknameProperty] ?: @"";
	contact.previousFamilyName = [person valueForProperty:kABMaidenNameProperty] ?: @"";
	contact.jobTitle = [person valueForProperty:kABJobTitleProperty] ?: @"";
	contact.departmentName = [person valueForProperty:kABDepartmentProperty] ?: @"";
	contact.note = [person valueForProperty:kABNoteProperty] ?: @"";
	NSDateComponents *birthday = [person valueForProperty:kABBirthdayComponentsProperty];
	NSDate *date = [person valueForProperty:kABBirthdayProperty];
	if (birthday == nil && date != nil) {
		// GUESS: the day the date falls on in the current time zone
		NSCalendar *calendar = [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease];
		birthday = [calendar components:NSCalendarUnitYear | NSCalendarUnitMonth | NSCalendarUnitDay fromDate:date];
	}
	contact.birthday = birthday;
	contact.phoneNumbers = labeledValues([person valueForProperty:kABPhoneProperty], ^id(NSString *number) {
		return [CNPhoneNumber phoneNumberWithStringValue:number];
	});
	contact.emailAddresses = labeledValues([person valueForProperty:kABEmailProperty], ^id(NSString *address) {
		return address;
	});
	return contact;
};
