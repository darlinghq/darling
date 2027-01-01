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
		for (NSString *key in @[@"namePrefix", @"nameSuffix", @"nickname", @"previousFamilyName", @"jobTitle", @"departmentName", @"note"])
			expect([[empty valueForKey:key] isEqual:@""], key.UTF8String);
		expect(empty.birthday == nil, "no birthday");

		NSDateComponents *day = [[NSDateComponents alloc] init];
		day.year = 1985;
		day.month = 12;
		day.day = 10;
		ABPerson *dated = [[ABPerson alloc] init];
		NSCalendar *calendar = [[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian];
		[dated setValue:[calendar dateFromComponents:day] forProperty:kABBirthdayProperty];
		NSDateComponents *converted = sCNUIConvertABPersonToCNContact(dated).birthday;
		expect(converted.year == 1985 && converted.month == 12 && converted.day == 10, "birthday from a date");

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
		[person setValue:@"Countess" forProperty:kABTitleProperty];
		[person setValue:@"FRS" forProperty:kABSuffixProperty];
		[person setValue:@"Enchantress" forProperty:kABNicknameProperty];
		[person setValue:@"Gordon" forProperty:kABMaidenNameProperty];
		[person setValue:@"Mathematician" forProperty:kABJobTitleProperty];
		[person setValue:@"Translation" forProperty:kABDepartmentProperty];
		[person setValue:@"Note G" forProperty:kABNoteProperty];
		[person setValue:day forProperty:kABBirthdayComponentsProperty];

		CNContact *contact = sCNUIConvertABPersonToCNContact(person);
		expect([contact.givenName isEqualToString:@"Ada"] && [contact.familyName isEqualToString:@"King"], "names");
		expect([contact.middleName isEqualToString:@"Byron"], "middle name");
		expect([contact.organizationName isEqualToString:@"Analytical Engines"], "organization");
		expect([contact.namePrefix isEqualToString:@"Countess"], "title");
		expect([contact.nameSuffix isEqualToString:@"FRS"], "suffix");
		expect([contact.nickname isEqualToString:@"Enchantress"], "nickname");
		expect([contact.previousFamilyName isEqualToString:@"Gordon"], "maiden name");
		expect([contact.jobTitle isEqualToString:@"Mathematician"], "job title");
		expect([contact.departmentName isEqualToString:@"Translation"], "department");
		expect([contact.note isEqualToString:@"Note G"], "note");
		expect(contact.birthday.year == 1985 && contact.birthday.month == 12 && contact.birthday.day == 10, "birthday");
		expect([[contact.phoneNumbers valueForKeyPath:@"value.stringValue"] isEqualToArray:@[@"555 0100", @"555 0101"]], "phones");
		expect([[contact.phoneNumbers valueForKey:@"label"] isEqualToArray:@[CNLabelWork, CNLabelHome]], "phone labels");
		expect([[contact.emailAddresses valueForKey:@"value"] isEqualToArray:@[@"ada@example.com", @"ada@example.org"]], "mail");
		expect([[contact.emailAddresses valueForKey:@"label"] isEqualToArray:@[CNLabelHome, CNLabelWork]], "mail labels");
	}
	if (failures == 0)
		printf("PASS contactsui_convert_person\n");
	return failures != 0;
}
