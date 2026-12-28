// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// ContactsUI: the conversion of an AddressBook person to a contact. That it is a block is measured; its signature is a guess.

#import <AddressBook/ABGlobals.h>
#import <AddressBook/ABMultiValue.h>
#import <AddressBook/ABPerson.h>
#import <Contacts/Contacts.h>

extern CNContact *(^const sCNUIConvertABPersonToCNContact)(ABPerson *);

static int failures;

static void expect(BOOL condition, const char *what)
{
	if (!condition) {
		printf("FAIL %s\n", what);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect(sCNUIConvertABPersonToCNContact(nil) == nil, "nil");

		ABPerson *person = [[ABPerson alloc] init];
		CNContact *empty = sCNUIConvertABPersonToCNContact(person);
		expect(empty != nil && [empty.givenName isEqualToString:@""] && empty.phoneNumbers.count == 0, "no values");

		ABMutableMultiValue *phones = [[ABMutableMultiValue alloc] init];
		[phones addValue:@"555 0100" withLabel:CNLabelWork];
		[phones addValue:@"555 0101" withLabel:CNLabelHome];
		ABMutableMultiValue *mail = [[ABMutableMultiValue alloc] init];
		[mail addValue:@"ada@example.com" withLabel:CNLabelHome];
		[mail addValue:@"ada@example.org" withLabel:CNLabelWork];
		[person setValue:@"Ada" forProperty:kABFirstNameProperty];
		[person setValue:@"Byron" forProperty:kABMiddleNameProperty];
		[person setValue:@"Analytical Engines" forProperty:kABOrganizationProperty];
		[person setValue:@"King" forProperty:kABLastNameProperty];
		[person setValue:phones forProperty:kABPhoneProperty];
		[person setValue:mail forProperty:kABEmailProperty];

		CNContact *contact = sCNUIConvertABPersonToCNContact(person);
		expect([contact.givenName isEqualToString:@"Ada"] && [contact.familyName isEqualToString:@"King"], "names");
		expect([contact.middleName isEqualToString:@"Byron"], "middle name");
		expect([contact.organizationName isEqualToString:@"Analytical Engines"], "organization");
		expect([[contact.phoneNumbers valueForKeyPath:@"value.stringValue"] isEqualToArray:@[@"555 0100", @"555 0101"]], "phones");
		expect([[contact.phoneNumbers valueForKey:@"label"] isEqualToArray:@[CNLabelWork, CNLabelHome]], "phone labels");
		expect([[contact.emailAddresses valueForKey:@"value"] isEqualToArray:@[@"ada@example.com", @"ada@example.org"]], "mail");
		expect([[contact.emailAddresses valueForKey:@"label"] isEqualToArray:@[CNLabelHome, CNLabelWork]], "mail labels");
	}
	if (failures == 0)
		printf("PASS contactsui_convert_person\n");
	return failures != 0;
}
