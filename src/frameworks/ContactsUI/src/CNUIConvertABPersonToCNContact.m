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
		[result addObject:[CNLabeledValue labeledValueWithLabel:[values labelAtIndex:i]
			value:convert([values valueAtIndex:i])]];
	}
	return result;
}

// On macOS the symbol is a constant that holds a global block, and the block answers nil with nil (PROVENANCE.md).
// GUESS: that it takes a person and returns its contact, and that the names, the organization, the phone numbers and the
// mail addresses are what it carries over. Lost here: the uniqueId of the person and of each value, and the company
// flag, as Darling has kABPersonFlags but no kABShowAsCompany to test it with.
CNContact *(^const sCNUIConvertABPersonToCNContact)(ABPerson *) = ^CNContact *(ABPerson *person) {
	if (person == nil)
		return nil;

	CNMutableContact *contact = [[[CNMutableContact alloc] init] autorelease];
	contact.givenName = [person valueForProperty:kABFirstNameProperty] ?: @"";
	contact.middleName = [person valueForProperty:kABMiddleNameProperty] ?: @"";
	contact.familyName = [person valueForProperty:kABLastNameProperty] ?: @"";
	contact.organizationName = [person valueForProperty:kABOrganizationProperty] ?: @"";
	contact.phoneNumbers = labeledValues([person valueForProperty:kABPhoneProperty], ^id(NSString *number) {
		return [CNPhoneNumber phoneNumberWithStringValue:number];
	});
	contact.emailAddresses = labeledValues([person valueForProperty:kABEmailProperty], ^id(NSString *address) {
		return address;
	});
	return contact;
};
